plugins {
    id("com.android.application")
}

android {
    namespace = "com.layouter.aimodeling"
    compileSdk = 36

    defaultConfig {
        applicationId = "com.layouter.aimodeling"
        minSdk = 26
        targetSdk = 36
        versionCode = 1
        versionName = "0.1.0"

        ndk {
            abiFilters += listOf("arm64-v8a", "x86_64")
        }

        externalNativeBuild {
            cmake {
                arguments += listOf("-DA3D_BUILD_TESTS=OFF")
                cppFlags += listOf("-std=c++17")
                targets += listOf("a3d_android")
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("../../CMakeLists.txt")
            version = "3.31.0"
        }
    }

    buildTypes {
        debug { isMinifyEnabled = false }
        release { isMinifyEnabled = false }
    }
}
