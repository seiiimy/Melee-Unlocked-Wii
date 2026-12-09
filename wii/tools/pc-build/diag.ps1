$dir = Split-Path -Parent $PSCommandPath
$out = Join-Path $dir 'diag.txt'
"=== wsl -l -v" | Out-File $out -Encoding utf8
((& wsl.exe -l -v) | Out-String) -replace "`0",'' | Out-File $out -Append -Encoding utf8
"=== registro de distros (HKCU Lxss)" | Out-File $out -Append -Encoding utf8
Get-ChildItem HKCU:\Software\Microsoft\Windows\CurrentVersion\Lxss -ErrorAction SilentlyContinue | ForEach-Object { $p = Get-ItemProperty $_.PSPath; "$($p.DistributionName)  ->  $($p.BasePath)" } | Out-File $out -Append -Encoding utf8
"=== apps Ubuntu instaladas" | Out-File $out -Append -Encoding utf8
Get-AppxPackage *Ubuntu* | Select Name,Version | Out-String | Out-File $out -Append -Encoding utf8
$drive = $dir.Substring(0,1).ToLower(); $wdir = "/mnt/$drive" + ($dir.Substring(2) -replace '\\','/')
& wsl.exe -d Ubuntu -u root -- bash "$wdir/diag.sh" 2>&1 | Out-File $out -Append -Encoding utf8
"=== fin" | Out-File $out -Append -Encoding utf8
