# Convierte los .tflite a .ms usando el convertidor de Linux dentro de Docker (Ubuntu 22.04) y
# comprueba que los .ms cargan y ejecutan en el runtime x86_64 de la misma version.
#
# Requisitos: Docker Desktop en marcha; haber ejecutado fetch_models.ps1 y extract_task.py.
# Uso: powershell -ExecutionPolicy Bypass -File tools\model_conversion\convert_models_docker.ps1 [-ConverterVersion 2.7.1]

param(
    [ValidateSet("2.7.1", "2.11.0")]
    [string]$ConverterVersion = "2.7.1"
)

$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$work = Join-Path $here "work"
$tar = "mindspore-lite-$ConverterVersion-linux-x64.tar.gz"
if (-not (Test-Path (Join-Path $work $tar))) { throw "Falta work\$tar (ejecuta fetch_models.ps1)" }

docker info --format '{{.ServerVersion}}' | Out-Null
if ($LASTEXITCODE -ne 0) { throw "Docker no responde: arranca Docker Desktop" }

# Descomprime el convertidor dentro del contenedor (sobre work\converter-linux-<version>)
docker run --rm -v "${work}:/work" ubuntu:22.04 bash -c "mkdir -p /work/converter-linux-$ConverterVersion && tar -xzf /work/$tar -C /work/converter-linux-$ConverterVersion"
if ($LASTEXITCODE -ne 0) { throw "Fallo al descomprimir el convertidor" }

docker run --rm -v "${work}:/work" -v "${here}\convert_in_docker.sh:/convert.sh:ro" ubuntu:22.04 bash /convert.sh $ConverterVersion
if ($LASTEXITCODE -ne 0) { throw "Fallo la conversion" }

docker run --rm -v "${work}:/work" -v "${here}\check_ms_in_docker.sh:/check.sh:ro" ubuntu:22.04 bash /check.sh $ConverterVersion
if ($LASTEXITCODE -ne 0) { throw "Fallo la comprobacion de los .ms" }

Get-ChildItem (Join-Path $work "ms\$ConverterVersion") -Filter *.ms | ForEach-Object {
    "{0}  {1} B  sha256={2}" -f $_.Name, $_.Length, (Get-FileHash -Algorithm SHA256 $_.FullName).Hash.ToLower()
}
