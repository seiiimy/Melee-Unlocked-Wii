$dir = Split-Path -Parent $PSCommandPath
$out = Join-Path $dir 'diag.txt'
function W($s){ $s | Out-File $out -Append -Encoding utf8 }
"=== wsl -l -v" | Out-File $out -Encoding utf8
W (((& wsl.exe -l -v) | Out-String) -replace "`0",'')
W "=== distros registradas (nombre / carpeta / tamano disco)"
$names = @()
Get-ChildItem HKCU:\Software\Microsoft\Windows\CurrentVersion\Lxss -ErrorAction SilentlyContinue | ForEach-Object {
  $p = Get-ItemProperty $_.PSPath
  if ($p.DistributionName) {
    $names += $p.DistributionName
    $bp = $p.BasePath -replace '^\\\\\?\\',''
    $gb = 0; Get-ChildItem $bp -Recurse -Filter *.vhdx -ErrorAction SilentlyContinue | ForEach-Object { $gb += $_.Length }
    W ("{0}  |  {1}  |  {2:N1} GB  |  paquete: {3}" -f $p.DistributionName, $bp, ($gb/1GB), $p.PackageFamilyName)
  }
}
W "=== apps Ubuntu instaladas"
W (Get-AppxPackage *Ubuntu* | Select Name,Version,InstallLocation | Out-String)
W "=== disco C:"
W (Get-PSDrive C | Select Used,Free | Out-String)
foreach ($n in $names) {
  W "=== contenido de $n"
  W (((& wsl.exe -d $n -u root -- sh -c 'echo user: $(ls /home); du -sh /root /home /opt /var/cache/apt 2>/dev/null; ls -d /opt/devkitpro /root/melee* /root/*/ /home/*/* 2>/dev/null; df -h / | tail -1') | Out-String) -replace "`0",'')
}
$drive = $dir.Substring(0,1).ToLower(); $wdir = "/mnt/$drive" + ($dir.Substring(2) -replace '\\','/')
W "=== red devkitPro (desde Ubuntu)"
W ((& wsl.exe -d Ubuntu -u root -- bash "$wdir/diag.sh" 2>&1) | Out-String)
W "=== fin"
