# Windows PowerShell 5.1 x64. Temporary, bounded D3D11 diagnostic.
$ErrorActionPreference = 'Stop'
if (-not [Environment]::Is64BitProcess -or $PSVersionTable.PSEdition -ne 'Desktop') { throw 'Use Windows PowerShell 5.1 x64.' }
if ((Get-CimInstance Win32_ComputerSystem).Model -notmatch 'PHN16-73') { throw 'Modelo no validado.' }
Add-Type -AssemblyName System.Windows.Forms
$p=[System.Windows.Forms.SystemInformation]::PowerStatus
if ($p.PowerLineStatus -ne 'Online' -or $p.BatteryLifePercent -lt 0.5 -or $p.BatteryLifePercent -gt 1) { throw 'Requiere CA original y bateria >=50%.' }
if (-not ('NvidiaProbeD3D11' -as [type])) {
Add-Type -TypeDefinition @'
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading;
public static class NvidiaProbeD3D11 {
 [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)]
 struct Desc1 {
  [MarshalAs(UnmanagedType.ByValTStr, SizeConst=128)] public string Description;
  public uint VendorId, DeviceId, SubSysId, Revision;
  public UIntPtr DedicatedVideoMemory, DedicatedSystemMemory, SharedSystemMemory;
  public uint LuidLow; public int LuidHigh; public uint Flags;
 }
 [StructLayout(LayoutKind.Sequential)] struct Tex {
  public uint Width, Height, MipLevels, ArraySize, Format, SampleCount, SampleQuality, Usage, BindFlags, CPUAccessFlags, MiscFlags;
 }
 [StructLayout(LayoutKind.Sequential)] struct Mapped { public IntPtr Data; public uint RowPitch, DepthPitch; }
 [DllImport("dxgi.dll", ExactSpelling=true)] static extern int CreateDXGIFactory1(ref Guid iid,out IntPtr factory);
 [DllImport("d3d11.dll", ExactSpelling=true)] static extern int D3D11CreateDevice(IntPtr adapter,uint driverType,IntPtr software,uint flags,IntPtr levels,uint count,uint sdk,out IntPtr device,out uint level,out IntPtr context);
 [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate int EnumAdapters1(IntPtr self,uint index,out IntPtr adapter);
 [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate int GetDesc1(IntPtr self,out Desc1 desc);
 [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate int CreateTexture2D(IntPtr self,ref Tex desc,IntPtr initial,out IntPtr texture);
 [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate int CreateRTV(IntPtr self,IntPtr resource,IntPtr desc,out IntPtr view);
 [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate void ClearRTV(IntPtr self,IntPtr view,[In,MarshalAs(UnmanagedType.LPArray,SizeConst=4)] float[] color);
 [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate void CopyResource(IntPtr self,IntPtr dest,IntPtr source);
 [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate int Map(IntPtr self,IntPtr resource,uint subresource,uint mapType,uint flags,out Mapped data);
 [UnmanagedFunctionPointer(CallingConvention.StdCall)] delegate void Unmap(IntPtr self,IntPtr resource,uint subresource);
 static T Method<T>(IntPtr obj,int slot) where T:class { return Marshal.GetDelegateForFunctionPointer(Marshal.ReadIntPtr(Marshal.ReadIntPtr(obj),slot*IntPtr.Size),typeof(T)) as T; }
 static void Check(int hr,string label) { if(hr<0) throw new COMException(label+": 0x"+unchecked((uint)hr).ToString("X8"),hr); }
 static void Release(ref IntPtr p) { if(p!=IntPtr.Zero) { Marshal.Release(p); p=IntPtr.Zero; } }
 public static void Run() {
  if(IntPtr.Size!=8 || Marshal.SizeOf(typeof(Desc1))!=312 || Marshal.SizeOf(typeof(Tex))!=44 || Marshal.SizeOf(typeof(Mapped))!=16) throw new InvalidOperationException("ABI inesperada");
  IntPtr factory=IntPtr.Zero, adapter=IntPtr.Zero, device=IntPtr.Zero, ctx=IntPtr.Zero, source=IntPtr.Zero, staging=IntPtr.Zero, view=IntPtr.Zero;
  try {
   Guid iid=new Guid("770aae78-f26f-4dba-a829-253c83d1b387"); Check(CreateDXGIFactory1(ref iid,out factory),"CreateDXGIFactory1");
   var enumerate=Method<EnumAdapters1>(factory,12);
   for(uint i=0;i<64;i++) {
    IntPtr candidate; int hr=enumerate(factory,i,out candidate);
    if(hr==unchecked((int)0x887A0002)) break;
    Check(hr,"EnumAdapters1");
    try {
     Desc1 d; Check(Method<GetDesc1>(candidate,10)(candidate,out d),"GetDesc1");
     if(d.VendorId==0x10DE && d.DeviceId==0x2F58 && (d.Flags&2)==0) {
      Console.WriteLine("NVIDIA seleccionada: {0} | LUID {1:x8}:{2:x8}",d.Description,unchecked((uint)d.LuidHigh),d.LuidLow);
      adapter=candidate; candidate=IntPtr.Zero; break;
     }
    } finally { Release(ref candidate); }
   }
   if(adapter==IntPtr.Zero) throw new InvalidOperationException("No se encontro la RTX 5070 Ti validada. Sin fallback a Intel o WARP.");
   uint level; Check(D3D11CreateDevice(adapter,0,IntPtr.Zero,0,IntPtr.Zero,0,7,out device,out level,out ctx),"D3D11CreateDevice");
   Console.WriteLine("D3D11 creado en NVIDIA. Feature level 0x{0:X}; PID {1}",level,Process.GetCurrentProcess().Id);
   var create=Method<CreateTexture2D>(device,5);
   Tex desc=new Tex {Width=1024,Height=1024,MipLevels=1,ArraySize=1,Format=28,SampleCount=1,Usage=0,BindFlags=0x20};
   Check(create(device,ref desc,IntPtr.Zero,out source),"CreateTexture2D default");
   desc.Usage=3; desc.BindFlags=0; desc.CPUAccessFlags=0x20000;
   Check(create(device,ref desc,IntPtr.Zero,out staging),"CreateTexture2D staging");
   Check(Method<CreateRTV>(device,9)(device,source,IntPtr.Zero,out view),"CreateRenderTargetView");
   var clear=Method<ClearRTV>(ctx,50); var copy=Method<CopyResource>(ctx,47); var map=Method<Map>(ctx,14); var unmap=Method<Unmap>(ctx,15);
   Console.WriteLine("ACTIVA: carga limitada a 10 iteraciones/s durante un maximo de 120 s. Abra V2.1 en otra consola.");
   Stopwatch sw=Stopwatch.StartNew(); int frames=0; long next=0;
   float[] color=new float[]{0,0.25f,0.5f,1};
   while(sw.ElapsedMilliseconds<120000) {
    color[0]=(frames%256)/255f;
    clear(ctx,view,color); copy(ctx,staging,source);
    Mapped m; Check(map(ctx,staging,0,1,0,out m),"Map readback");
    try { if(m.Data==IntPtr.Zero || m.RowPitch<4096) throw new InvalidOperationException("Readback inesperado"); if((frames%50)==0) Console.WriteLine("{0:F1}s | iteraciones {1} | pixel 0x{2:X8}",sw.Elapsed.TotalSeconds,frames,unchecked((uint)Marshal.ReadInt32(m.Data))); }
    finally { unmap(ctx,staging,0); }
    frames++; next+=100; long wait=next-sw.ElapsedMilliseconds;
    if(wait>0) Thread.Sleep((int)wait); else next=sw.ElapsedMilliseconds;
   }
   Console.WriteLine("FIN D3D11 | iteraciones: {0}",frames);
  } finally { Release(ref view); Release(ref staging); Release(ref source); Release(ref ctx); Release(ref device); Release(ref adapter); Release(ref factory); }
 }
}
'@
}
Write-Host 'Prueba temporal. No altera perfiles, servicios ni ventiladores. Cierre otras cargas graficas.'
Write-Host 'Mantenga CA original, Equilibrado y AUTO. Ctrl+C o cierre esta consola para finalizar.'
if ((Read-Host 'Escriba PROBAR para activar temporalmente NVIDIA') -ne 'PROBAR') { return }
[NvidiaProbeD3D11]::Run()
