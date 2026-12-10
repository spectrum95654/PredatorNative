[CmdletBinding()]
param([string]$Exe = (Join-Path $PSScriptRoot 'PredatorSenseNative.exe'))
$ErrorActionPreference = 'Stop'
$sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$name = "PredatorHotkeys-$sid"
if (Get-ScheduledTask -TaskName $name -ErrorAction SilentlyContinue) { Unregister-ScheduledTask -TaskName $name -Confirm:$false }
if (Test-Path -LiteralPath $Exe) { Start-Process -FilePath (Resolve-Path -LiteralPath $Exe).Path -ArgumentList '--stop-hotkeys' -Wait }
