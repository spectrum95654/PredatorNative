# Windows PowerShell 5.1 x64; PHN16-73. Read-only monitoring.
$ErrorActionPreference = 'Stop'
if (-not [Environment]::Is64BitProcess -or $PSVersionTable.PSEdition -ne 'Desktop') { throw 'Use Windows PowerShell 5.1 x64.' }
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Ejecute como administrador.' }
if ((Get-CimInstance Win32_ComputerSystem).Model -notmatch 'PHN16-73') { throw 'Modelo no validado.' }
Add-Type -AssemblyName System.Windows.Forms
function Assert-Power {
    $s=[System.Windows.Forms.SystemInformation]::PowerStatus
    if ($s.PowerLineStatus -ne 'Online' -or $s.BatteryLifePercent -lt 0.5 -or $s.BatteryLifePercent -gt 1) { throw 'Requiere CA original y bateria >=50%.' }
}
function Get-Device([string]$class) {
    $d=@(Get-WmiObject -Namespace root\wmi -Class $class | Where-Object {$_.Active -eq $true -and $_.InstanceName -eq 'ACPI\PNP0C14\APGe_0'})
    if ($d.Count -ne 1) { throw "Instancia no validada: $class" }
    return $d[0].psbase
}
function Get-Raw([string]$class,[string]$method,[uint32]$selector,[string]$output) {
    $d=Get-Device $class
    $i=$d.GetMethodParameters($method)
    $props=@($i.Properties)
    if ($props.Count -ne 1 -or $props[0].Type -ne [System.Management.CimType]::UInt32) { throw "Firma no validada: $method" }
    $i[$props[0].Name]=$selector
    $r=$d.InvokeMethod($method,$i,$null)
    if ($null -eq $r -or $null -eq $r[$output]) { throw "Sin respuesta: $method" }
    $raw=[uint64]$r[$output]
    if (($raw -band 255) -ne 0) { throw ('{0}: error 0x{1:X16}' -f $method,$raw) }
    return $raw
}
$names = @('AASSvc','AcerCCAgentSvis','AcerDIAgentSvis','AcerLightingService','AcerQAAgentSvis','AcerServiceSvc','ASMSvc')
$processes = @('AcerCentralService','AcerAgentService','AcerHardwareService','AcerCCAgent','AcerDIAgent','AcerLightingService','AcerQAAgent','AcerServiceWrapper','AcerService','AcerSystemCentralService','AcerSysMonitorService','AcerSysHardwareService','PredatorSense','PredatorSenseLauncher','AQAUserPS','ACCUserPS','SenseOverlay','OpenRGB')
function Show-Context {
    Get-Service -Name $names | Select-Object Name,Status,StartType | Format-Table -AutoSize | Out-Host
    Get-Process -Name $processes -ErrorAction SilentlyContinue | Select-Object ProcessName,Id,SessionId | Format-Table -AutoSize | Out-Host

}

function Assert-Isolated {
    foreach ($name in $names) { if ((Get-Service -Name $name).Status -ne 'Stopped') { throw "Servicio reaparecio: $name" } }
    $left=@(Get-Process -Name $processes -ErrorAction SilentlyContinue)
    if ($left.Count -gt 0) { $left | Select-Object ProcessName,Id,SessionId,Path | Format-List | Out-Host; throw 'Quedan procesos Acer/OpenRGB activos despues del aislamiento; no se forzara su cierre.' }
}
function Read-Isolated([scriptblock]$action) {
    Assert-Power
    $ui=@(Get-Process -Name PredatorSense -ErrorAction SilentlyContinue)
    if ($ui.Count -gt 0) {
        $ui | Select-Object ProcessName,Id,SessionId,Path | Format-List | Out-Host
        throw 'Cierre la interfaz PredatorSense, incluida su bandeja si sigue activa. No se detuvieron servicios.'
    }
    $helpers=@(Get-Process -Name PredatorSenseLauncher,OpenRGB -ErrorAction SilentlyContinue)
    if ($helpers.Count -gt 0) {
        Write-Host 'Procesos auxiliares antes de detener servicios (se comprobara su cierre natural):'
        $helpers | Select-Object ProcessName,Id,SessionId,Path | Format-List | Out-Host
    }
    $services=@(Get-Service -Name $names)
    if ($services.Count -ne $names.Count -or @($services | Where-Object {$_.Status -notin @('Running','Stopped')}).Count -gt 0) { throw 'Estado de servicios inesperado.' }
    $running=@($services | Where-Object {$_.Status -eq 'Running'} | ForEach-Object {$_.Name})
    $stopped=New-Object 'System.Collections.Generic.List[string]'
    $restoreOK=$true
    try {
        Write-Host "`n=== AISLAMIENTO TEMPORAL ==="
        $pending=@($running)
        while ($pending.Count -gt 0) {
            $progress=$false
            foreach ($name in @($pending)) {
                $svc=Get-Service -Name $name
                if (@($svc.DependentServices | Where-Object {$_.Status -ne 'Stopped'}).Count -gt 0) { continue }
                $stopped.Add($name)
                if ($svc.Status -ne 'Stopped') { Stop-Service -Name $name; (Get-Service -Name $name).WaitForStatus('Stopped',[TimeSpan]::FromSeconds(15)) }
                Write-Host "Detenido: $name"
                $pending=@($pending | Where-Object {$_ -ne $name}); $progress=$true
            }
            if (-not $progress) { throw 'No se puede aislar sin detener dependencias adicionales.' }
        }
        $deadline=[DateTime]::UtcNow.AddSeconds(15)
        while (@(Get-Process -Name $processes -ErrorAction SilentlyContinue).Count -gt 0 -and [DateTime]::UtcNow -lt $deadline) { Start-Sleep -Milliseconds 500 }
        Assert-Isolated
        Show-Context
        $result=& $action
        Assert-Isolated
        Write-Host 'Aislamiento confirmado al inicio y al final de la captura.'
    } finally {
        Write-Host "`n=== RESTAURACION ==="
        $order=$stopped.ToArray(); [array]::Reverse($order)
        foreach ($name in (@($order)+@($running | Where-Object {$_ -notin $order}))) {
            try { if ((Get-Service -Name $name).Status -ne 'Running') { Start-Service -Name $name; (Get-Service -Name $name).WaitForStatus('Running',[TimeSpan]::FromSeconds(15)) }; Write-Host "Restaurado: $name" }
            catch { $restoreOK=$false; Write-Warning "No se restauro ${name}: $_" }
        }
        foreach ($name in $names) {
            try { $expected=if ($name -in $running) {'Running'} else {'Stopped'}; if ((Get-Service -Name $name).Status -ne $expected) { $restoreOK=$false; Write-Warning "Estado original no recuperado: $name" } }
            catch { $restoreOK=$false; Write-Warning "No se pudo comprobar ${name}: $_" }
        }
        Show-Context
        if (-not $restoreOK) { throw 'Restauracion incompleta. No reinicie ni apague hasta revisar los servicios.' }
    }
    return $result
}

if (-not ('AcerNativeCountersV1' -as [type])) {
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading;
public static class AcerNativeCountersV1 {
 [StructLayout(LayoutKind.Explicit,Size=16)] struct Value {
  [FieldOffset(0)] public uint Status;
  [FieldOffset(8)] public double Number;
 }
 [DllImport("pdh.dll",CharSet=CharSet.Unicode,ExactSpelling=true)] static extern uint PdhOpenQueryW(string source, UIntPtr user, out IntPtr query);
 [DllImport("pdh.dll",CharSet=CharSet.Unicode,ExactSpelling=true)] static extern uint PdhAddEnglishCounterW(IntPtr query,string path,UIntPtr user,out IntPtr counter);
 [DllImport("pdh.dll")] static extern uint PdhCollectQueryData(IntPtr query);
 [DllImport("pdh.dll")] static extern uint PdhGetFormattedCounterValue(IntPtr counter,uint format,IntPtr type,out Value value);
 [DllImport("pdh.dll")] static extern uint PdhCloseQuery(IntPtr query);
 static string Hex(uint value) { return "0x"+value.ToString("X8"); }
 public static void Sample() {
  string[] paths = { @"\Processor(_Total)\% Processor Time", @"\Processor Information(_Total)\% Processor Performance", @"\Processor Information(_Total)\Processor Frequency", @"\Processor Information(_Total)\% Processor Utility", @"\Memory\Available MBytes" };
  IntPtr query; uint rc=PdhOpenQueryW(null,UIntPtr.Zero,out query);
  if(rc!=0) throw new InvalidOperationException("PdhOpenQuery: "+Hex(rc));
  try {
   var counters=new Dictionary<string,IntPtr>();
   foreach(string path in paths) {
    IntPtr counter; rc=PdhAddEnglishCounterW(query,path,UIntPtr.Zero,out counter);
    Console.WriteLine("PDH ADD {0}: {1}",path,Hex(rc));
    if(rc==0) counters.Add(path,counter);
   }
   if(counters.Count==0) return;
   rc=PdhCollectQueryData(query); if(rc!=0) throw new InvalidOperationException("PDH baseline: "+Hex(rc));
   for(int i=0;i<5;i++) {
    Thread.Sleep(1000); rc=PdhCollectQueryData(query);
    Console.WriteLine("{0:HH:mm:ss.fff} | PDH sample {1} | status={2}",DateTime.Now,i+1,Hex(rc));
    if(rc!=0) continue;
    foreach(var item in counters) {
     Value v; uint status=PdhGetFormattedCounterValue(item.Value,0x8200,IntPtr.Zero,out v);
     if(status==0 && (v.Status==0 || v.Status==1)) Console.WriteLine("  {0} = {1:F2}",item.Key,v.Number);
     else Console.WriteLine("  {0} = N/D (api={1},data={2})",item.Key,Hex(status),Hex(v.Status));
    }
   }
  } finally { PdhCloseQuery(query); }
 }
}
'@
}
function Sample-GpuCounters {
    Write-Host '=== GPU: contadores WDDM de Windows (no NVAPI/NVML) ==='
    foreach ($class in @('Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine','Win32_PerfFormattedData_GPUPerformanceCounters_GPUAdapterMemory')) {
        try {
            $rows=@(Get-CimInstance -Namespace root/cimv2 -ClassName $class)
            Write-Host "$class : $($rows.Count) instancias"
            if ($class -like '*GPUEngine') {
                $active=@($rows | Where-Object {$_.UtilizationPercentage -gt 0} | Sort-Object UtilizationPercentage -Descending)
                Write-Host "Motores con actividad: $($active.Count) (no sumar porcentajes entre motores)"
                $active | Select-Object -First 25 Name,UtilizationPercentage | Format-Table -AutoSize | Out-Host
            } else {
                $rows | Select-Object Name,DedicatedUsage,SharedUsage,TotalCommitted | Format-List | Out-Host
            }
        } catch { Write-Warning "Contador no disponible ${class}: $_" }
    }
}
function Sample-AcerSensors([bool]$gpu) {
    Write-Host '=== Sensores WMI previamente validados ==='
    $items=[ordered]@{CPU_TEMP_C=0x0101; CPU_FAN_RPM=0x0201; GPU_FAN_RPM=0x0601}
    if ($gpu) { $items.Add('GPU_TEMP_C',0x0A01) }
    foreach ($key in $items.Keys) {
        try {
            $v=Get-Raw 'AcerGamingFunction' 'GetGamingSysInfo' ([uint32]$items[$key]) 'gmOutput'
            $n=($v -shr 8) -band 65535
            if ($key -like '*TEMP*' -and $n -eq 0) { Write-Host ("$key = N/D (raw=0x{0:X16})" -f $v) }
            else { Write-Host ("$key = $n (raw=0x{0:X16})" -f $v) }
        } catch { Write-Warning "Sensor ${key}: $_" }
    }
}
Write-Host '=== MONITORIZACION V1 - PDH / WDDM / WMI, SOLO LECTURA ==='
Write-Host 'CA original, bateria >=50%, Equilibrado y ventiladores AUTO. Cierre PredatorSense, HWiNFO, juegos y otras herramientas de sensores.'
Write-Host 'No modifica hardware, drivers, inicio de servicios ni ajustes de energia. No usa NVAPI, NVML ni nvidia-smi.'
Write-Host 'La consulta GPU es opcional y NO demuestra que la dGPU permanezca suspendida.'
Write-Host 'No cierre PowerShell durante el aislamiento. Se restauran los servicios originalmente activos.'
Assert-Power
Show-Context
if ((Read-Host 'Escriba PROBAR para iniciar') -ne 'PROBAR') { return }
$gpu = (Read-Host 'Escriba GPU para incluir contadores WDDM y temperatura GPU; ENTER para omitirlos') -eq 'GPU'
try {
    Read-Isolated {
        Write-Host '=== CPU / RAM: contadores nativos PDH ==='
        $os=Get-CimInstance Win32_OperatingSystem
        Write-Host ('RAM visible MiB: {0:F1}' -f ($os.TotalVisibleMemorySize/1024.0))
        [AcerNativeCountersV1]::Sample()
        if ($gpu) { Sample-GpuCounters }
        Sample-AcerSensors $gpu
    }
} catch { Write-Warning "Prueba incompleta: $_" }
Write-Host '=== FIN. Comparta el registro completo ==='
