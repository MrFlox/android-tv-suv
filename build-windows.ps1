param([switch]$Test)
$ErrorActionPreference = 'Stop'
function Invoke-Checked($exe) {
    & $exe @args
    if ($LASTEXITCODE) { throw "$exe failed ($LASTEXITCODE)" }
}
function Install-Archive($url, $hash, $marker) {
    if (Test-Path $marker) { return }
    $archive = "$tools/$(Split-Path $url -Leaf)"
    if (!(Test-Path $archive)) {
        Invoke-Checked curl.exe -fSL --retry 2 -o $archive $url
    }
    if ((Get-FileHash $archive).Hash -ne $hash) { throw "Invalid checksum: $archive" }
    Invoke-Checked tar.exe -xf $archive -C $tools
}
$tools = "$PSScriptRoot/.tools"
$obj = "$PSScriptRoot/build/winobj"
$out = "$PSScriptRoot/build/windows"
New-Item -ItemType Directory -Force -Path $tools,$obj,$out | Out-Null
$oldTemp,$oldTmp = $env:TEMP,$env:TMP
Push-Location $obj
try {
    $env:TEMP = $env:TMP = $obj
    $llvm = 'llvm-mingw-20240619-ucrt-x86_64'
    $bin = "$tools/$llvm/bin"
    $sdl = "$tools/SDL2-2.30.11/x86_64-w64-mingw32"
    $lua = "$tools/lua-5.4.8/src"
    Install-Archive "https://github.com/mstorsjo/llvm-mingw/releases/download/20240619/$llvm.zip" '810703594A7E3EEA03385B5329C7EA3BD65F5E496B44CF1B68C17FF436D265E7' "$bin/clang++.exe"
    Install-Archive 'https://www.libsdl.org/release/SDL2-devel-2.30.11-mingw.tar.gz' '0590DB0A47B564AAB92499ED03EAA75DB9AEE17C371080CAA3B05DF9D49D9FF9' "$sdl/lib/libSDL2.a"
    Install-Archive 'https://www.lua.org/ftp/lua-5.4.8.tar.gz' '4F18DDAE154E793E46EEAB727C59EF1C0C0C2B744E7B94219710D76F530629AE' "$lua/lua.h"
    if (!(Test-Path lua-5.4.8.a)) {
        $sources = 'lapi lcode lctype ldebug ldo ldump lfunc lgc llex lmem lobject lopcodes lparser lstate lstring ltable ltm lundump lvm lzio lauxlib lmathlib'.Split(' ')
        $files = $sources | ForEach-Object { "$lua/$_.c" }
        $objects = $sources | ForEach-Object { "$_.o" }
        Invoke-Checked "$bin/clang.exe" -O2 -c @files
        Invoke-Checked "$bin/llvm-ar.exe" rcs lua-5.4.8.a @objects
    }
    $png = [IO.File]::ReadAllBytes("$PSScriptRoot/res/drawable-xhdpi/icon.png")
    $ico = [IO.BinaryWriter]::new([IO.File]::Create("$obj/game.ico"))
    try {
        $ico.Write([byte[]](0,0,1,0,1,0,$png[19],$png[23],0,0,1,0,32,0))
        $ico.Write([int]$png.Length)
        $ico.Write([int]22)
        $ico.Write($png)
    } finally { $ico.Dispose() }
    $rc = @('1 ICON "game.ico"', 'SDL_LICENSE RCDATA "../../.tools/SDL2-2.30.11/LICENSE.txt"')
    foreach ($asset in Get-ChildItem "$PSScriptRoot/assets" -File) {
        $id = $asset.Name -replace '[^a-zA-Z0-9]', '_'
        $rc += ('{0} RCDATA "../../assets/{1}"' -f $id,$asset.Name)
    }
    Set-Content game.rc $rc -Encoding ascii
    Invoke-Checked "$bin/windres.exe" -i game.rc -o game.o -O coff
    $libs = '-lopengl32 -ldinput8 -ldxguid -ldxerr8 -luser32 -lgdi32 -lwinmm -limm32 -lole32 -loleaut32 -lshell32 -lsetupapi -lversion -luuid'.Split(' ')
    Invoke-Checked "$bin/clang++.exe" -std=c++17 -O3 -Wall -static -mwindows -s "-I$lua" "-I$sdl/include/SDL2" ../../windows.cpp game.o lua-5.4.8.a "$sdl/lib/libSDL2.a" @libs -o "$out/Mistvale.exe"
    if ($Test) {
        $p = Start-Process "$out/Mistvale.exe" -WorkingDirectory $out -WindowStyle Hidden -ArgumentList '--smoke-test' -Wait -PassThru
        if ($p.ExitCode) { throw "Smoke test failed ($($p.ExitCode))" }
    }
    Get-Item "$out/Mistvale.exe"
} finally {
    Pop-Location
    $env:TEMP,$env:TMP = $oldTemp,$oldTmp
}
