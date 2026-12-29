# Diagnostic only. No setting changes and no automatic uploads.
param([switch]$IncludeBinaries)
$ErrorActionPreference = 'Stop'
$folder = Join-Path ([Environment]::GetFolderPath('Desktop')) ('Predator_WindowsToggles_' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $folder | Out-Null
$cv = Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion'
"Build=$($cv.CurrentBuildNumber).$($cv.UBR); DisplayVersion=$($cv.DisplayVersion)" | Set-Content (Join-Path $folder 'Build.txt')
$names = @('SettingsHandlers_OneCore_BatterySaver.dll','SettingsHandlers_BatteryUsage.dll','SettingsHandlers_QuickActions.dll','SettingsHandlers_Display.dll','powrprof.dll','umpowr.dll','Windows.Internal.Power.dll','ShellHost.exe')
$paths = @($names | ForEach-Object { Join-Path "$env:windir\System32" $_ })
$paths += Join-Path "$env:windir\ImmersiveControlPanel" 'SystemSettings.dll'
$paths += Join-Path "$env:windir\ImmersiveControlPanel" 'SystemSettings.exe'
$records = foreach ($p in $paths) {
 if (Test-Path -LiteralPath $p -PathType Leaf) {
  $f = Get-Item -LiteralPath $p
  if ($IncludeBinaries) { Copy-Item -LiteralPath $p -Destination $folder }
  [pscustomobject]@{ Name=$f.Name; Version=$f.VersionInfo.FileVersion; SHA256=(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash; Length=$f.Length }
 }
}
$records | Export-Csv -NoTypeInformation -Path (Join-Path $folder 'Files.csv')
foreach ($branch in @('Current','Cloud')) {
 $key = "HKCU:\Software\Microsoft\Windows\CurrentVersion\CloudStore\Store\DefaultAccount\$branch\default`$windows.data.bluelightreduction.bluelightreductionstate\windows.data.bluelightreduction.bluelightreductionstate"
 if (Test-Path -LiteralPath $key) { $data=(Get-ItemProperty -LiteralPath $key -Name Data).Data; [IO.File]::WriteAllBytes((Join-Path $folder "NightLight-$branch.bin"),[byte[]]$data) }
}
Write-Host "Diagnostic saved: $folder"
