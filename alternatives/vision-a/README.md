> Source-only contribution: weights are not committed. Run `python3 tools/setup_host.py`, then `python3 tools/model_conversion/prepare_models.py --download --converter .deps/mindspore-lite-2.1.0-linux-x64/tools/converter/converter/converter_lite` before inference. The original ZIP included weights; this PR retains their hashes and reproducible scripts. This alternative is not wired into the OneMove app.

# MotionAccess — visión y gestos, implementación independiente A

Módulo C++17 del grupo 1 para comparar con el código del compañero e integrar en MotionAccess. Incluye detector facial, 468 landmarks, HEAD_LEFT / HEAD_RIGHT / MOUTH_OPEN / EYES_CLOSED, filtros, calibración por persona y eventos. Modelos locales `.ms` ya convertidos e inferencia host verificada. **No es una app `.hap` terminada.**

Empezar por [PLAN_VISION](docs/PLAN_VISION.md), [contrato de integración](docs/integration-contract.md), [arquitectura](docs/vision-engine.md) y [validación](docs/VALIDATION.md). La carpeta `entry` sigue el layout del proyecto final pero no contiene ArkUI, N-API, permisos o firma. No reemplazar el `entry` de la otra implementación sin comparar.

## Pruebas del núcleo sin SDK ni runtime

Requiere CMake ≥3.16 y un compilador C++17. En el entorno de desarrollo se usaron GNU C++ 14.2.0 y CMake 4.4.5.

```sh
cmake -S . -B build-core -DCMAKE_BUILD_TYPE=Release
cmake --build build-core -j4
ctest --test-dir build-core --output-on-failure
```

El build core-only compila todo con un backend explícitamente no configurado; `initialize` falla si se intenta inferencia. No produce landmarks simulados.

## Inferencia real de desarrollo en Linux x86_64

Requiere Python ≥3.12 para el instalador de desarrollo y Pillow sólo para preparar la imagen de ejemplo. Python no participa en la inferencia C++ ni en la app final. El instalador descarga un archivo oficial de aproximadamente 57MB con checksum fijo.

```sh
python3 tools/setup_host.py
cmake -S . -B build -DMSLITE_ROOT="$PWD/.deps/mindspore-lite-2.1.0-linux-x64" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
ctest --test-dir build --output-on-failure
python3 -m pip install pillow
python3 tools/host_fixture.py
./build/motionaccess_infer entry/src/main/resources/rawfile/models/face_detection_short_range.ms entry/src/main/resources/rawfile/models/face_landmark.ms build/portrait.ppm 30 > build/inference.json
python3 tools/validate_host.py
```

El binario acepta cualquier PPM P6 RGB de 8 bits autorizado, no sólo ese fixture. Imprime los landmarks, features y promedio de latencia del pipeline. `repetitions` repite una imagen estática; no es un benchmark de cámara en tiempo real. No guarda imágenes de cámara.

Para reconstruir los `.ms` con la versión usada:

```sh
python3 tools/model_conversion/prepare_models.py --converter .deps/mindspore-lite-2.1.0-linux-x64/tools/converter/converter/converter_lite
```

Sin `--converter` verifica hashes de modelos empaquetados. `--download` obtiene originales faltantes. No usar convertidores cloud/device indistintamente ni reemplazar los modelos por `.task` sin adaptar el pipeline. La app sólo necesita los `.ms`, no los `.tflite` originales, convertidor o runtime Linux.

## Integrar en HarmonyOS / OpenHarmony

El grupo 2 conserva su app, CMake principal y módulo N-API. Agregar este directorio C++ como subdirectorio y enlazar `motionaccess_vision`. El camino OHOS incluye `<mindspore/model.h>` y enlaza `mindspore_lite_ndk` del SDK. Resolver rutas de modelos como explica el contrato, copiar frames con ownership válido y serializar llamadas en un worker. Configurar API mínimo 20 en la aplicación real. La recomendación API 23 viene del adjunto del equipo; no está verificada aquí con DevEco.

Este entorno no tenía DevEco, SDK, hvigor, HDC, emulador ni dispositivo. No se afirma compilación OHOS, eventos N-API consumidos, control de otras apps, FPS móvil ni `.hap` firmado. Esos gates siguen pendientes en el equipo. Tampoco se crea una app artificial para ocultar esas dependencias.

## Comparación con la otra implementación

Ejecutar ambas con los mismos originales y timestamps. Comparar unidades y normalización de coordenadas, ROI al girar/espejar, baseline/polaridad, parpadeos 100–300ms, gesto sostenido ≥5s, liberación, pérdida/reaparición, conflictos y calibres distintos. Medir carga/predict, inferencia + filtros y memoria en el mismo ABI/SDK, no comparar timings Linux con móvil. Para demostración, usar nuevas repeticiones después de calibrar y registrar errores reales.

## Experiencia con la plataforma

Funcionó: modelos pequeños convertidos sin custom ops adicionales, inferencia CPU local y separación del núcleo C++ respecto de UI. Problemas observados en desarrollo: dependencia transitoria glog y búsqueda de librerías en Linux; ownership distinto de contexto entre API C host y flujo OH_AI documentado; no había SDK para comprobar el target. Las incidencias del dispositivo deben agregarse cuando se pruebe allí, sin atribuir al SDK errores observados sólo en Linux.

## Licencias y privacidad

Ver [THIRD_PARTY_NOTICES](licenses/THIRD_PARTY_NOTICES.md), licencia upstream conservada y manifest con hashes. El código nuevo fue generado por un asistente durante el hackathon y necesita revisión del equipo antes de integrarlo. No se eligió una licencia para el código original del equipo: queda a decisión de sus autores. No contiene secretos ni imágenes personales de Marco. La imagen pública de prueba no se redistribuye en este paquete; el helper la descarga explícitamente.
