# Compila en WSL (sin admin). Ruta /mnt/<unidad>/... calculada a mano (wslpath fallaba).
$dir = Split-Path -Parent $PSCommandPath
$drive = $dir.Substring(0,1).ToLower()
$wdir = "/mnt/$drive" + ($dir.Substring(2) -replace '\\','/')
Set-Content -Path (Join-Path $dir 'status.txt') -Value "compilando en WSL ($wdir/build.sh): puede tardar"
& wsl.exe -d Ubuntu -u root -- bash "$wdir/build.sh"
$code = $LASTEXITCODE
if ($code -eq 0) { Set-Content (Join-Path $dir 'status.txt') "BUILD OK" }
else { Set-Content (Join-Path $dir 'status.txt') "ERROR: build codigo $code; ver build.log" }
