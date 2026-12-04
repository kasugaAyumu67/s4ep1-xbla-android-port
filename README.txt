Cambios: orientacion horizontal fija y botones X e Y junto al salto (Android, port S4 Episodio 1).
Copia las carpetas sobre la raiz del repo (mismas rutas).

  app/src/android/s4_touch_pad.cpp     botones X (WEST) e Y (NORTH) junto al salto A
  app/src/android/s4_entry_android.cpp SDL_HINT_ORIENTATIONS = "LandscapeLeft LandscapeRight"
  docs/progress-log.md                 entrada del dia

No compilado en esta maquina (faltan ImGui y el NDK). Probar en el telefono.
