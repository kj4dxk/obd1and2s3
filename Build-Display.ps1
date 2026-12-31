param(
  [ValidateSet('Touch7','LCD7B','Both')][string]$Variant='Both',
  [string]$Cli='arduino-cli'
)
$ErrorActionPreference='Stop'
$fqbn='esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default,FlashSize=16M,PSRAM=opi'
$targets=if($Variant -eq 'Both'){'Touch7','LCD7B'}else{$Variant}
foreach($target in $targets){
  $wide=[int]($target -eq 'LCD7B')
  $out=Join-Path $PSScriptRoot "build\$target"
  & $Cli compile -b $fqbn --build-property "compiler.cpp.extra_flags=-DOBD_LCD7B=$wide" --output-dir $out (Join-Path $PSScriptRoot 'Focused')
  if($LASTEXITCODE){throw "$target compile failed"}
  Write-Host "Built $target in $out"
}
