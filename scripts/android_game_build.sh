#!/usr/bin/env bash
# Builds the game for arm64 Android: libs4ep1.so (the game, with SDL_main), librexruntime.so (ReXGlue)
# and libSDL3.so, and copies them into android/app/src/main/jniLibs for the APK.
# Requires: ANDROID_NDK_HOME (NDK 28), CMake 3.31+, Ninja, and app/generated from the codegen step.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

: "${ANDROID_NDK_HOME:?Falta ANDROID_NDK_HOME (NDK 28)}"
TOOLCHAIN="$ANDROID_NDK_HOME/build/cmake/android.toolchain.cmake"
[ -f "$TOOLCHAIN" ] || { echo "::error::No se encontró el toolchain de Android en $TOOLCHAIN"; exit 1; }
[ -f app/generated/rexglue.cmake ] || { echo "::error::Falta app/generated/rexglue.cmake (ejecutar el codegen primero)"; exit 1; }

mkdir -p out
cmake -S app -B app/build-android -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" \
  -DANDROID_ABI=arm64-v8a \
  -DANDROID_PLATFORM=android-29 \
  -DANDROID_STL=c++_shared \
  -DCMAKE_BUILD_TYPE=Release \
  -DREXSDK_DIR="$ROOT/sdk" \
  > out/android_game_configure.log 2>&1 || { tail -n 80 out/android_game_configure.log; echo "::error::Falló el configure del juego para Android"; exit 1; }

set +e
cmake --build app/build-android --target renut --parallel > out/android_game_build.log 2>&1
code=$?
set -e
grep -n "error:\|FAILED:" out/android_game_build.log | head -40 || true
tail -n 15 out/android_game_build.log
[ "$code" -eq 0 ] || { echo "::error::Falló la compilación del juego para arm64"; exit "$code"; }

JNI="android/app/src/main/jniLibs/arm64-v8a"
mkdir -p "$JNI"
for lib in s4ep1 rexruntime SDL3; do
  f="$(find app/build-android sdk/out sdk/build-android -name "lib${lib}.so" -type f 2>/dev/null | head -1)"
  [ -n "$f" ] || { echo "::error::No se encontró lib${lib}.so"; exit 1; }
  cp "$f" "$JNI/"
  echo "lib${lib}.so <- $f"
done
echo "Juego compilado para arm64-v8a."
