# Force the external INF on the actual VID/PID hardware ID. The INF matches
# the class-compatible ID, but UpdateDriverForPlugAndPlayDevices takes an HWID.
param([string]$Medium)
$ErrorActionPreference='Stop'
try {
    $nodes=@(Get-WmiObject Win32_PnPEntity | Where-Object {$_.PNPDeviceID -like 'USB\VID_174C&PID_5106*'})
    if($nodes.Count -ne 1){throw 'no unique StoreJet interface to update'}
    $n=$nodes[0]
    Write-Output ('TARGET '+$n.PNPDeviceID)
    Write-Output ('COMPATIBLE '+($n.CompatibleID -join ';'))
    if($n.CompatibleID -notcontains 'USB\Class_08&SubClass_06&Prot_62'){throw 'UAS class-compatible ID absent'}
    $hw=@($n.HardwareID)
    if($hw.Count -eq 0){throw 'target hardware ID absent'}
    & "${Medium}:\RDCUDEV.EXE" update "${Medium}:\UASP\uaspstor.inf" $hw[0]
    exit $LASTEXITCODE
}catch{
    Write-Output ('FAIL '+$_.Exception.Message)
    exit 1
}
