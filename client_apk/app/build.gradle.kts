plugins {
    id("com.android.application")
}

android {
    namespace = "com.mbucchia.cxrclient"
    // Keep in sync with the SDK packages in install-dependencies.ps1.
    compileSdk = 36
    buildToolsVersion = "36.1.0"

    defaultConfig {
        applicationId = "com.mbucchia.cxrclient"
        minSdk = 29
        // Horizon OS is based on Android 14.
        targetSdk = 34
        versionCode = 1
        versionName = "0.1"
    }

    buildTypes {
        release {
            // TODO: Use a real release key. The debug key makes the release APK installable meanwhile.
            signingConfig = signingConfigs.getByName("debug")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }
}
