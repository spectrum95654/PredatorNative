# Run as the intended Windows user (elevated if needed). No service or resident helper.
[CmdletBinding()]
param([string]$Exe = (Join-Path $PSScriptRoot 'PredatorSenseNative.exe'), [switch]$EnableResume)
$ErrorActionPreference = 'Stop'
$principal = [Security.Principal.WindowsPrincipal]::new([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Run this script as administrator, using the same Windows account that owns settings.ini.' }
$Exe = (Resolve-Path -LiteralPath $Exe).Path
if ([IO.Path]::GetFileName($Exe) -ne 'PredatorSenseNative.exe') { throw 'Select PredatorSenseNative.exe.' }
$sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$name = "PredatorRGB-Restore-$sid"
$escaped = [Security.SecurityElement]::Escape($Exe)
$resume = ''
if ($EnableResume) {
    # Candidate only: validate this System event on the actual PHN16-73 first.
    $resume = '<EventTrigger><Enabled>true</Enabled><Subscription>&lt;QueryList&gt;&lt;Query Id="0" Path="System"&gt;&lt;Select Path="System"&gt;*[System[Provider[@Name="Microsoft-Windows-Power-Troubleshooter"] and EventID=1]]&lt;/Select&gt;&lt;/Query&gt;&lt;/QueryList&gt;</Subscription><Delay>PT5S</Delay></EventTrigger>'
}
$xml = @"
<Task version="1.4" xmlns="http://schemas.microsoft.com/windows/2004/02/mit/task">
  <Triggers><LogonTrigger><Enabled>true</Enabled><UserId>$sid</UserId><Delay>PT10S</Delay></LogonTrigger>$resume</Triggers>
  <Principals><Principal id="User"><UserId>$sid</UserId><LogonType>InteractiveToken</LogonType><RunLevel>HighestAvailable</RunLevel></Principal></Principals>
  <Settings><MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy><DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries><StopIfGoingOnBatteries>false</StopIfGoingOnBatteries><AllowHardTerminate>true</AllowHardTerminate><StartWhenAvailable>false</StartWhenAvailable><Enabled>true</Enabled><ExecutionTimeLimit>PT2M</ExecutionTimeLimit></Settings>
  <Actions Context="User"><Exec><Command>$escaped</Command><Arguments>--restore</Arguments></Exec></Actions>
</Task>
"@
Register-ScheduledTask -TaskName $name -Xml $xml -Force | Out-Null
Write-Host "Registered $name. Uses saved RGB preferences only. No automatic hardware test performed."
