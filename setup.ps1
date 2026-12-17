$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
New-Item .tools -ItemType Directory -Force | Out-Null
Set-Location .tools
function Install-Archive($pattern,$url) {
    if (Test-Path $pattern) { return }
    $zip = Split-Path $url -Leaf
    curl.exe -fsSL --retry 2 $url -o $zip
    if ($LASTEXITCODE) { throw "Download failed $url" }
    tar.exe -xf $zip
    if ($LASTEXITCODE -or !(Test-Path $pattern)) { throw "Extraction failed $zip" }
}
$base = 'https://dl.google.com/android/repository'
Install-Archive 'platform-tools/adb.exe' "$base/platform-tools-latest-windows.zip"
Install-Archive 'android-ndk-r25c/ndk-build.cmd' "$base/android-ndk-r25c-windows.zip"
Install-Archive 'android-14/aapt.exe' "$base/build-tools_r34-windows.zip"
Install-Archive 'android-34/android.jar' "$base/platform-34-ext7_r03.zip"
Install-Archive '*/bin/keytool.exe' 'https://corretto.aws/downloads/latest/amazon-corretto-17-x64-windows-jdk.zip'
Set-Location $PSScriptRoot

