#!/bin/bash
# Comprueba, DENTRO del contenedor, que los .ms cargan y ejecutan en el runtime x86_64 de MindSpore Lite
# (entrada aleatoria; NO valida la calidad numerica, solo carga + inferencia + tamanos de tensores).
set -u
VER="${1:-2.7.1}"
P="/work/converter-linux-$VER/mindspore-lite-$VER-linux-x64"
export LD_LIBRARY_PATH="$P/runtime/lib:$P/runtime/third_party/glog:${LD_LIBRARY_PATH:-}"
B="$P/tools/benchmark/benchmark"
ls -l "$B" || exit 1
for m in face_detector face_landmarks_detector; do
  echo "== $m"
  "$B" --modelFile="/work/ms/$VER/$m.ms" --loopCount=10 --warmUpLoopCount=2 --numThreads=2 2>&1 | tail -15
done
