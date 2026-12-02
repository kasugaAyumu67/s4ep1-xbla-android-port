# S4ep1-nx Android: performance notes

This file replaces the earlier analysis. Every item below was checked against the code in this repo. Items marked
"needs a device test" are not confirmed on a phone yet.

## Where the settings live

The Android defaults are the built-in config in `app/src/android/s4_app_android.cpp` (`kAndroidBuiltInConfig`). The
file `app/android_release.toml` mentioned by the earlier analysis does not exist. The player's `sonic4.toml` overrides
these values.

Values in the built-in config that matter for speed:

- `banjo_renut_dynamic_resolution = true`, with handheld steps 400 to 540 lines and docked 720 to 1080.
- `banjo_renut_dynamic_gpu_ms = 22.0` (the earlier analysis said 18; the code already has 22).
- `banjo_renut_dynamic_up_s = 1.0`, `banjo_renut_dynamic_steps = 4`.
- `msaa_level = 0`, `banjo_deko3d_zcull`, `banjo_deko3d_early_z`, `banjo_deko3d_async_variants`,
  `banjo_deko3d_async_cache_reads` all on.
- `vulkan_dynamic_rendering = false`. Left as is: changing it needs a device test.

## Changes in this pass

1. Build fix: `s4_app_android.cpp` raw string `kAndroidBuiltInConfig` closed with `)";` (it was `);`). This was the
   error in the arm64 build log. The compiler errors after it were a cascade from this one.
2. `s4_fps_android.cpp` rewritten. It had an `#if __ANDROID_API__ >= 30` block that was never closed, and it called
   `LogThermal()`, which was not defined anywhere. The FPS counter behaves as before.
3. `ThermalAdjustmentFactor()` was defined but never used, and it returned `int`, so its factors (0.95, 0.90, ...)
   became 0. It is now wired in (see next section).
4. Dead code removed: `DetermineOptimalFrameCap()` in `s4_app_android.cpp`. It used SDL2 APIs (the project builds
   SDL3), read a cvar `frame_cap_override` that does not exist, and was never called.

## Thermal feedback (new)

The phone's thermal status (ADPF, API 30+) is read once a second in `s4_fps_android.cpp`. Above "none", the scale
on the dynamic resolution's GPU budget drops:

| Status   | Scale |
|----------|-------|
| none     | 1.00  |
| light    | 0.95  |
| moderate | 0.90  |
| severe   | 0.80  |
| critical | 0.70  |
| emergency| 0.50  |
| shutdown | 0.25  |

The budget is `DynamicGpuBudget()` in `renut_engine/gpu/render/graphics_options.cpp`, used in `surfaces.cpp`. It is
`banjo_renut_dynamic_gpu_ms` times the scale, never below 10 ms. Lowering the budget makes the resolution step down
sooner when the phone is hot. The scale is only set by the Android code, so PC and Switch behave as before.

Switch: the cvar `s4_thermal_budget` (default `true`) turns the feature off.

Needs a device test: whether the steps happen at the right times, and whether the status changes often enough to
make the resolution flicker. Check the logs below.

## Test protocol

Run the port for 10 minutes on a representative level and read the log (`sonic4.log` in the app's external folder):

- `[fps] guest swaps: ...`: the game's rate every 5 s.
- `[thermal] status ..., headroom ...`: the phone's heat. Compare with the frame rate.
- `[renut]` lines from `surfaces.cpp`: resolution changes. Frequent changes that line up with status changes mean the
  scale is working; frequent changes with a steady status mean the budget is too tight.

## Not changed, and why

- `ExportShaderCache` copies every stored shader to the external folder on each start. This costs start-up time, but
  the amount is unknown until a device log shows it. Not changed.
- The earlier notes suggested `banjo_deko3d_gpu_region`, `banjo_gpu_boost` and `banjo_renut_portrait_msaa_samples`.
  The texture reserve they suggested (256 MB) is already the value in the built-in config. None of these keys is in the built-in config and their effect on this GPU is unknown, so
  they were not added.
- `frame_cap` is `"auto"` in the built-in config. The refresh-rate detection that was meant to set it was dead code
  and has been removed. How `"auto"` is interpreted by the frame limiter is not confirmed here; check the `frame_cap`
  handling in `renut_engine/display_sync.cpp` and `renut_engine/gpu/backend/present.cpp` before changing it.

## Next steps, in order

1. Build and run the arm64 APK; confirm the build log passes.
2. Read `[thermal]` against `[fps]` over a 10-minute session.
3. Only then change the dynamic-resolution steps or the thermal table.
