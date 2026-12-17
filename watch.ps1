#Requires -Version 7.0
param([string]$Device='192.168.0.134:5555',[switch]$Once,[switch]$Stop)
$ErrorActionPreference='Stop'
$adb=Join-Path $PSScriptRoot '.tools/platform-tools/adb.exe'
$source=Join-Path $PSScriptRoot 'assets/game.lua'
$marker=Join-Path $PSScriptRoot 'build/watch.pid'
if ($Stop) {
    if (Test-Path $marker) {Remove-Item -LiteralPath $marker}
    return
}
function Send-GameScript([string]$Text) {
    # Preserve UTF-8 bytes. Only rename after adb has sent the entire file.
    $bytes=[Text.Encoding]::UTF8.GetBytes($Text.Replace("`r`n","`n"))
    if ($bytes.Length -gt 32768) {throw 'game.lua exceeds 32 KiB'}
    $command="run-as dev.andrew.mistvale sh -c 'cat > files/live.tmp && test `$(wc -c < files/live.tmp) -eq $($bytes.Length) && mv files/live.tmp files/reload.lua'"
    $start=[Diagnostics.ProcessStartInfo]::new($adb)
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.RedirectStandardInput=$true
    foreach($arg in @('-s',$Device,'shell','-T',$command)){$start.ArgumentList.Add($arg)}
    $process=[Diagnostics.Process]::Start($start)
    try {
        $process.StandardInput.BaseStream.Write($bytes,0,$bytes.Length)
        $process.StandardInput.Close()
        if (!$process.WaitForExit(10000)) { $process.Kill(); throw 'ADB timeout' }
        if ($process.ExitCode) {throw 'ADB transfer failed. Check the connection and the debug APK.'}
    } finally { $process.Dispose() }
    Write-Output "$(Get-Date -Format HH:mm:ss) Sent game.lua ($($bytes.Length) bytes)"
}
if($Once){
    Send-GameScript ([IO.File]::ReadAllText($source))
    return
}
New-Item (Split-Path $marker) -ItemType Directory -Force | Out-Null
Set-Content $marker $PID
$last=$null
$nextCheck=Get-Date
$gameId=''
try {
    while((Test-Path $marker) -and (Get-Content $marker -ErrorAction Ignore) -eq $PID){
        try {
            if((Get-Date) -ge $nextCheck){
                $nextCheck=(Get-Date).AddSeconds(8)
                $current=& $adb -s $Device shell pidof dev.andrew.mistvale
                if($current -ne $gameId){ $last=$null; $gameId=$current }
            }
            $stamp=(Get-Item $source).LastWriteTimeUtc.Ticks
            if ($stamp -ne $last) {
                Start-Sleep -Milliseconds 120
                if((Get-Item $source).LastWriteTimeUtc.Ticks -ne $stamp){continue}
                Send-GameScript ([IO.File]::ReadAllText($source))
                $last=$stamp
            }
        } catch {
            Write-Warning $_
            Start-Sleep -Seconds 3
            & $adb connect $Device
        }
        Start-Sleep -Milliseconds 180
    }
} finally {
    if((Get-Content $marker -ErrorAction Ignore) -eq $PID){Remove-Item -LiteralPath $marker}
}
