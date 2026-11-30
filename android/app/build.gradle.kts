plugins { id("com.android.application") }

android {
    namespace = "com.s4ep1.nx"
    compileSdk = 35

    defaultConfig {
        applicationId = "com.s4ep1.nx"
        minSdk = 29
        targetSdk = 35
        versionCode = 1
        versionName = "0.1.0-paso1"
        ndk { abiFilters += listOf("arm64-v8a") }
    }

    buildTypes {
        release { isMinifyEnabled = false }
    }

    // SDL3's Java glue (org.libsdl.app), from the copy in sdk/thirdparty.
    // libSDL3.so, librexruntime.so and libs4ep1.so go into src/main/jniLibs (scripts/android_game_build.sh).
    sourceSets {
        getByName("main") {
            java.srcDirs("src/main/java", "../../sdk/thirdparty/sdl3/android-project/app/src/main/java")
            jniLibs.srcDirs("src/main/jniLibs")
        }
    }

    // Unpacked on install: the runtime finds its own folder, and the GPU plugin beside it, through dladdr.
    // Same setting as the tested ReXGlue Android fork (android/template/app/build.gradle).
    packaging {
        jniLibs { useLegacyPackaging = true }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}
