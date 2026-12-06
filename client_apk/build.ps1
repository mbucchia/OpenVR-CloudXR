<#
.SYNOPSIS
Builds the Android client with the tools installed by install-dependencies.ps1, or else with the JDK and Android SDK
found through JAVA_HOME and ANDROID_HOME.

.PARAMETER Tasks
The Gradle tasks to run. Defaults to assembleDebug, which produces app\build\outputs\apk\debug\app-debug.apk.

.PARAMETER ToolsDir
Where install-dependencies.ps1 installed the tools. Defaults to .tools next to this script.

.EXAMPLE
.\build.ps1
.\build.ps1 installDebug
.\build.ps1 clean assembleRelease
#>
[CmdletBinding()]
param(
    [string]$ToolsDir,
    [Parameter(Position = 0, ValueFromRemainingArguments = $true)]
    [string[]]$Tasks = @("assembleDebug")
)

$ErrorActionPreference = "Stop"

# Windows PowerShell 5.1 does not set $PSScriptRoot yet when evaluating the parameter defaults.
$defaultToolsDir = Join-Path $PSScriptRoot ".tools"
if (!$ToolsDir) {
    $ToolsDir = $defaultToolsDir
}

# Prefer the tools installed by install-dependencies.ps1. Otherwise, use the JDK and Android SDK of the machine (for
# example, the GitHub Actions runners come with both).
$jdkDir = Join-Path $ToolsDir "jdk"
$sdkDir = Join-Path $ToolsDir "android-sdk"
if ((Test-Path (Join-Path $jdkDir "bin\java.exe")) -and (Test-Path $sdkDir)) {
    $env:JAVA_HOME = $jdkDir
    $env:ANDROID_HOME = $sdkDir
}
elseif (!$env:JAVA_HOME -or !(Test-Path (Join-Path $env:JAVA_HOME "bin\java.exe")) -or
    !$env:ANDROID_HOME -or !(Test-Path $env:ANDROID_HOME)) {
    # This format shows up in the Visual Studio error list.
    Write-Host "build.ps1 : error : No JDK or Android SDK found. Run install-dependencies.ps1 first."
    exit 1
}

# The web client is built with npm. Same as above: prefer the installed Node.js, otherwise use the one on the PATH.
$nodeDir = Join-Path $ToolsDir "node"
if (Test-Path (Join-Path $nodeDir "npm.cmd")) {
    $env:PATH = "$nodeDir;$env:PATH"
}
elseif (!(Get-Command npm -ErrorAction SilentlyContinue)) {
    Write-Host "build.ps1 : error : Node.js not found. Run install-dependencies.ps1 first."
    exit 1
}

& (Join-Path $PSScriptRoot "gradlew.bat") -p $PSScriptRoot @Tasks
exit $LASTEXITCODE
