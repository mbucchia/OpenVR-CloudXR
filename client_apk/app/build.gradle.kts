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

// The web client (see ../web) is built with npm, and goes into the APK assets under web/.
abstract class BuildWebClient : Exec() {
    @get:OutputDirectory
    abstract val outputDir: DirectoryProperty
}

val webDir = rootProject.layout.projectDirectory.dir("web")
// npm is a batch file on Windows.
val npm = if (System.getProperty("os.name").startsWith("Windows")) listOf("cmd", "/c", "npm") else listOf("npm")

val installWebDependencies = tasks.register<Exec>("installWebDependencies") {
    workingDir(webDir)
    commandLine(npm + "ci" + "--no-audit" + "--no-fund")
    inputs.file(webDir.file("package-lock.json"))
    // npm writes this file once node_modules is complete.
    outputs.file(webDir.file("node_modules/.package-lock.json"))
}

val buildWebClient = tasks.register<BuildWebClient>("buildWebClient") {
    dependsOn(installWebDependencies)
    workingDir(webDir)
    inputs.dir(webDir.dir("src"))
    inputs.files(
        webDir.file("index.html"),
        webDir.file("package-lock.json"),
        webDir.file("tsconfig.json"),
        webDir.file("webpack.config.js"),
    )
    commandLine(npm + "run" + "build" + "--")
    argumentProviders.add(CommandLineArgumentProvider {
        listOf("--output-path", outputDir.get().dir("web").asFile.absolutePath)
    })
}

androidComponents {
    onVariants { variant ->
        variant.sources.assets?.addGeneratedSourceDirectory(buildWebClient, BuildWebClient::outputDir)
    }
}
