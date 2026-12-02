# Cambios de esta sesión (port Android de Sonic 4 XBLA)

Archivos incluidos (rutas relativas a la raíz del repo; copiar encima del repo):

1. app/src/android/s4_app_android.cpp
   - Arregla el error de compilación arm64: la cadena raw kAndroidBuiltInConfig se cerraba con `);` y debe ser `)";`.
   - Quita DetermineOptimalFrameCap (código muerto con APIs de SDL2 y un cvar que no existe).
2. app/src/android/s4_fps_android.cpp
   - Reescrito: el bloque `#if __ANDROID_API__ >= 30` no estaba cerrado y LogThermal() no estaba definida.
   - El factor térmico ahora se usa (antes devolvía int y nunca se llamaba).
   - Nuevo cvar s4_thermal_budget (true por defecto).
3. app/src/renut_engine/gpu/render/graphics_options.h y .cpp
   - Nuevo SetThermalBudgetScale() y DynamicGpuBudget(): el presupuesto de GPU se multiplica por la escala térmica.
4. app/src/renut_engine/gpu/render/surfaces.cpp
   - El presupuesto de la resolución dinámica usa DynamicGpuBudget(). PC y Switch no cambian: solo Android pone la escala.
5. optimization_analysis.md
   - Reemplaza el análisis anterior, que tenía datos que no coincidían con el código.

Verificado: comprobación de sintaxis con g++ (C++23) de s4_fps_android.cpp, graphics_options.cpp y
s4_app_android.cpp, usando cabeceras de Android de stub. Quedó solo el error de PPCImageConfig, que sale del codegen
y no aparece en el build real.

NO verificado: compilación completa del APK y comportamiento en el teléfono (ver la sección de pruebas en
optimization_analysis.md).
