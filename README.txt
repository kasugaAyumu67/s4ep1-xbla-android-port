Cambios del 2026-12-04: pacer de audio (AAudio), pruebas y scanner de shaders.
Copia las carpetas tal cual sobre la raiz del repo s4ep1-xbla-android-port (mismas rutas).

Archivos:
  app/src/android/s4_aaudio_driver.h/.cpp  pacer por reloj (audio_android_pace, activo por defecto)
  app/src/android/s4_audio_pace.h          copia de audio_pace.h de ps3recomp (MIT, con atribucion)
  tests/audio/test_pace.cpp                prueba en tiempo real + A/B de pares
  tests/audio/test.cpp, stubs/rex/thread.h, RUN.txt   harness existente, ahora con el pacer fijado a off y semaforo atomico
  tools/scan_s4_shaders.py                 scanner de shaders (solo lectura)
  docs/progress-log.md                     entrada del dia

Pruebas en host:
  g++ -std=c++17 -O1 -Wno-format -I tests/audio/stubs -I app/src -o /tmp/sim tests/audio/test.cpp app/src/android/s4_aaudio_driver.cpp -pthread && /tmp/sim
  g++ -std=c++17 -O2 -Wno-format -I tests/audio/stubs -I app/src -o /tmp/pace tests/audio/test_pace.cpp app/src/android/s4_aaudio_driver.cpp -pthread && /tmp/pace

Rollback en dispositivo: audio_android_pace = false en sonic4.toml.
Prueba pendiente en telefono: buscar la linea [aaudio pace] 10 s en el log.
