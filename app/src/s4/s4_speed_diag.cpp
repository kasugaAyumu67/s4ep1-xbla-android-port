// S4ep1-nx (2026-11-15): the game-speed line. The frame pacer's per-frame step (sub_82488958) is counted here, for the
// pacer fix in the Present hook (s4::g_pacer_entries, gpu/d3d/hooks/draw.cpp) and for one log line every 10 s of real
// time: 600 pacer steps in 10 s is full speed. Trimmed for 0.5.0 from the slow-motion investigation's counters (the
// main loop, deadline waits, D3D interrupts and swap-done callbacks; docs/progress-log.md, 2026-11-15).
#include <rex/hook.h>
#include <rex/platform.h>
#include <rex/logging.h>

#include "s4/s4_pacer.h"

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

#if REX_PLATFORM_ANDROID && __ANDROID_API__ >= 33
// Performance Hint API (Android 13+). The frame thread (the one that enters the pacer) gets a session with its own
// thread id, and the time between two pacer entries is reported as its work. The interval also holds the pacer's
// own waits, so the hint can boost more than the CPU work needs; that is the first thing to check in the next test.
// Target: one 60 Hz frame. Off on older Android and when the device has no hint manager.
APerformanceHintSession* g_hint_session = nullptr;
pid_t g_hint_tid = 0;
bool g_hint_tried = false;
int64_t g_hint_last_ns = 0;

int64_t NowNs() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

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
  REXLOG_INFO("[s4 speed] 10 s: pacer steps {} (600 = full speed); Presents that woke the frame thread {}, held back {}",
              g_pacer.exchange(0), s4::g_present_wakes.exchange(0), s4::g_present_skips.exchange(0));
}
}  // namespace

REX_HOOK_RAW(sub_82488958) {
  g_pacer.fetch_add(1, std::memory_order_relaxed);
  s4::g_pacer_entries.fetch_add(1, std::memory_order_release);
  MaybeReport();
#if REX_PLATFORM_ANDROID && __ANDROID_API__ >= 33
  ReportPerformanceHint();
#endif
  __imp__sub_82488958(ctx, base);
}
