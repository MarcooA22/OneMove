# vision-engine — registro de decisiones y pruebas

Solo se anota lo que se ha ejecutado. Fecha de la primera entrada: 2026-11-28.

## Conversión de modelos (hito 1, parte 1)

**Fuente:** `face_landmarker.task` de `litert-community/MediaPipe-FaceLandmarker` (Hugging Face), licencia `apache-2.0` según la ficha.

| Fichero | SHA-256 | Tamaño |
|---|---|---|
| `face_landmarker.task` | `64184e229b263107bc2b804c6625db1341ff2bb731874b0bcc2fe6544e0bc9ff` | 3 758 596 B (según la ficha) |
| `face_detector.tflite` | `b4578f35940bf5a1a655214a1cce5cab13eba73c1297cd78e1a04c2380b0152f` | 229 746 B |
| `face_landmarks_detector.tflite` | `c7d54204ce0448474c7f3fa9af494787c0965cbdd6f20fc72867e43046bd43d5` | 2 553 590 B |
| `face_blendshapes.tflite` | `4f36dded049db18d76048567439b2a7f58f1daabc00d78bfe8f3ad396a2d2082` | 955 312 B |

**Convertidor:** MindSpore Lite 2.7.1 para Linux x64 (SHA-256 `78d288af…456f`, coincide con el publicado), ejecutado en Docker con `ubuntu:22.04`.
El convertidor de Windows 2.7.1 no arranca en este PC (falta `libssp-0.dll`, runtime de mingw-w64); descartado.

**Comandos** (ver `tools/model_conversion/convert_in_docker.sh`):
- `converter_lite --fmk=TFLITE --modelFile=face_detector.tflite --outputFile=face_detector`
- `converter_lite --fmk=TFLITE --modelFile=face_landmarks_detector.tflite --outputFile=face_landmarks_detector --inputShape="input_12:1,256,256,3"`

Ambos terminan con `CONVERT RESULT SUCCESS:0`.

| Salida | SHA-256 | Tamaño |
|---|---|---|
| `face_detector.ms` | `d2f01a11ccd61010a932ff0fd24059f930a9e6a07ecb94d0ecb80aa7e0127e1a` | 431 224 B |
| `face_landmarks_detector.ms` | `29d47ffa137d657ebf14441d2f4842dd0dc18c0e87214c68dd8a896022a08763` | 4 871 056 B |

Los `.ms` pesan casi el doble que los `.tflite`. No he comprobado la causa (probablemente los pesos se guardan en float32; no verificado).

**Prueba de carga:** con la herramienta `benchmark` 2.7.1 de Linux x64 (CPU del PC, 2 hilos, entrada aleatoria) ambos modelos cargan y ejecutan: detector ≈ 0,9 ms, landmarks ≈ 1,8 ms de media.
**Esos tiempos NO son los del móvil**: son de un PC dentro de un contenedor.

## Pendiente (no verificado)
- Que el runtime del Pura 70 cargue estos `.ms` (versión del runtime del móvil desconocida; el `.ms` debe ejecutarse con runtime igual o superior al convertidor 2.7.1).
- Equivalencia numérica con los `.tflite` originales (la prueba con entrada aleatoria solo demuestra que ejecutan).
- Nombres y formas de los tensores de entrada/salida del `.ms`: la salida de `benchmark` no los mostró; se leerán con `OH_AI_ModelGetInputs/Outputs` en el siguiente paso.
- Texto de licencia de los PDF de las fichas.
- (Resuelto) Los `.ms` ya están en `rawfile/models` para poder probarlos en el móvil; siguen sin validarse allí.

## Autotest de inferencia nativa (hito 1, parte 2) — 2026-11-28

**Qué se ha añadido**
- `entry/src/main/cpp/vision/ms_model.{h,cpp}`: envoltorio de MindSpore Lite (CPU, 2 hilos, fp16 desactivado, afinidad de núcleos grandes según la guía oficial).
- `entry/src/main/cpp/vision/ms_selftest.{h,cpp}`: lee un `.ms` de `rawfile`, lo construye con `OH_AI_ModelBuild` (desde buffer), lista tensores de entrada y salida, ejecuta una entrada sintética (gris 0.5) 20 veces y devuelve un informe (tiempos y estadísticas de salida).
- N-API: `runModelSelfTest(resourceManager, rawfilePath)`. Botones "Detector" y "Landmarks" en `pages/Index.ets` que muestran el informe.
- Los dos `.ms` copiados a `entry/src/main/resources/rawfile/models/` (mismos SHA-256 que arriba).

**Archivos compartidos con el grupo 2 que se han tocado** (revisar al integrar): `cpp/CMakeLists.txt`, `cpp/napi_init.cpp` (una función nueva y su registro), `cpp/types/libentry/Index.d.ts`, `ets/pages/Index.ets`, `src/mock/Libentry.mock.ets`.

**Verificado en el PC**
- Los tres `.cpp` compilan con el clang del SDK para `aarch64-linux-ohos` con `-std=c++17 -Wall -Wextra`, sin avisos.
- El enlace con `-Wl,--no-undefined` contra `libace_napi`, `libhilog_ndk`, `librawfile` y `libmindspore_lite_ndk` resuelve todos los símbolos.
- `hvigorw assembleHap` (debug, módulo `entry`): `BUILD SUCCESSFUL`. El `.hap` sin firmar (8 257 558 B) contiene `libentry.so` para `arm64-v8a` y `x86_64`, los dos `.ms` en `rawfile/models` y `ets/modules.abc`.
- `signingConfigs` está vacío: el build omite la firma. Un `.hap` sin firmar no se instala en un dispositivo real.

**NO verificado**
- Ejecución en el Pura 70: el móvil no estaba conectado (`hdc list targets` solo mostraba `COM3 UART`). Nadie ha ejecutado aún el autotest en un dispositivo, así que no hay datos de tensores, tiempos ni de compatibilidad de versión del runtime.
- Calidad numérica de las salidas.
