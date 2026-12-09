# Import local research assets. Do not commit third-party images or redistribute without permission.
param([Parameter(Mandatory=$true)][string]$Archive)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$destination=Join-Path $root 'local_assets'
$tmp=Join-Path ([IO.Path]::GetTempPath()) ('PredatorAssets_'+[guid]::NewGuid().ToString('N'))
try {
 Expand-Archive -LiteralPath $Archive -DestinationPath $tmp
 $source=Join-Path $tmp '01_OSD/OSD_13_principales'
 if (!(Test-Path $source)) { throw 'Expected Predator_PHN16-73_Recursos_Graficos_Completos.zip' }
 $png=@(Get-ChildItem $source -Recurse -File -Filter '*.png')
 if ($png.Count -ne 91) { throw 'Expected 91 classified OSD images' }
 New-Item -ItemType Directory -Force $destination | Out-Null
 Copy-Item (Join-Path $tmp '01_OSD') $destination -Recurse -Force
 Copy-Item (Join-Path $tmp '02_Iconos_Perfiles') $destination -Recurse -Force
 Copy-Item (Join-Path $tmp '03_Logotipos') $destination -Recurse -Force
 Copy-Item (Join-Path $tmp 'INVENTARIO_ORIGEN_SHA256.csv') $destination -Force
 Write-Host "Imported locally: $destination"
} finally { if(Test-Path $tmp){ Remove-Item -LiteralPath $tmp -Recurse -Force } }
