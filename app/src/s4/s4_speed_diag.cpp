// S4ep1-nx (2026-11-15): the game-speed line. The frame pacer's per-frame step (sub_82488958) is counted here, for the
// pacer fix in the Present hook (s4::g_pacer_entries, gpu/d3d/hooks/draw.cpp) and for one log line every 10 s of real
// time: 600 pacer steps in 10 s is full speed. Trimmed for 0.5.0 from the slow-motion investigation's counters (the
// main loop, deadline waits, D3D interrupts and swap-done callbacks; docs/progress-log.md, 2026-11-15).
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/platform.h>
#include <rex/logging.h>

#include "s4/s4_pacer.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>

#if REX_PLATFORM_ANDROID
#include <sys/types.h>
#include <unistd.h>
#if __ANDROID_API__ >= 33
#include <android/performance_hint.h>
#endif
#endif

REX_EXTERN(__imp__sub_82488958);

namespace {
std::atomic<uint32_t> g_pacer{0};

int64_t NowNs() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

#if REX_PLATFORM_ANDROID
// S4ep1-nx (Android): the frame cap. The game's frame thread steps on the Present's event and again on its 16.667 ms
// deadline, whichever comes first. The Present hook that holds back the second step (s4_pacer_fix, draw.cpp) is
// Renut's and is not built for Android, so a late frame gets two steps close together: the [s4 speed] line measured
// 770-800 steps in 10 s at a steady 60 swaps a second (600 is full speed), so the game's logic ran about 1.3x.
// This holds each step to at least one 60 Hz period after the previous one. It only delays a step that would come
// early; a frame longer than 16.67 ms is not changed.
REXCVAR_DEFINE_BOOL(s4_pacer_cap, false, "S4ep1-nx",
                    "Android: the frame thread takes no two steps less than one 60 Hz period apart, so the game "
                    "runs at 60 steps a second (it ran about 1.3x without this). Default off: on the 2026-12-02 "
                    "Poco log it held about 97 percent of the steps and the guest swaps fell from about 60 to about "
                    "45 a second. On: the cap as tested.");

constexpr int64_t kFramePeriodNs = 16666667;  // 60 Hz
int64_t g_cap_last_enter_ns = 0;              // frame thread only, like the frame stats below
uint32_t g_cap_held = 0;                      // steps that were delayed, per 10 s window
int64_t g_cap_waited_ns = 0;                  // time spent delaying them, per 10 s window
int64_t g_cap_step_wait_ns = 0;               // the wait of the step being entered now (0 if none)

// Returns the time of this step: the entry time, or the time after the wait if the step was too early.
int64_t CapFrameStep(int64_t enter_ns) {
  g_cap_step_wait_ns = 0;
  if (g_cap_last_enter_ns != 0) {
    const int64_t earliest = g_cap_last_enter_ns + kFramePeriodNs;
    if (enter_ns < earliest) {
      std::this_thread::sleep_until(std::chrono::steady_clock::time_point(std::chrono::nanoseconds(earliest)));
      const int64_t after_ns = NowNs();
      g_cap_held++;
      g_cap_step_wait_ns = after_ns - enter_ns;
      g_cap_waited_ns += g_cap_step_wait_ns;
      enter_ns = after_ns;
    }
  }
  g_cap_last_enter_ns = enter_ns;
  return enter_ns;
}
#endif

#if REX_PLATFORM_ANDROID && __ANDROID_API__ >= 33
// Performance Hint API (Android 13+). The frame thread (the one that enters the pacer) gets a session with its own
// thread id, and the time between two pacer entries is reported as its work. The interval also holds the pacer's
// own waits, so the hint can boost more than the CPU work needs; that is the first thing to check in the next test.
// Target: one 60 Hz frame. Off on older Android and when the device has no hint manager.
APerformanceHintSession* g_hint_session = nullptr;
pid_t g_hint_tid = 0;
bool g_hint_tried = false;
int64_t g_hint_last_ns = 0;

void ReportPerformanceHint() {
  const pid_t tid = gettid();
  if (!g_hint_tried) {
    g_hint_tried = true;
    if (APerformanceHintManager* manager = APerformanceHint_getManager()) {
      const int32_t tids[] = {tid};
      g_hint_session = APerformanceHint_createSession(manager, tids, 1, 16666667);
      if (g_hint_session) {
        g_hint_tid = tid;
        REXLOG_INFO("[s4 hint] performance hint session created for the frame thread {}, target 16.67 ms", tid);
      } else {
        REXLOG_WARN("[s4 hint] APerformanceHint_createSession failed; no hint");
      }
    } else {
      REXLOG_INFO("[s4 hint] no performance hint manager on this device");
    }
  }
  if (!g_hint_session || tid != g_hint_tid) return;
  const int64_t now = NowNs();
  if (g_hint_last_ns != 0) {
    APerformanceHint_reportActualWorkDuration(g_hint_session, now - g_hint_last_ns);
  }
  g_hint_last_ns = now;
}
#endif

void MaybeReport() {
  static std::atomic<int64_t> next{0};
  const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
                          std::chrono::steady_clock::now().time_since_epoch())
                          .count();
  int64_t due = next.load(std::memory_order_relaxed);
  if (due == 0) {
    next.compare_exchange_strong(due, now + 10000);
    return;
  }
  if (now < due || !next.compare_exchange_strong(due, now + 10000))
    return;
  REXLOG_INFO("[s4 speed] 10 s: pacer steps {} (600 = full speed); Presents that woke the frame thread {}, held back {}, "
              "Presents with no frame-thread object {}",
              g_pacer.exchange(0), s4::g_present_wakes.exchange(0), s4::g_present_skips.exchange(0),
              s4::g_present_no_obj.exchange(0));
#if REX_PLATFORM_ANDROID
  REXLOG_INFO("[s4 cap] 10 s: frame cap {} (60 Hz); steps held back {}, waited {:.1f} ms in total",
              REXCVAR_GET(s4_pacer_cap) ? "on" : "off", g_cap_held, double(g_cap_waited_ns) / 1e6);
  g_cap_held = 0;
  g_cap_waited_ns = 0;
#endif
}
// Frame split for the frame thread, every 5 s: the time between two pacer entries (the frame interval), the time
// spent inside the pacer (its own waits), and the rest (the guest's CPU work). The Android frame cap's wait is
// subtracted too, so the guest work line stays the guest's own time. Log only; the cap is the only behavior here.
struct FrameStats {
  uint32_t frames = 0;
  int64_t interval_sum = 0, interval_max = 0;
  int64_t pacer_sum = 0, pacer_max = 0;
  int64_t work_sum = 0, work_max = 0;
  uint32_t over_33ms = 0;  // frames whose interval passed 33.3 ms (two 60 Hz periods): a visible hitch
};
FrameStats g_frame_stats;
int64_t g_frame_report_due_ns = 0;
int64_t g_frame_prev_entry_ns = 0;

void AddFrameSample(int64_t interval_ns, int64_t pacer_ns, int64_t cap_ns) {
  FrameStats& st = g_frame_stats;
  st.frames++;
  if (interval_ns > 33333333) st.over_33ms++;
  const int64_t own_ns = pacer_ns + cap_ns;
  const int64_t work_ns = interval_ns > own_ns ? interval_ns - own_ns : 0;
  st.interval_sum += interval_ns;
  st.interval_max = std::max(st.interval_max, interval_ns);
  st.pacer_sum += pacer_ns;
  st.pacer_max = std::max(st.pacer_max, pacer_ns);
  st.work_sum += work_ns;
  st.work_max = std::max(st.work_max, work_ns);

  const int64_t now = NowNs();
  if (g_frame_report_due_ns == 0) {
    g_frame_report_due_ns = now + 5000000000LL;
    return;
  }
  if (now < g_frame_report_due_ns) return;
  g_frame_report_due_ns = now + 5000000000LL;
  if (st.frames == 0) return;
  auto ms = [](int64_t ns) { return double(ns) / 1e6; };
  const double n = double(st.frames);
  REXLOG_INFO("[s4 frame] 5 s: {} frames; interval mean {:.2f} worst {:.2f} ms; pacer wait mean {:.2f} worst {:.2f} ms; "
              "guest work mean {:.2f} worst {:.2f} ms; over 33 ms {}",
              st.frames, ms(st.interval_sum) / n, ms(st.interval_max), ms(st.pacer_sum) / n, ms(st.pacer_max),
              ms(st.work_sum) / n, ms(st.work_max), st.over_33ms);
  st = FrameStats{};
}

}  // namespace

REX_HOOK_RAW(sub_82488958) {
  g_pacer.fetch_add(1, std::memory_order_relaxed);
  s4::g_pacer_entries.fetch_add(1, std::memory_order_release);
  MaybeReport();
#if REX_PLATFORM_ANDROID && __ANDROID_API__ >= 33
  ReportPerformanceHint();
#endif
  int64_t enter_ns = NowNs();
  int64_t cap_ns = 0;
#if REX_PLATFORM_ANDROID
  if (REXCVAR_GET(s4_pacer_cap)) {
    enter_ns = CapFrameStep(enter_ns);
    cap_ns = g_cap_step_wait_ns;
  }
#endif
  __imp__sub_82488958(ctx, base);
  const int64_t leave_ns = NowNs();
  if (g_frame_prev_entry_ns != 0) AddFrameSample(enter_ns - g_frame_prev_entry_ns, leave_ns - enter_ns, cap_ns);
  g_frame_prev_entry_ns = enter_ns;
}
