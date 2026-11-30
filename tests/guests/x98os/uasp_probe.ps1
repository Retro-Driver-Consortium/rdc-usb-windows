# Windows 7 PowerShell 2 compatible. Only the unique run-owned disk is formatted.
$ErrorActionPreference='Stop'
try {
    $os=Get-WmiObject Win32_OperatingSystem
    if($os.Version -ne '6.1.7601' -or $os.OSArchitecture -notmatch '64'){throw 'requires Windows 7 SP1 x64'}
    Write-Output 'OS 6.1.7601 64'
    $nodes=@(Get-WmiObject Win32_PnPEntity)
    $hcd=@($nodes | Where-Object {$_.PNPDeviceID -like 'PCI\VEN_1B36&DEV_000D*'})
    $uas=@($nodes | Where-Object {$_.PNPDeviceID -like 'USB\VID_174C&PID_5106*'})
    foreach($n in $hcd+$uas){Write-Output ('NODE {0} service={1} problem={2} status={3}' -f $n.PNPDeviceID,$n.Service,$n.ConfigManagerErrorCode,$n.Status)}
    if($hcd.Count -ne 1 -or $hcd[0].Service -ine 'rdcuxhci' -or $hcd[0].ConfigManagerErrorCode -ne 0){throw 'HCD not started on rdcuxhci'}
    Write-Output 'HCD rdcuxhci STARTED'
    if($uas.Count -ne 1 -or $uas[0].Service -ine 'UASPStor' -or $uas[0].ConfigManagerErrorCode -ne 0){throw 'UAS not started on UASPStor (including Code 10)'}
    Write-Output 'UAS UASPStor STARTED'
    $version=[Diagnostics.FileVersionInfo]::GetVersionInfo("$env:SystemRoot\System32\drivers\uaspstor.sys")
    Write-Output ('UASP-VERSION '+$version.FileVersion)
    if($version.FileMajorPart -ne 6 -or $version.FileMinorPart -ne 2 -or $version.FileBuildPart -ne 9200){throw 'wrong UASPStor version'}
    # Follow the UASP SCSI controller association; a BOT disk cannot rescue this leg.
    $controllers=@(Get-WmiObject Win32_SCSIController | Where-Object {$_.PNPDeviceID -eq $uas[0].PNPDeviceID})
    if($controllers.Count -ne 1){throw 'no unique UASP SCSI controller'}
    $disks=@($controllers[0].GetRelated('Win32_DiskDrive'))
    if($disks.Count -ne 1){throw 'no unique UASP disk'}
    $d=$disks[0]
    Write-Output ('DISK-EVIDENCE {0} index={1} serial={2} bytes={3}' -f $d.PNPDeviceID,$d.Index,$d.SerialNumber,$d.Size)
    if($d.SerialNumber.Trim() -ne 'UASPTEST01' -or ([long]$d.Size -lt 125829120 -or [long]$d.Size -gt 134217728) -or $d.Index -eq 0){throw 'wrong disk identity or size'}
    Write-Output 'DISK UASPTEST01 VERIFIED'
    if(Test-Path 'U:\'){throw 'reserved letter U already used'}
    $dp=@("select disk $($d.Index)",'online disk noerr','attributes disk clear readonly','clean','create partition primary','format fs=ntfs quick label=UASPTEST','assign letter=U','exit')
    $dp | Set-Content -Encoding ascii C:\E0\UASDP.TXT
    & diskpart /s C:\E0\UASDP.TXT
    $vol=@($d.GetRelated('Win32_DiskPartition') | ForEach-Object {$_.GetRelated('Win32_LogicalDisk')} | Where-Object {$_.DeviceID -eq 'U:' -and $_.FileSystem -eq 'NTFS'})
    if($vol.Count -ne 1){throw 'diskpart did not produce the UASP NTFS volume'}
    Write-Output 'FORMAT PASS'
    $rng=New-Object System.Security.Cryptography.RNGCryptoServiceProvider
    $buf=New-Object byte[] 16777216
    for($r=1;$r -le 4;$r++){
        $rng.GetBytes($buf)
        [IO.File]::WriteAllBytes('C:\E0\UASSRC.BIN',$buf)
        Copy-Item C:\E0\UASSRC.BIN U:\UASTEST.BIN -Force
        Copy-Item U:\UASTEST.BIN C:\E0\UASBACK.BIN -Force
        & $env:SystemRoot\system32\fc.exe /b C:\E0\UASSRC.BIN C:\E0\UASBACK.BIN
        if($LASTEXITCODE -ne 0){throw "compare round $r failed"}
        # Flush and dismount before reading the device again, excluding a cache-only compare.
        & fsutil volume dismount U:
        if($LASTEXITCODE -ne 0){throw 'dismount failed'}
        Copy-Item U:\UASTEST.BIN C:\E0\UASBACK.BIN -Force
        & $env:SystemRoot\system32\fc.exe /b C:\E0\UASSRC.BIN C:\E0\UASBACK.BIN
        if($LASTEXITCODE -ne 0){throw "post-dismount compare round $r failed"}
        Write-Output "ROUND $r 16777216 PASS"
    }
    $rng.Dispose()
    Write-Output 'PROBE COMPLETE'
    exit 0
}catch{
    Write-Output ('FAIL '+$_.Exception.Message)
    exit 1
}
