cmake_minimum_required(VERSION 3.22.1)
project(s4ep1_android LANGUAGES C CXX)

# Paso 1a: solo la app de prueba (arranca y registra en log). El juego entra en el paso 1b.
add_library(s4ep1 SHARED
    s4_entry.cpp
    ${ANDROID_NDK}/sources/android/native_app_glue/android_native_app_glue.c)

target_include_directories(s4ep1 PRIVATE ${ANDROID_NDK}/sources/android/native_app_glue)
target_link_libraries(s4ep1 android log)
