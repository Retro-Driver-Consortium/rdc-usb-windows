Option Explicit

Dim cim, adapter, config, tcp
Set cim = GetObject("winmgmts:\\.\root\cimv2")
For Each adapter In cim.ExecQuery("SELECT * FROM Win32_NetworkAdapter WHERE ConfigManagerErrorCode = 0")
    If IsThunderboltId(adapter.PNPDeviceID) Then
        If Not IsNull(adapter.NetConnectionID) Then
            If WScript.Arguments(0) = "name" Then
                WScript.Echo adapter.NetConnectionID
                WScript.Quit 0
            End If

            ' The persistent settings are readable before the cable has a peer.
            Set config = cim.Get("Win32_NetworkAdapterConfiguration.Index=" & adapter.Index)
            tcp = "HKLM\SYSTEM\CurrentControlSet\Services\Tcpip\Parameters\Interfaces\" & config.SettingID & "\"
            If HasStaticAddress(CreateObject("WScript.Shell"), tcp) Then
                WScript.Quit 0
            End If
            WScript.Quit 1
        End If
    End If
Next
WScript.Quit 1

Function IsThunderboltId(instanceId)
    IsThunderboltId = False
    If IsNull(instanceId) Then Exit Function
    IsThunderboltId = InStr(1, instanceId, "RDCUCM\TBNET\", vbTextCompare) = 1
End Function

Function HasStaticAddress(shell, tcp)
    Dim dhcp, ip, mask, readable
    HasStaticAddress = False

    On Error Resume Next
    dhcp = shell.RegRead(tcp & "EnableDHCP")
    ip = shell.RegRead(tcp & "IPAddress")
    mask = shell.RegRead(tcp & "SubnetMask")
    readable = Err.Number = 0
    On Error GoTo 0

    If Not readable Then Exit Function
    If VarType(dhcp) <> vbLong Then Exit Function
    If dhcp <> 0 Then Exit Function
    If Not IsArray(ip) Or Not IsArray(mask) Then Exit Function
    If UBound(ip) < 0 Or UBound(mask) < 0 Then Exit Function
    HasStaticAddress = ip(0) = "10.99.0.2" And mask(0) = "255.255.255.0"
End Function
