<#
.SYNOPSIS
Installs the tools needed to build the Android client: a JDK, the Android SDK and Node.js (for the web client).

.DESCRIPTION
Everything goes into one folder (.tools next to this script by default), so nothing is installed system-wide and the
folder can simply be deleted. The versions are pinned and every download is checked against its checksum, so the
result is the same on every machine and in CI. Running the script again only fetches what is missing.

Gradle is not installed here: the Gradle wrapper (gradlew.bat) downloads it on the first build.

.PARAMETER ToolsDir
Where to install the tools. Defaults to .tools next to this script.

.EXAMPLE
.\install-dependencies.ps1
#>
[CmdletBinding()]
param(
    [string]$ToolsDir
)

$ErrorActionPreference = "Stop"

# Windows PowerShell 5.1 does not set $PSScriptRoot yet when evaluating the parameter defaults.
$defaultToolsDir = Join-Path $PSScriptRoot ".tools"
if (!$ToolsDir) {
    $ToolsDir = $defaultToolsDir
}

# Invoke-WebRequest is very slow when it draws its progress bar.
$ProgressPreference = "SilentlyContinue"

# Pinned versions. When updating, change the URL and its checksum together.
$Jdk = @{
    # Eclipse Temurin 21 (LTS). The Android Gradle plugin needs JDK 17 or later.
    Url       = "https://github.com/adoptium/temurin21-binaries/releases/download/jdk-21.0.13.1%2B2/OpenJDK21U-jdk_x64_windows_hotspot_21.0.13.1_2.zip"
    Algorithm = "SHA256"
    Hash      = "bbebea1469996b276683c9299c227b294f85c847039c82633218186a4ad4fbf2"
}
$Node = @{
    # Node.js 26 (LTS), with npm.
    Url       = "https://nodejs.org/dist/v26.14.0/node-v26.14.0-win-x64.zip"
    Algorithm = "SHA256"
    Hash      = "3a86e25cddbf8d669289f91130c59ba6b0d4a0f4726a5a1d85f26ea50806920c"
}
$CmdlineTools = @{
    # Android SDK command-line tools 24.0, which include the Android CLI (android.exe).
    Url       = "https://dl.google.com/android/repository/commandlinetools-win-17093898_latest.zip"
    Algorithm = "SHA1"
    Hash      = "967ec3b35648fec8bb5720e2745b04073767a1ce"
}
# Installed by the Android CLI, which checks their checksums itself. Its package names use "/" where sdkmanager used
# ";". Keep in sync with app/build.gradle.kts.
$SdkPackages = @(
    "platform-tools",
    "platforms/android-36",
    "build-tools/36.1.0"
)

$jdkDir = Join-Path $ToolsDir "jdk"
$sdkDir = Join-Path $ToolsDir "android-sdk"
$nodeDir = Join-Path $ToolsDir "node"
$downloadDir = Join-Path $ToolsDir "downloads"

# Download a file (unless already there) and check its checksum.
function Get-VerifiedDownload([hashtable]$Item) {
    $file = Join-Path $downloadDir ([IO.Path]::GetFileName(([Uri]$Item.Url).LocalPath))
    if ((Test-Path $file) -and (Get-FileHash $file -Algorithm $Item.Algorithm).Hash -eq $Item.Hash) {
        return $file
    }

    Write-Host "Downloading $($Item.Url)"
    Invoke-WebRequest -Uri $Item.Url -OutFile $file -UseBasicParsing
    $actual = (Get-FileHash $file -Algorithm $Item.Algorithm).Hash
    if ($actual -ne $Item.Hash) {
        Remove-Item $file
        throw "Checksum mismatch for $($Item.Url): expected $($Item.Hash), got $actual"
    }
    return $file
}

# Extract a zip into a new folder. The tar.exe that comes with Windows is much faster than Expand-Archive.
function Expand-Zip([string]$File, [string]$Destination) {
    New-Item -ItemType Directory -Force $Destination | Out-Null
    $tar = Join-Path $env:SystemRoot "System32\tar.exe"
    if (Test-Path $tar) {
        & $tar -xf $File -C $Destination
        if ($LASTEXITCODE) {
            throw "Failed to extract $File"
        }
    }
    else {
        Expand-Archive -Path $File -DestinationPath $Destination
    }
}

# Install an archive whose content is a single top-level folder. A marker file records which archive was installed,
# so that changing a pinned version replaces the folder.
function Install-Archive([hashtable]$Item, [string]$Destination) {
    $marker = Join-Path $Destination ".installed-from"
    if ((Test-Path $marker) -and (Get-Content $marker -Raw).Trim() -eq $Item.Url) {
        Write-Host "Already installed: $Destination"
        return
    }

    $file = Get-VerifiedDownload $Item
    $staging = Join-Path $ToolsDir "staging"
    if (Test-Path $staging) {
        Remove-Item -Recurse -Force $staging
    }
    Write-Host "Extracting $file"
    Expand-Zip $file $staging
    $content = @(Get-ChildItem $staging)
    if ($content.Count -ne 1 -or !$content[0].PSIsContainer) {
        throw "Unexpected content in $file"
    }

    if (Test-Path $Destination) {
        Remove-Item -Recurse -Force $Destination
    }
    New-Item -ItemType Directory -Force (Split-Path $Destination) | Out-Null
    Move-Item $content[0].FullName $Destination
    Remove-Item -Recurse -Force $staging
    Set-Content -Path $marker -Value $Item.Url
}

New-Item -ItemType Directory -Force $downloadDir | Out-Null

# JDK.
Install-Archive $Jdk $jdkDir
$env:JAVA_HOME = $jdkDir

# Node.js. build.ps1 puts it on the PATH.
Install-Archive $Node $nodeDir

# Android SDK. The command-line tools must live in cmdline-tools\latest. sdkmanager is now a batch file that forwards
# to the Android CLI, and cmd.exe would split the package names at ";", so we call the Android CLI directly.
Install-Archive $CmdlineTools (Join-Path $sdkDir "cmdline-tools\latest")
$androidCli = Join-Path $sdkDir "cmdline-tools\latest\bin\android.exe"

Write-Host "Installing $($SdkPackages -join ', ')"
& $androidCli "--sdk=$sdkDir" sdk install @SdkPackages
if ($LASTEXITCODE) {
    throw "Failed to install the Android SDK packages"
}

# Tell Gradle where the SDK is (only when the tools are in their default location, which is what the build uses).
if ($ToolsDir -eq $defaultToolsDir) {
    $escaped = $sdkDir.Replace("\", "\\").Replace(":", "\:")
    Set-Content -Path (Join-Path $PSScriptRoot "local.properties") -Value "sdk.dir=$escaped" -Encoding ASCII
}

Write-Host ""
Write-Host "Done. JAVA_HOME=$jdkDir"
Write-Host "      Node.js=$nodeDir"
Write-Host "      ANDROID_HOME=$sdkDir"
Write-Host "Build with .\build.ps1"
