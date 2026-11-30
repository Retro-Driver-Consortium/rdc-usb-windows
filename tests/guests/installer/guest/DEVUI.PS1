# Exercise the visible Device Manager wizard in the English Windows 10 guest.
param(
    [Parameter(Mandatory)][ValidateSet('install','rollback')][string]$Action,
    [Parameter(Mandatory)][string]$HardwareId,
    [string]$Inf
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes,System.Windows.Forms
$desktop = [Windows.Automation.AutomationElement]::RootElement
$descendants = [Windows.Automation.TreeScope]::Descendants
$children = [Windows.Automation.TreeScope]::Children
$nameProperty = [Windows.Automation.AutomationElement]::NameProperty
$controlProperty = [Windows.Automation.AutomationElement]::ControlTypeProperty

function Named($Root, $Scope, [string]$Name, $Type) {
    $byName = New-Object Windows.Automation.PropertyCondition($nameProperty, $Name)
    if ($Type) {
        $byType = New-Object Windows.Automation.PropertyCondition($controlProperty, $Type)
        $byName = New-Object Windows.Automation.AndCondition($byName, $byType)
    }
    $Root.FindFirst($Scope, $byName)
}

function Wait-Ui([string]$Description, [scriptblock]$Find, [int]$Seconds = 45) {
    $timeout = [Diagnostics.Stopwatch]::StartNew()
    do {
        try { $item = & $Find } catch [Windows.Automation.ElementNotAvailableException] { $item = $null }
        if ($item) { return $item }
        Start-Sleep -Milliseconds 500
    } while ($timeout.Elapsed.TotalSeconds -lt $Seconds)
    throw "Timed out waiting for $Description"
}

function Press($Element) {
    if (!$Element.Current.IsEnabled) { throw "Disabled control: $($Element.Current.Name)" }
    "UI invoke $($Element.Current.Name)"
    $Element.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke()
}

function Dialog([string]$Name) {
    $hit = Named $desktop $children $Name $null
    if ($hit) { return $hit }
    foreach ($window in $desktop.FindAll($children, [Windows.Automation.Condition]::TrueCondition)) {
        if ($window.Current.ProcessId -eq $manager.Current.ProcessId -or
            $window.Current.Name -like 'Update Driver*') {
            $nested = Named $window $descendants $Name $null
            if ($nested) { return $nested }
        }
    }
}

function Wizard {
    foreach ($window in $desktop.FindAll($children, [Windows.Automation.Condition]::TrueCondition)) {
        if ($window.Current.Name -like 'Update Drivers*' -or
            $window.Current.Name -like 'Update Driver Software*') { return $window }
    }
}

function Wizard-Button([string[]]$Names) {
    $item = Wait-Ui ($Names -join ' / ') {
        $wizard = Wizard
        if ($wizard) {
            foreach ($name in $Names) {
                $hit = Named $wizard $descendants $name $null
                if ($hit) { return $hit }
            }
        }
    }
    Press $item
}

try {
    if ($Action -eq 'install' -and !(Test-Path -LiteralPath $Inf -PathType Leaf)) { throw "Missing INF $Inf" }
    $match = @(Get-WmiObject Win32_PnPEntity | Where-Object { $_.PNPDeviceID -like "$HardwareId*" })
    if ($match.Count -ne 1 -or !$match[0].Name) { throw 'Expected one named, present xHCI controller' }
    $caption = $match[0].Name
    "UI target $($match[0].PNPDeviceID) $caption"
    [void][Diagnostics.Process]::Start("$env:windir\system32\mmc.exe", 'devmgmt.msc')
    $manager = Wait-Ui 'Device Manager' { Named $desktop $children 'Device Manager' $null }
    $treeItem = [Windows.Automation.ControlType]::TreeItem
    $usb = Wait-Ui 'USB controllers node' {
        Named $manager $descendants 'Universal Serial Bus controllers' $treeItem
    }
    $usb.GetCurrentPattern([Windows.Automation.ExpandCollapsePattern]::Pattern).Expand()
    $controller = Wait-Ui $caption { Named $usb $descendants $caption $treeItem }
    $controller.SetFocus()
    [Windows.Forms.SendKeys]::SendWait('%{ENTER}')
    $properties = Wait-Ui 'controller properties' { Dialog "$caption Properties" }
    $tab = Wait-Ui 'Driver tab' {
        Named $properties $descendants 'Driver' ([Windows.Automation.ControlType]::TabItem)
    }
    $tab.GetCurrentPattern([Windows.Automation.SelectionItemPattern]::Pattern).Select()
    $button = [Windows.Automation.ControlType]::Button

    if ($Action -eq 'install') {
        Press (Wait-Ui 'Update Driver' { Named $properties $descendants 'Update Driver' $button })
        Wizard-Button @('Browse my computer for drivers','Browse my computer for driver software')
        Wizard-Button @('Let me pick from a list of available drivers on my computer',
                        'Let me pick from a list of device drivers on my computer')
        Wizard-Button @('Have Disk...','Have Disk')
        $disk = Wait-Ui 'Install From Disk' { Dialog 'Install From Disk' }
        $edit = $disk.FindFirst($descendants, (New-Object Windows.Automation.PropertyCondition(
            $controlProperty, [Windows.Automation.ControlType]::Edit)))
        if (!$edit) { throw 'Install From Disk has no source field' }
        $edit.GetCurrentPattern([Windows.Automation.ValuePattern]::Pattern).SetValue($Inf)
        Press (Named $disk $descendants 'OK' $button)
        $model = Wait-Ui 'RDC driver in the Have Disk list' {
            $wizard = Wizard
            if ($wizard) {
                foreach ($entry in $wizard.FindAll($descendants, (New-Object Windows.Automation.PropertyCondition(
                        $controlProperty, [Windows.Automation.ControlType]::ListItem)))) {
                    if ($entry.Current.Name -like '* (RDC)') { return $entry }
                }
            }
        }
        $model.GetCurrentPattern([Windows.Automation.SelectionItemPattern]::Pattern).Select()
        Wizard-Button @('Next')
        $done = Wait-Ui 'successful driver update' {
            $wizard = Wizard
            if ($wizard) {
                Named $wizard $descendants 'Windows has successfully updated your drivers' $null
            }
        } 120
        "UI completed $($done.Current.Name)"
        Wizard-Button @('Close')
    } else {
        Press (Wait-Ui 'Roll Back Driver' { Named $properties $descendants 'Roll Back Driver' $button })
        $rollback = Wait-Ui 'Driver Package rollback dialog' {
            Dialog 'Driver Package rollback'
        }
        $why = $rollback.FindFirst($descendants, (New-Object Windows.Automation.PropertyCondition(
            $controlProperty, [Windows.Automation.ControlType]::RadioButton)))
        if ($why) { $why.GetCurrentPattern([Windows.Automation.SelectionItemPattern]::Pattern).Select() }
        Press (Wait-Ui 'rollback confirmation' {
            $yes = Named $rollback $descendants 'Yes' $button
            if ($yes -and $yes.Current.IsEnabled) { $yes }
        })
        "UI completed Roll Back Driver confirmation"
    }
    exit 0
} catch {
    Write-Output "UI failed: $_"
    exit 2
}
