# Limpia WSL Ubuntu (limpiar.sh) y achica su disco virtual (ext4.vhdx): un aviso de administrador (diskpart).
$dir = Split-Path -Parent $PSCommandPath
function Admin { ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator) }
if (-not (Admin)) { Start-Process powershell -Verb RunAs -ArgumentList "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""; exit }
$out = Join-Path $dir 'limpiar.txt'
"== C: libre antes: {0:N1} GB" -f ((Get-PSDrive C).Free/1GB) | Out-File $out -Encoding utf8
$drive = $dir.Substring(0,1).ToLower(); $wdir = "/mnt/$drive" + ($dir.Substring(2) -replace '\\','/')
((& wsl.exe -d Ubuntu -u root -- bash "$wdir/limpiar.sh" 2>&1) | Out-String) | Out-File $out -Append -Encoding utf8
& wsl.exe --shutdown
Start-Sleep -Seconds 3
$base = (Get-ChildItem HKCU:\Software\Microsoft\Windows\CurrentVersion\Lxss | ForEach-Object { Get-ItemProperty $_.PSPath } | Where-Object { $_.DistributionName -eq 'Ubuntu' }).BasePath -replace '^\\\\\?\\',''
$vhd = Join-Path $base 'ext4.vhdx'
"== vhdx antes: {0:N1} GB" -f ((Get-Item $vhd).Length/1GB) | Out-File $out -Append -Encoding utf8
$dp = Join-Path $env:TEMP 'compact_wsl.txt'
"select vdisk file=`"$vhd`"`r`nattach vdisk readonly`r`ncompact vdisk`r`ndetach vdisk`r`nexit" | Set-Content $dp -Encoding ascii
(& diskpart /s $dp 2>&1 | Out-String) | Out-File $out -Append -Encoding utf8
Remove-Item $dp
"== vhdx despues: {0:N1} GB" -f ((Get-Item $vhd).Length/1GB) | Out-File $out -Append -Encoding utf8
"== C: libre despues: {0:N1} GB" -f ((Get-PSDrive C).Free/1GB) | Out-File $out -Append -Encoding utf8
