# Read-only diagnostic for PHN16-73. Does not alter charging/calibration.
& {
    $ErrorActionPreference = 'Stop'
    Write-Host '=== BatteryStaticData ==='
    try {
        Get-CimInstance -Namespace root\wmi -ClassName BatteryStaticData |
            Where-Object Active | Select-Object ManufactureName, ManufactureDate |
            Format-List
    } catch { Write-Warning $_.Exception.Message }
    Write-Host '=== Acer BatteryControl / SBS date candidate ==='
    $w = @(Get-CimInstance -Namespace root\wmi -ClassName BatteryControl |
        Where-Object { $_.Active -and $_.InstanceName -eq 'ACPI\PNP0C14\APGe_0' })
    if ($w.Count -ne 1) { throw 'BatteryControl instance not unique.' }
    foreach ($index in @(0x08, 0x1B)) {
        try {
            $r = Invoke-CimMethod -InputObject $w[0] -MethodName GetBattInfoInterface `
                -Arguments @{ uBatteryNo = [uint32]1; uBatteryInfoIndex = [uint32]$index }
            $raw = [uint64]$r.uReturn
            Write-Host ('Index 0x{0:X2}: raw=0x{1:X8} ({1}); ReturnValue={2}' -f $index,$raw,$r.ReturnValue)
            if ($index -eq 0x1B -and $raw -le 65535 -and $raw -ne 0 -and $raw -ne 65535 -and $r.ReturnValue -ne $false) {
                $y=1980+($raw -shr 9); $m=($raw -shr 5) -band 15; $d=$raw -band 31
                try { $date=[datetime]::new([int]$y,[int]$m,[int]$d); Write-Host ('Candidate SBS date: '+$date.ToString('yyyy-MM-dd')) }
                catch { Write-Host 'Invalid SBS date.' }
            }
        } catch { Write-Warning $_.Exception.Message }
    }
}
