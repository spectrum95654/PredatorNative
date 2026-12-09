# Windows PowerShell 5.1 x64; PHN16-73. Monitorizacion V2.1.
# Lecturas DXGI/PDH/WDDM/WMI; aislamiento temporal heredado de V1.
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

if (-not ('AcerNativeCountersV2' -as [type])) {
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Threading;
public static class AcerNativeCountersV2 {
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
  string[] paths = { @"\Processor(_Total)\% Processor Time", @"\Processor Information(_Total)\% Processor Performance", @"\Processor Information(_Total)\Processor Frequency", @"\Processor Information(_Total)\% Processor Utility" };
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
if (-not ('AcerDxgiV2' -as [type])) {
Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
public static class AcerDxgiV2 {
 [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)]
 struct Desc1 {
  [MarshalAs(UnmanagedType.ByValTStr, SizeConst=128)] public string Description;
  public uint VendorId, DeviceId, SubSysId, Revision;
  public UIntPtr DedicatedVideoMemory, DedicatedSystemMemory, SharedSystemMemory;
  public uint LuidLow;
  public int LuidHigh;
  public uint Flags;
 }
 public sealed class Adapter {
  public string Luid { get; set; }
  public string Name { get; set; }
  public string Vendor { get; set; }
  public string Device { get; set; }
  public ulong DedicatedBytes { get; set; }
  public ulong SharedLimitBytes { get; set; }
  public uint Flags { get; set; }
 }
 [DllImport("dxgi.dll", ExactSpelling=true)]
 static extern int CreateDXGIFactory1(ref Guid iid, out IntPtr factory);
 [UnmanagedFunctionPointer(CallingConvention.StdCall)]
 delegate int EnumAdapters1(IntPtr self, uint index, out IntPtr adapter);
 [UnmanagedFunctionPointer(CallingConvention.StdCall)]
 delegate int GetDesc1(IntPtr self, out Desc1 desc);
 static IntPtr Slot(IntPtr obj, int slot) {
  return Marshal.ReadIntPtr(Marshal.ReadIntPtr(obj), slot*IntPtr.Size);
 }
 static void Check(int hr) { if(hr<0) Marshal.ThrowExceptionForHR(hr); }
 public static Adapter[] Enumerate() {
  if(IntPtr.Size!=8 || Marshal.SizeOf(typeof(Desc1))!=312) throw new InvalidOperationException("ABI DXGI x64 inesperada");
  var list=new List<Adapter>();
  Guid iid=new Guid("770aae78-f26f-4dba-a829-253c83d1b387");
  IntPtr factory; Check(CreateDXGIFactory1(ref iid,out factory));
  try {
   var enumerate=(EnumAdapters1)Marshal.GetDelegateForFunctionPointer(Slot(factory,12),typeof(EnumAdapters1));
   for(uint i=0;i<64;i++) {
    IntPtr adapter; int hr=enumerate(factory,i,out adapter);
    if(hr==unchecked((int)0x887A0002)) return list.ToArray();
    Check(hr);
    try {
     var describe=(GetDesc1)Marshal.GetDelegateForFunctionPointer(Slot(adapter,10),typeof(GetDesc1));
     Desc1 d; Check(describe(adapter,out d));
     list.Add(new Adapter { Luid=String.Format("luid_0x{0:x8}_0x{1:x8}",unchecked((uint)d.LuidHigh),d.LuidLow),
      Name=d.Description,Vendor=String.Format("0x{0:X4}",d.VendorId),Device=String.Format("0x{0:X4}",d.DeviceId),
      DedicatedBytes=d.DedicatedVideoMemory.ToUInt64(),SharedLimitBytes=d.SharedSystemMemory.ToUInt64(),Flags=d.Flags });
    } finally { Marshal.Release(adapter); }
   }
   throw new InvalidOperationException("Enumeracion DXGI inesperadamente extensa");
  } finally { Marshal.Release(factory); }
 }
}
'@
}
function Resolve-Adapter([string]$luid,[hashtable]$map) {
    if ($map.ContainsKey($luid)) { return $map[$luid].Name }
    return 'SIN CORRESPONDENCIA DXGI'
}
function Get-Luid([string]$name) {
    $m=[regex]::Match($name,'(?i)luid_0x([0-9a-f]{1,8})_0x([0-9a-f]{1,8})')
    if (-not $m.Success) { return $null }
    return ('luid_0x{0:x8}_0x{1:x8}' -f [Convert]::ToUInt32($m.Groups[1].Value,16),[Convert]::ToUInt32($m.Groups[2].Value,16))
}
function Sample-GpuV2([hashtable]$map) {
    $engines=@(Get-CimInstance -Namespace root/cimv2 -ClassName Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine -OperationTimeoutSec 15)
    Write-Host "Instancias de motor WDDM: $($engines.Count)"
    $parsed=@(foreach ($e in $engines) {
        $luid=Get-Luid $e.Name
        $m=[regex]::Match($e.Name,'(?i)_phys_(\d+)_eng_(\d+)_engtype_(.*)$')
        if (-not $luid -or -not $m.Success -or $null -eq $e.UtilizationPercentage) {
            Write-Warning "Instancia no interpretable: $($e.Name)"; continue
        }
        [pscustomobject]@{Luid=$luid; Phys=[int]$m.Groups[1].Value; Engine=[int]$m.Groups[2].Value; Kind=$(if ($m.Groups[3].Value.Length -eq 0) { 'SinTipo' } else { $m.Groups[3].Value }); Usage=[double]$e.UtilizationPercentage; Name=$e.Name}
    })
    $untyped=@($parsed | Where-Object {$_.Kind -eq 'SinTipo'}).Count
    $rejected=$engines.Count-$parsed.Count
    Write-Host "Motores interpretados: $($parsed.Count)/$($engines.Count) | sin tipo: $untyped | descartados: $rejected"
    if ($rejected -gt 0) { Write-Warning 'Cobertura incompleta: la actividad calculada puede ser inferior a la real.' }
    # Sum only contributions to the same physical engine. Never sum across engines.
    $totals=@(foreach ($g in ($parsed | Group-Object -Property Luid,Phys,Engine)) {
        $a=$g.Group[0]; $sum=($g.Group | Measure-Object -Property Usage -Sum).Sum
        [pscustomobject]@{Luid=$a.Luid; Phys=$a.Phys; Engine=$a.Engine; Kind=(($g.Group.Kind | Sort-Object -Unique) -join ','); Usage=[double]$sum}
    })
    $luids=@(@($map.Keys)+@($parsed | ForEach-Object {$_.Luid}) | Sort-Object -Unique)
    foreach ($luid in $luids) {
        $label=Resolve-Adapter $luid $map
        $own=@($totals | Where-Object {$_.Luid -eq $luid} | Sort-Object Usage -Descending)
        if ($own.Count -eq 0) { Write-Host "$luid | $label | uso N/D (sin motores)"; continue }
        $top=$own[0]
        Write-Host ('{0} | {1} | motor mas ocupado={2:F2}% | phys={3} eng={4} tipo={5}' -f $luid,$label,$top.Usage,$top.Phys,$top.Engine,$top.Kind)
        if ($top.Usage -gt 100) { Write-Warning 'Suma de instancias >100%; revisar muestreo, no se recorta ni se considera validado.' }
    }
    $active=@($parsed | Where-Object {$_.Usage -gt 0} | Sort-Object Usage -Descending | Select-Object -First 12)
    if ($active.Count -gt 0) { $active | Select-Object Name,Usage | Format-Table -AutoSize -Wrap | Out-Host }
    Write-Host '=== Memoria WDDM por adaptador (bytes) ==='
    $mem=@(Get-CimInstance -Namespace root/cimv2 -ClassName Win32_PerfFormattedData_GPUPerformanceCounters_GPUAdapterMemory -OperationTimeoutSec 15)
    foreach ($r in $mem) {
        $luid=Get-Luid $r.Name
        $label=if ($luid) { Resolve-Adapter $luid $map } else { 'N/D' }
        [pscustomobject]@{Name=$r.Name; Adapter=$label; DedicatedBytes=$r.DedicatedUsage; SharedBytes=$r.SharedUsage; CommittedBytes=$r.TotalCommitted} | Format-List | Out-Host
    }
}
function Sample-GpuTemp {
    $v=Get-Raw 'AcerGamingFunction' 'GetGamingSysInfo' 0x0A01 'gmOutput'
    $n=($v -shr 8) -band 65535
    if ($n -eq 0) { Write-Host ('GPU_TEMP_C = N/D (raw=0x{0:X16})' -f $v) }
    else { Write-Host ('GPU_TEMP_C = {0} (raw=0x{1:X16})' -f $n,$v) }
}
Write-Host '=== MONITORIZACION V2.1 - DXGI / PDH / WDDM / WMI ==='
Write-Host 'CA original, bateria >=50%, Equilibrado, ventiladores AUTO. Cierre PredatorSense y herramientas de sensores.'
Write-Host 'No modifica perfiles, ventiladores, firmware, drivers ni inicio de servicios.'
Write-Host 'DXGI/WDDM/WMI pueden afectar el estado energetico; esta prueba no certifica D3cold.'
Write-Host 'REPOSO: cierre cargas graficas. ACTIVA: prepare antes una carga grafica moderada en ventana, ya configurada para NVIDIA; no use stress tests.'
Write-Host 'Si ACTIVA no muestra actividad NVIDIA, no se considera validada la lectura bajo carga.'
Assert-Power
Show-Context
$phase=(Read-Host 'Escriba REPOSO o ACTIVA (ENTER cancela)').Trim().ToUpperInvariant()
if ($phase -notin @('REPOSO','ACTIVA')) { return }
if ((Read-Host 'Escriba PROBAR para aislar temporalmente los servicios') -ne 'PROBAR') { return }
try {
    Read-Isolated {
        Assert-Power
        Write-Host "=== FASE $phase | $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') ==="
        Write-Host '=== Inventario DXGI (sin crear dispositivos Direct3D) ==='
        $adapters=@([AcerDxgiV2]::Enumerate())
        if ($adapters.Count -eq 0) { throw 'DXGI no devolvio adaptadores.' }
        $map=@{}
        foreach ($a in $adapters) {
            $map[$a.Luid]=$a
            $a | Format-List | Out-Host
        }
        Write-Host '=== PDH CPU (cinco muestras; frecuencia reportada, no reloj efectivo) ==='
        [AcerNativeCountersV2]::Sample()
        for ($i=1;$i -le 3;$i++) {
            Assert-Power; Assert-Isolated
            Write-Host "=== WDDM / WMI muestra $i | $(Get-Date -Format 'HH:mm:ss.fff') ==="
            Sample-GpuV2 $map
            Sample-GpuTemp
            if ($i -lt 3) { Start-Sleep -Seconds 2 }
        }
        Assert-Power
        Write-Host 'Captura terminada; interpretar la actividad y temperatura NVIDIA a partir del registro.'
    }
} catch { Write-Warning "Prueba incompleta: $_" }
Write-Host '=== FIN V2.1. Comparta el registro completo ==='
