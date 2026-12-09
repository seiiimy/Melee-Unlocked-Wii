# Melee Wii + YouGame: instala WSL+Ubuntu (si falta) y compila. Se auto-eleva (un UAC).
# Logs: setup.log / build.log ; avance: status.txt
$dir = Split-Path -Parent $PSCommandPath
function Admin { ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator) }
if (-not (Admin)) {
  Start-Process powershell -Verb RunAs -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
  exit
}
Start-Transcript -Path (Join-Path $dir 'setup.log') -Append | Out-Null
function Status($s) { Set-Content -Path (Join-Path $dir 'status.txt') -Value $s; Write-Host "== $s" }

# Deteccion robusta: si wsl imprime la ayuda ("Uso:"/"Usage:"), WSL no esta instalado
$o = (& wsl.exe -l -q 2>&1 | Out-String)
$wslInstalled = -not ($o -match 'Uso:|Usage:')
$ubuntuOk = $false
if ($wslInstalled) { & wsl.exe -d Ubuntu -u root -- true 2>$null; $ubuntuOk = ($LASTEXITCODE -eq 0) }

if (-not $ubuntuOk) {
  Status 'instalando WSL + Ubuntu'
  & wsl.exe --install -d Ubuntu --no-launch
  & wsl.exe -d Ubuntu -u root -- true 2>$null
  $ubuntuOk = ($LASTEXITCODE -eq 0)
  if (-not $ubuntuOk) {
    Status 'REINICIAR: WSL se instalo. Reinicia la PC y vuelve a ejecutar SETUP.bat (clic derecho > Ejecutar como administrador).'
    Stop-Transcript | Out-Null; exit
  }
}

$wdir = (& wsl.exe -d Ubuntu -u root -- wslpath -a "$dir" | Out-String).Trim()
Status "compilando en WSL ($wdir/build.sh): tarda, se puede dejar solo"
& wsl.exe -d Ubuntu -u root -- bash "$wdir/build.sh"
$code = $LASTEXITCODE
if ($code -ne 0) { Status "ERROR: el build termino con codigo $code; ver build.log" }
Stop-Transcript | Out-Null
