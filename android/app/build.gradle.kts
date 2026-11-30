plugins { id("com.android.application") }

android {
    namespace = "com.s4ep1.nx"
    compileSdk = 35
    ndkVersion = "27.0.12077973"

    defaultConfig {
        applicationId = "com.s4ep1.nx"
        minSdk = 29
        targetSdk = 35
        versionCode = 1
        versionName = "0.1.0-paso1"
        ndk { abiFilters += listOf("arm64-v8a") }
        externalNativeBuild { cmake { cppFlags += "-std=c++20" } }
    }

    externalNativeBuild {
        cmake { path = file("src/main/cpp/CMakeLists.txt"); version = "3.22.1" }
    }

    buildTypes {
        release { isMinifyEnabled = false }
    }

    // SDL3's Java glue (org.libsdl.app), taken from the copy in sdk/thirdparty.
    sourceSets {
        getByName("main") {
            java.srcDirs("src/main/java", "../../sdk/thirdparty/sdl3/android-project/app/src/main/java")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}
