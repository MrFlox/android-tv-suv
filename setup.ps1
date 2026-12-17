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
if (!(Test-Path 'lua-5.4.8/src/lua.h')) {
    curl.exe -fsSL --retry 2 https://www.lua.org/ftp/lua-5.4.8.tar.gz -o lua.tar.gz
    if ($LASTEXITCODE -or (Get-FileHash lua.tar.gz).Hash -ne '4F18DDAE154E793E46EEAB727C59EF1C0C0C2B744E7B94219710D76F530629AE') { throw 'Lua download or checksum failed' }
    tar.exe -xf lua.tar.gz
    if ($LASTEXITCODE) {throw 'Lua extraction failed'}
}
Install-Archive 'platform-tools/adb.exe' "$base/platform-tools-latest-windows.zip"
Install-Archive 'android-ndk-r25c/ndk-build.cmd' "$base/android-ndk-r25c-windows.zip"
Install-Archive 'android-14/aapt.exe' "$base/build-tools_r34-windows.zip"
Install-Archive 'android-34/android.jar' "$base/platform-34-ext7_r03.zip"
Install-Archive '*/bin/keytool.exe' 'https://corretto.aws/downloads/latest/amazon-corretto-17-x64-windows-jdk.zip'
Set-Location $PSScriptRoot

