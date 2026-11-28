# Convierte los .tflite extraidos a .ms con converter_lite de MindSpore Lite.
#
# Uso:  powershell -ExecutionPolicy Bypass -File tools\model_conversion\convert_models.ps1 [-ConverterVersion 2.7.1]
#
# Salida: tools\model_conversion\work\ms\<version>\*.ms  (NO se copian a rawfile hasta validarlos)

param(
    [ValidateSet("2.7.1", "2.11.0")]
    [string]$ConverterVersion = "2.7.1"
)

$ErrorActionPreference = "Stop"
$work = Join-Path $PSScriptRoot "work"
$tflite = Join-Path $work "tflite"
$out = Join-Path $work "ms\$ConverterVersion"
New-Item -ItemType Directory -Force -Path $out | Out-Null

$root = Get-ChildItem (Join-Path $work "converter-$ConverterVersion") -Directory | Select-Object -First 1
$conv = Get-ChildItem $root.FullName -Recurse -Filter converter_lite.exe | Select-Object -First 1
if (-not $conv) { throw "No encuentro converter_lite.exe dentro de $($root.FullName)" }

# La doc indica anadir las DLL del convertidor (carpeta lib) al PATH
$libs = Get-ChildItem $conv.Directory.Parent.FullName -Recurse -Directory -Filter lib | Select-Object -ExpandProperty FullName
$env:PATH = (($libs + $conv.DirectoryName) -join ";") + ";" + $env:PATH
Write-Host "Convertidor: $($conv.FullName)"

function Convert-One($name, $inputShape) {
    $src = Join-Path $tflite "$name.tflite"
    if (-not (Test-Path $src)) { throw "Falta $src (ejecuta extract_task.py)" }
    $dst = Join-Path $out $name
    $args = @("--fmk=TFLITE", "--modelFile=$src", "--outputFile=$dst")
    if ($inputShape) { $args += "--inputShape=$inputShape" }
    Write-Host ">> converter_lite $($args -join ' ')"
    & $conv.FullName @args
    if ($LASTEXITCODE -ne 0) { throw "Fallo la conversion de $name (codigo $LASTEXITCODE)" }
}

# Detector: entrada fija [1,128,128,3]
Convert-One "face_detector" $null
# Landmarks: el .tflite tiene batch dinamico (-1); se fija a 1.
# El nombre de entrada "input_12" viene de la ficha del modelo; confirmar con el log del convertidor.
Convert-One "face_landmarks_detector" "input_12:1,256,256,3"

Get-ChildItem $out -Filter *.ms | ForEach-Object { Write-Host "$($_.Name)  $($_.Length) B" }
