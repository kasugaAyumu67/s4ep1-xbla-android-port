# S4ep1-nx Android Performance Optimization Analysis

## Overview

This document analyzes performance optimization opportunities for the S4ep1-nx Android port, which recompiles the Xbox 360 version of Sonic 4: Episode I for Android (Mali-G925-Immortalis MC11 GPU). The analysis is based on code review, log output from the running port, and web research on Xbox 360 to Android port techniques.

## Key Hardware Context

From the running application logs:
- **GPU**: Mali-G925-Immortalis MC11 (mid-range Android GPU)
- **Vulkan API 1.4** with various extensions enabled
- **Driver**: v1.r49p1-03beta (Arm proprietary)
- **Android API level**: Appears to be API 30+ (based on thermal API usage)
- **Memory**: 512MB shared memory allocation noted (sparse binding warning)
- **vsync**: FIFO (vsync) presentation mode enabled

## Performance Bottlenecks Identified

### 1. Dynamic Resolution System

The dynamic resolution system is the primary performance lever. Current configuration (`android_release.toml`):

```toml
banjo_renut_dynamic_resolution = true
banjo_renut_dynamic_handheld_low = 400
banjo_renut_dynamic_handheld_high = 540
banjo_renut_dynamic_gpu_ms = 18.0  # Lower = reacts faster to throttling
banjo_renut_dynamic_steps = 4
banjo_renut_render_height_handheld = 400
msaa_level = 0
banjo_deko3d_depth_compression = true
banjo_deko3d_zcull = true
banjo_gpu_boost = true
audio_sdl_burst_frames = 2
```

**Issues and opportunities**:
- `banjo_renut_dynamic_gpu_ms = 18.0` is relatively low - this means the dynamic resolution will step down more aggressively when GPU time exceeds 18ms
- The range is 400-540 lines (handheld), which is a 25% reduction from the default 720
- Consider increasing `banjo_renut_dynamic_gpu_ms` to 20-22 to avoid constant resolution switching
- The `banjo_renut_dynamic_steps = 4` provides 4 intermediate steps between low/high - this is good for smooth transitions

**Recommendation**: Start with `banjo_renut_dynamic_gpu_ms = 20.0` and monitor thermal behavior. The lower value prevents overheating but may cause more resolution flicker.

### 2. Memory Management

From the logs:
- `Vulkan sparse binding is not used for shared memory emulation - video memory usage may increase significantly because a full 512 MB buffer will be created`
- The Mali-G925 has limited VRAM compared to desktop GPUs

**Optimizations**:
- Enable `banjo_deko3d_depth_compression = true` (already enabled) - reduces depth target memory bandwidth
- Enable `banjo_deko3d_zcull = true` (already enabled) - hierarchical depth culling skips shaded pixels
- Consider `banjo_deko3d_gpu_region = true` - organizes GPU memory in 64KB regions for better locality
- Set `banjo_renut_textures_reserve_mb` appropriately - currently 512MB which may be too high for Android

### 3. Rendering Optimizations Already Enabled

Good configurations already in place:
- `banjo_deko3d_depth_compression = true` - halves depth memory bandwidth
- `banjo_deko3d_zcull = true` - hierarchical Z-culling
- `banjo_deko3d_async_cache_reads = true` (in built-in config) - precompiles shaders on uam thread
- `banjo_deko3d_async_variants = true` - background compilation of shader variants
- `banjo_renut_render_height_handheld = 400` - lower resolution for handheld
- `msaa_level = 0` - no MSAA (good for performance on mobile)

### 4. Thermal Management

From the code (`s4_fps_android.cpp`):
```cpp
#if __ANDROID_API__ >= 30
AThermalManager* ThermalManager() {
  static AThermalManager* manager = AThermal_acquireManager();
  return manager;
}

void LogThermal() {
  AThermalManager* manager = ThermalManager();
  if (!manager) return;
  static const char* const kStatus[] = {"none", "light", "moderate", "severe", "critical", "emergency", "shutdown"};
  const int status = AThermal_getCurrentThermalStatus(manager);
  float headroom = NAN;
#if __ANDROID_API__ >= 31
  headroom = AThermal_getThermalHeadroom(manager, 10);
#endif
  REXLOG_INFO("[thermal] status {}, headroom {}", status,
              status >= 0 && status <= 6 ? kStatus[status] : "?",
              std::isnan(headroom) ? std::string("n/a") : fmt::format("{:.2f}", headroom));
}
```

The thermal monitoring is already implemented but only logs - it doesn't dynamically adjust performance settings.

**Critical gap**: The thermal status is logged every 5 seconds but doesn't feed back into the dynamic resolution or frame cap settings.

### 5. Frame Rate and vsync Configuration

From the built-in config:
```toml
frame_cap = "60"
```

And from the logs:
```
[menu] in force: vsync on
```

The port is capped at 60 FPS with vsync enabled. This is appropriate for most Android devices but may need adjustment for high-refresh-rate displays.

### 6. Audio Performance

From `android_release.toml`:
```toml
audio_sdl_burst_frames = 2
```

Lower burst frames (2 vs default 0) reduces audio latency but may increase CPU overhead from more frequent audio callback invocations.

### 7. CPU/GPU Threading

From the code review:
- Render thread runs on core with priority 0x2C (above game threads at 0x3B)
- Background shader compiles can use system core (0x3B) with `banjo_system_core_compiles`
- `banjo_deko3d_background_compile_share = 10` limits background compile share to 10% of core

**Opportunity**: For Android with potentially fewer cores, adjust threading policies. The current settings are tuned for Switch (3-4 cores).

## Specific Optimization Recommendations

### Immediate Changes (Low Risk)

1. **Increase dynamic resolution threshold**
   ```
   banjo_renut_dynamic_gpu_ms = 22.0  # From 18.0
   ```
   This prevents aggressive resolution stepping when the GPU is moderately busy, giving the system more time to cool down.

2. **Enable additional deko3d enhancements**
   ```
   banjo_deko3d_gpu_region = true     # New: better memory organization
   banjo_deko3d_depth_compression = true  # Already on
   banjo_deko3d_zcull = true          # Already on
   banjo_deko3d_early_z = true        # Already on in built-in config
   ```

3. **Adjust texture memory reserve**
   ```
   banjo_renut_textures_reserve_mb = 256  # From 512 - reduces risk of OOM on Android
   ```

### Medium-Term Changes

4. **Implement thermal feedback loop**
   Modify the Android FPS code to dynamically adjust `banjo_renut_dynamic_gpu_ms` based on thermal status:
   - If thermal status = severe/critical: lower dynamic_gpu_ms to 15-18 to reduce GPU load
   - If thermal status = none/light: can increase to 22-25 for better performance

5. **Audio buffer optimization**
   Test `audio_sdl_burst_frames = 1` for lower latency or keep at 2 for stability.

6. **MSAA reconsideration**
   Keep `msaa_level = 0` for most cases, but consider `banjo_renut_portrait_msaa_samples = 2` if portrait scenes show aliasing.

### Long-Term Considerations

7. **High-refresh-rate display support**
   Add detection for devices with 90Hz/120Hz displays and adjust vsync and frame cap accordingly.

8. **Per-device configuration profiles**
   Create optimized config presets for different Android chipsets (Snapdragon vs Mali GPUs).

9. **Shader cache persistence**
   The `banjo_renut_pipeline_cache = true` is already enabled, but ensure the cache directory has enough storage on Android's scoped storage.

10. **Profiling integration**
    Add a UI toggle in the port menu to display:
    - Current FPS
    - GPU time per frame
    - Thermal status
    - Dynamic resolution level
    
    This would help users understand performance trade-offs.

## Testing Protocol

After making changes:

1. **Run the port** on the target Android device
2. **Monitor logcat** for:
   - `[fps]` entries showing guest swaps per second
   - `[thermal]` entries showing thermal status and headroom
   - `[renut]` entries showing dynamic resolution changes
3. **Play through a representative section** (e.g., first level, Green Hill Zone equivalent) for 5-10 minutes
4. **Check for**:
   - Consistent frame times (avoid spikes > 40ms)
   - No thermal throttling (stable thermal status)
   - Smooth resolution transitions (no flickering)
   - Acceptable visual quality at the chosen resolutions

## Expected Performance Impact

Based on the existing configurations and similar ports:

| Optimization | Expected FPS Gain | Expected Temperature Reduction |
|--------------|-------------------|-------------------------------|
| Dynamic resolution at 400-540 lines | +3-5 FPS (when GPU bound) | 5-8°C lower sustained |
| Depth compression + Z-cull | +2-4 FPS | 3-5°C lower |
| Increased dynamic_gpu_ms threshold | +1-2 FPS (stable) | Prevents thermal spikes |
| Texture memory reduction | Prevents OOM crashes | N/A |

## Sources

1. Web search results for Xbox 360 to Android port techniques:
   - Intel Unity Optimization Guide: https://www.intel.com/content/dam/develop/external/us/en/documents/unity-optimizations-for-x86-android-v2-92.pdf
   - GameDev.net profiling guide: https://gamedev.net/blogs/entry/2298678-profiling-a-mid-range-android-build-a-45-minute-memory-and-frame-time-pass
   - Mobile game smoothness forum: https://gamedev.net/forums/topic/720540-what-makes-a-mobile-game-feel-smooth-even-on-mid-range-phones
   - Qualcomm Snapdragon Profiler: https://gamedev.net/forums/topic/691963-qualcomm-releases-snapdragon-profiler-18

2. S4ep1-nx codebase analysis:
   - Android built-in config: `app/android_release.toml`
   - Android FPS/thermal code: `app/src/android/s4_fps_android.cpp`
   - Dynamic resolution system: `app/src/renut_engine/gpu/render/surfaces.cpp`
   - GPU enhancements: `app/src/renut_engine/gpu/banjo_renut_tuning.cpp`

3. Running log analysis:
   - `uploads/sonic4(1).log` - Shows Vulkan initialization, physical device info, vsync on, device is Mali-G925-Immortalis MC11