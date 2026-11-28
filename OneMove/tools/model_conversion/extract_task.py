"""Extrae los modelos de work/face_landmarker.task (un ZIP) a work/tflite/.

Uso: python -I tools/model_conversion/extract_task.py
Solo extrae nombres esperados, sin rutas, para evitar escrituras fuera de la carpeta.
"""
import hashlib
import sys
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TASK = HERE / "work" / "face_landmarker.task"
OUT = HERE / "work" / "tflite"

# Segun la ficha de Hugging Face del bundle; si faltan, se avisa
EXPECTED = [
    "face_detector.tflite",
    "face_landmarks_detector.tflite",
    "face_blendshapes.tflite",
    "geometry_pipeline_metadata_landmarks.binarypb",
]


def main() -> int:
    if not TASK.is_file():
        print(f"Falta {TASK}. Ejecuta antes fetch_models.ps1", file=sys.stderr)
        return 1
    if not zipfile.is_zipfile(TASK):
        print("El .task no es un ZIP valido", file=sys.stderr)
        return 1
    OUT.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(TASK) as z:
        names = z.namelist()
        print("Contenido del .task:")
        for info in z.infolist():
            print(f"  {info.filename}  {info.file_size} B")
        for name in EXPECTED:
            if name not in names:
                print(f"AVISO: no esta {name}", file=sys.stderr)
                continue
            data = z.read(name)
            (OUT / name).write_bytes(data)
            print(f"OK {name}  sha256={hashlib.sha256(data).hexdigest()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
