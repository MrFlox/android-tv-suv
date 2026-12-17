param([switch]$Deploy, [string]$Device='192.168.0.134:5555')
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
function Invoke-Checked($exe) {
    & $exe @args
    if ($LASTEXITCODE) { throw "$exe failed ($LASTEXITCODE)" }
}
$ndk="$PSScriptRoot\.tools\android-ndk-r25c"
$bin="$ndk\toolchains\llvm\prebuilt\windows-x86_64\bin"
$glue="$ndk\sources\android\native_app_glue"
$bt="$PSScriptRoot\.tools\android-14"
$jdk=(Get-Item .tools\*\bin\keytool.exe).Directory.FullName
$jar=(Get-Item .tools\android-34\android.jar).FullName
New-Item build/lib/armeabi-v7a -ItemType Directory -Force | Out-Null
$flags=@('--target=armv7a-linux-androideabi24','-O3','-fPIC',"-I$glue")
Invoke-Checked "$bin\clang.exe" @flags -c "$glue\android_native_app_glue.c" -o build/glue.o
Invoke-Checked "$bin\clang++.exe" @flags -std=c++17 -Wall -shared -static-libstdc++ -fno-exceptions -fno-rtti '-Wl,--no-undefined' -s main.cpp build/glue.o -landroid -lOpenSLES -llog -lEGL -lGLESv2 -o build/lib/armeabi-v7a/libmist.so
Invoke-Checked "$bt\aapt.exe" package -f -S res -A assets -M AndroidManifest.xml -I $jar -F build/raw.apk
Push-Location build
try { Invoke-Checked "$bt\aapt.exe" add raw.apk lib/armeabi-v7a/libmist.so } finally { Pop-Location }
Invoke-Checked "$bt\zipalign.exe" -f 4 build/raw.apk build/aligned.apk
$key='.tools/debug.jks'
if (!(Test-Path $key)) {
    Invoke-Checked "$jdk\keytool.exe" -genkeypair -keystore $key -storepass android -keypass android -alias debug -keyalg RSA -validity 10000 -dname 'CN=Mistvale Debug'
}
Invoke-Checked "$jdk\java.exe" -jar "$bt\lib\apksigner.jar" sign --ks $key --ks-pass pass:android --out build/Mistvale.apk build/aligned.apk
if ($Deploy) {
    $adb='.tools/platform-tools/adb.exe'
    Invoke-Checked $adb connect $Device
    Invoke-Checked $adb -s $Device install -r build/Mistvale.apk
    Invoke-Checked $adb -s $Device shell am start -W -n dev.andrew.mistvale/android.app.NativeActivity
}



