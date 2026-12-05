// S4ep1-nx (2026-12-05): setup probe for the ultrawide work. Log only.
// Hooks sub_82488C98, the function that reads the 16/9, 1/1280 and 1/720 constants of the image and writes the
// view setup into the structure it gets in r3. It calls the original unchanged, then logs the first calls in full
// (the structure as floats, offsets 0 to 64) and a count every 600 calls. The question it answers: is the 16/9
// (and the FOV-like scale) stored in that structure at run time, and at which offset.
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/xmemory.h>
#include <rex/ppc/func.h>

#include <cstdint>
#include <cstring>

REXCVAR_DEFINE_BOOL(s4_setup_probe, true, "S4ep1-nx",
                    "Log only: dump the view setup structure that sub_82488C98 fills (the 16:9 and the viewport "
                    "scale) for the ultrawide work. The original runs unchanged.");

REX_EXTERN(__imp__sub_82488C98);

namespace {

constexpr uint32_t kFullDumpCalls = 4;
constexpr uint32_t kCountEvery = 600;
constexpr uint32_t kDumpBytes = 64;

uint32_t g_calls = 0;

float FloatAt(uint8_t* base, uint32_t addr) {
  const uint32_t bits = uint32_t(*rex::memory::GuestPtr<rex::be_u32*>(base, addr));
  float value;
  std::memcpy(&value, &bits, sizeof(value));
  return value;
}

}  // namespace

REX_HOOK_RAW(sub_82488C98) {
  const uint32_t out = uint32_t(ctx.r3.u32);
  __imp__sub_82488C98(ctx, base);
  if (!REXCVAR_GET(s4_setup_probe))
    return;
  ++g_calls;
  if (g_calls <= kFullDumpCalls) {
    REXLOG_INFO("[setup probe] call #{}: structure at {:#010x}", g_calls, out);
    for (uint32_t off = 0; off < kDumpBytes; off += 4) {
      const float value = FloatAt(base, out + off);
      REXLOG_INFO("[setup probe]   +{:2d}: {:12.6g}  (bits {:#010x})", off, value,
                  uint32_t(*rex::memory::GuestPtr<rex::be_u32*>(base, out + off)));
    }
  } else if (g_calls % kCountEvery == 0) {
    REXLOG_INFO("[setup probe] {} calls so far; last structure at {:#010x}: +40 = {:.6g}, +44 = {:.6g}, +48 = {:.6g}",
                g_calls, out, FloatAt(base, out + 40), FloatAt(base, out + 44), FloatAt(base, out + 48));
  }
}
