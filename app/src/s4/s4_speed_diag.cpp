// S4ep1-nx (2026-11-15): the game-speed line. The frame pacer's per-frame step (sub_82488958) is counted here, for the
// pacer fix in the Present hook (s4::g_pacer_entries, gpu/d3d/hooks/draw.cpp) and for one log line every 10 s of real
// time: 600 pacer steps in 10 s is full speed. Trimmed for 0.5.0 from the slow-motion investigation's counters (the
// main loop, deadline waits, D3D interrupts and swap-done callbacks; docs/progress-log.md, 2026-11-15).
#include <rex/hook.h>
#include <rex/platform.h>
#include <rex/logging.h>

#include "s4/s4_pacer.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>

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
}
// Frame split for the frame thread, every 5 s: the time between two pacer entries (the frame interval), the time
// spent inside the pacer (its own waits), and the rest (the guest's CPU work). Log only, no behavior change.
struct FrameStats {
  uint32_t frames = 0;
  int64_t interval_sum = 0, interval_max = 0;
  int64_t pacer_sum = 0, pacer_max = 0;
  int64_t work_sum = 0, work_max = 0;
};
FrameStats g_frame_stats;
int64_t g_frame_report_due_ns = 0;
int64_t g_frame_prev_entry_ns = 0;

void AddFrameSample(int64_t interval_ns, int64_t pacer_ns) {
  FrameStats& st = g_frame_stats;
  st.frames++;
  const int64_t work_ns = interval_ns > pacer_ns ? interval_ns - pacer_ns : 0;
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
              "guest work mean {:.2f} worst {:.2f} ms",
              st.frames, ms(st.interval_sum) / n, ms(st.interval_max), ms(st.pacer_sum) / n, ms(st.pacer_max),
              ms(st.work_sum) / n, ms(st.work_max));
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
  const int64_t enter_ns = NowNs();
  __imp__sub_82488958(ctx, base);
  const int64_t leave_ns = NowNs();
  if (g_frame_prev_entry_ns != 0) AddFrameSample(enter_ns - g_frame_prev_entry_ns, leave_ns - enter_ns);
  g_frame_prev_entry_ns = enter_ns;
}
