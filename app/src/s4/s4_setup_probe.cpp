// S4ep1-nx (2026-12-05): setup probe and aspect experiment for the ultrawide work.
// sub_82488C98 writes the view setup into a fixed global, 0x824F1378 (r31 = 0x824F0000 + 4984):
// +32 = 1280, +36 = 720, +40 = 16/9. Readers of +40 include sub_8218FB58, the render pass that calls
// sub_821DAE18. This hook calls the original unchanged, then:
//  - logs the structure (floats, offsets 0 to 64) for the first calls, and a line every 600 calls (log only);
//  - if s4_aspect_override is not 0, writes that ratio into +40 (the experiment: 21/9 = 2.3333). Off by default.
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc/func.h>
#include <rex/system/xmemory.h>

#include <cstdint>
#include <cstring>

REXCVAR_DEFINE_BOOL(s4_setup_probe, false, "S4ep1-nx",
                    "Log only: dump the global view setup structure (0x824F1378) that sub_82488C98 fills, "
                    "for the ultrawide work.");

REXCVAR_DEFINE_DOUBLE(s4_aspect_override, 0.0, "S4ep1-nx",
                      "Experiment: after each sub_82488C98, write this ratio into the view setup +40 (16:9 is "
                      "1.7778, 21:9 is 2.3333). 0 = off (default).");

REXCVAR_DEFINE_DOUBLE(s4_scene_width_override, 0.0, "S4ep1-nx",
                      "Experiment: after each sub_82488C98, write this width into the view setup +0 (the 3D scene "
                      "width; the game draws 1920x1080). Use with s4_aspect_override to draw a wider scene: for the "
                      "2772x1280 screen, width 2339 at height 1080 and aspect 2.165625. 0 = off (default).");

REX_EXTERN(__imp__sub_82488C98);

namespace {

constexpr uint32_t kViewSetup = 0x824F1378u;
constexpr uint32_t kFullDumpCalls = 4;
constexpr uint32_t kCountEvery = 600;
constexpr uint32_t kDumpBytes = 64;

uint32_t g_calls = 0;
bool g_override_logged = false;
bool g_width_logged = false;

uint32_t BitsAt(uint8_t* base, uint32_t addr) {
  return uint32_t(*rex::memory::GuestPtr<rex::be_u32*>(base, addr));
}

float FloatAt(uint8_t* base, uint32_t addr) {
  const uint32_t bits = BitsAt(base, addr);
  float value;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

void SetBitsAt(uint8_t* base, uint32_t addr, uint32_t bits) {
  *rex::memory::GuestPtr<rex::be_u32*>(base, addr) = bits;
}

}  // namespace

REX_HOOK_RAW(sub_82488C98) {
  __imp__sub_82488C98(ctx, base);

  ++g_calls;
  const double override_ratio = REXCVAR_GET(s4_aspect_override);
  const double override_width = REXCVAR_GET(s4_scene_width_override);
  if (override_width != 0.0) {
    const float width = float(override_width);
    uint32_t wbits;
    std::memcpy(&wbits, &width, sizeof(wbits));
    SetBitsAt(base, kViewSetup + 0, wbits);
    // The projection's aspect is computed from +8 / +12 (sub_82489E70: aspect = +8 / +12), so the width goes there too.
    SetBitsAt(base, kViewSetup + 8, wbits);
    if (!g_width_logged) {
      g_width_logged = true;
      REXLOG_INFO("[setup probe] scene width override active: +0 and +8 set to {:.6g} after sub_82488C98", width);
    }
  }
  if (override_ratio != 0.0) {
    const float ratio = float(override_ratio);
    uint32_t bits;
    std::memcpy(&bits, &ratio, sizeof(bits));
    SetBitsAt(base, kViewSetup + 40, bits);
    if (!g_override_logged) {
      g_override_logged = true;
      REXLOG_INFO("[setup probe] aspect override active: +40 set to {:.6g} after sub_82488C98", ratio);
    }
  }

  if (!REXCVAR_GET(s4_setup_probe))
    return;
  if (g_calls <= kFullDumpCalls) {
    REXLOG_INFO("[setup probe] call #{}: view setup at {:#010x}", g_calls, kViewSetup);
    for (uint32_t off = 0; off < kDumpBytes; off += 4) {
      REXLOG_INFO("[setup probe]   +{:2d}: {:12.6g}  (bits {:#010x})", off, FloatAt(base, kViewSetup + off),
                  BitsAt(base, kViewSetup + off));
    }
  } else if (g_calls % kCountEvery == 0) {
    REXLOG_INFO("[setup probe] {} calls so far: +32 = {:.6g}, +36 = {:.6g}, +40 = {:.6g}", g_calls,
                FloatAt(base, kViewSetup + 32), FloatAt(base, kViewSetup + 36), FloatAt(base, kViewSetup + 40));
  }
}
