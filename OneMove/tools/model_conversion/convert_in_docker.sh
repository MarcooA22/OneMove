#!/bin/bash
# Se ejecuta DENTRO del contenedor Ubuntu 22.04 (ver convert_models_docker.ps1).
# /work = tools/model_conversion/work del anfitrion.
set -u
VER="${1:-2.7.1}"
R="/work/converter-linux-$VER/mindspore-lite-$VER-linux-x64/tools/converter"
export LD_LIBRARY_PATH="$R/lib:${LD_LIBRARY_PATH:-}"
OUT="/work/ms/$VER"
mkdir -p "$OUT"

run() {
  echo ">> converter_lite $*"
  "$R/converter/converter_lite" "$@"
  echo "exit=$?"
}

echo "== DETECTOR"
run --fmk=TFLITE --modelFile=/work/tflite/face_detector.tflite --outputFile="$OUT/face_detector"
echo "== LANDMARKS"
# El .tflite tiene batch dinamico (-1); se fija a 1. Nombre de entrada segun la ficha del modelo.
run --fmk=TFLITE --modelFile=/work/tflite/face_landmarks_detector.tflite --outputFile="$OUT/face_landmarks_detector" --inputShape="input_12:1,256,256,3"
echo "== RESULTADO"
ls -l "$OUT"
