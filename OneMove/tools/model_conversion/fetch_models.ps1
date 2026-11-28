# Descarga los modelos de MediaPipe y el convertidor de MindSpore Lite.
# Se ejecuta a mano en el PC de desarrollo. No forma parte de la app ni de la ejecucion final.
#
# Uso:  powershell -ExecutionPolicy Bypass -File tools\model_conversion\fetch_models.ps1 [-ConverterVersion 2.7.1]
#
# Todo se guarda en tools\model_conversion\work\ (ignorado por git).

param(
    [ValidateSet("2.7.1", "2.11.0")]
    [string]$ConverterVersion = "2.7.1"
)

$ErrorActionPreference = "Stop"
$work = Join-Path $PSScriptRoot "work"
New-Item -ItemType Directory -Force -Path $work | Out-Null

# SHA-256 publicados en la pagina oficial de descargas de MindSpore Lite
$converters = @{
    "2.7.1"  = @{
        Url    = "https://ms-release.obs.cn-north-4.myhuaweicloud.com/2.7.1/MindSporeLite/lite/release/windows/mindspore-lite-2.7.1-win-x64.zip"
        Sha256 = "4f611e4695c2a435b63c369c93f60a0aba53773bd46c752fc1b9fbf48947da1a"
    }
    "2.11.0" = @{
        Url    = "https://ms-release.obs.cn-north-4.myhuaweicloud.com/2.11.0/MindSporeLite/lite/release/windows/mindspore-lite-2.11.0-win-x64.zip"
        Sha256 = "d2897f764cc41c929f08c0f6687e6ca5b92e875ea3cbb98fc3d74dc3c830f3a6"
    }
}

function Get-Verified($url, $dest, $expectedSha) {
    if (-not (Test-Path $dest)) {
        Write-Host "Descargando $url"
        Invoke-WebRequest -Uri $url -OutFile $dest -UseBasicParsing
    }
    $hash = (Get-FileHash -Algorithm SHA256 $dest).Hash.ToLower()
    Write-Host "SHA-256 $(Split-Path $dest -Leaf): $hash"
    if ($expectedSha -and $hash -ne $expectedSha) {
        Remove-Item $dest -Force
        throw "SHA-256 distinto del publicado. Fichero borrado: $dest"
    }
}

# 1) Modelos (Apache-2.0 segun las fichas de Hugging Face litert-community)
Get-Verified "https://huggingface.co/litert-community/MediaPipe-FaceLandmarker/resolve/main/face_landmarker.task" `
    (Join-Path $work "face_landmarker.task") $null
Write-Host "NOTA: el hash del .task no esta publicado; anotadlo en docs/vision-engine.md."

# 2a) Convertidor para Linux x64 (el que se usa: ver convert_models_docker.ps1)
$linux = @{
    "2.7.1"  = @{
        Url    = "https://ms-release.obs.cn-north-4.myhuaweicloud.com/2.7.1/MindSporeLite/lite/release/linux/x86_64/mindspore-lite-2.7.1-linux-x64.tar.gz"
        Sha256 = "78d288af3355094e190aca0308fa1bafaec99826c0627c1f1f8896737ad5456f"
    }
    "2.11.0" = @{
        Url    = "https://ms-release.obs.cn-north-4.myhuaweicloud.com/2.11.0/MindSporeLite/lite/release/linux/x86_64/mindspore-lite-2.11.0-linux-x64.tar.gz"
        Sha256 = "f8374e70e05c30e967ad36a2ad9a5d6c68c0963513693d65773df17972235e6a"
    }
}
$l = $linux[$ConverterVersion]
Get-Verified $l.Url (Join-Path $work "mindspore-lite-$ConverterVersion-linux-x64.tar.gz") $l.Sha256

# 2b) Convertidor para Windows x64. NO funciona en este PC: falta libssp-0.dll (mingw). Se conserva por si otro equipo la tiene.
$c = $converters[$ConverterVersion]
$zip = Join-Path $work "mindspore-lite-$ConverterVersion-win-x64.zip"
Get-Verified $c.Url $zip $c.Sha256
$dst = Join-Path $work "converter-$ConverterVersion"
if (-not (Test-Path $dst)) { Expand-Archive -Path $zip -DestinationPath $dst }

Write-Host "Listo. Siguiente: python -I tools\model_conversion\extract_task.py"
