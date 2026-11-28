# Validación de la implementación independiente A

28/11/2026. Trabajo implementado y comprobado por el asistente, pendiente de revisión del equipo. No es validación de usuario, clínica ni de HarmonyOS.

## Resultados ejecutados

| Prueba | Resultado y evidencia |
|---|---|
| Build C++17 Linux x86_64 con MindSpore Lite 2.1.0 | Correcto, GNU C++ 14.2.0 / CMake 4.4.5 |
| Núcleo sin SDK/runtime | Build separado y mismo conjunto de casos; backend de inferencia explícitamente no configurado |
| Pruebas del núcleo | 24 casos aprobados; `validation/core_tests.log` |
| AddressSanitizer + UndefinedBehaviorSanitizer | 24 casos aprobados; inferencia y destrucción de modelos ejecutadas sin reporte Address/UB; `validation/asan_tests.log` y `validation/asan_inference.log` |
| LeakSanitizer | No utilizable en este entorno bajo ptrace; detect_leaks=0 en la pasada final. No afirmar ausencia de fugas |
| Conversión de originales | Ambos `.tflite` → `.ms`, `CONVERT RESULT SUCCESS:0` |
| Repetición de conversión | Hashes idénticos a los empaquetados con el mismo convertidor; manifest verificado |
| Imagen pública estática 820x1024 | Rostro presente, 468 landmarks y features válidos, 30 repeticiones |
| Imagen rotada 90° y metadata inversa | 468 landmarks; error máximo vs imagen upright ~0.00108 píxeles |
| Buffer espejado y metadata correcta | 468 landmarks; error máximo ~0.00109 píxeles |
| Imagen negra | Sin rostro, sin landmarks utilizables |
| Composición de dos rostros | Sin tracking aceptado en esa prueba |
| Modelo inexistente y modelo con shape incorrecto | Salida con error controlado (exit code 1), sin crash |

`validation/static_smoke_metrics.json` conserva las mediciones de la pasada estática. Medias observadas por frame: portrait 3.519ms, rotado 3.161ms, espejado 2.311ms. Son tiempos de un host Linux repitiendo un fixture, con tracking; varían entre ejecuciones. No equivalen a FPS de cámara, latencia móvil ni rendimiento garantizado. El CLI incluye una primera detección y redetecciones periódicas dentro del promedio; no incluye carga de modelos ni captura.

Los logs de sanitizers sólo cubren el código instrumentado y sus interacciones; las librerías precompiladas del proveedor no fueron recompiladas con sanitizers. Un log vacío de inferencia significa que no hubo reporte en esa pasada, no un análisis exhaustivo del proveedor.

## Casos temporales y calibración

Los 24 casos cubren configuraciones deshabilitadas por defecto; cuatro P0; gesto sostenido sin repetición; liberar y rearmar; parpadeo breve; guiño unilateral sin EYES_CLOSED; pérdida/reaparición sostenida; calidad baja/NaN/frames discontinuos; superposición con holds iguales y distintos; jitter y temblor bajo umbral; perfiles inválidos; reposo y tres repeticiones; amplitud insuficiente; dos sensibilidades; direcciones de cabeza superpuestas; no reutilizar frames entre repeticiones; conflicto entre boca y cabeza; strides/canales/rotación; letterboxing; anchors/decode/NMS; invariancia geométrica a traslación/escala/roll; ciclo de vida inicial.

Estas secuencias son sintéticas. Cero activaciones en un caso sintético no equivale a una tasa real de falsos positivos. La prueba de repetibilidad de calibración usa sus propios segmentos y requiere validación posterior con ejemplos nuevos.

## Cómo repetir

```sh
ctest --test-dir build --output-on-failure
python3 tools/model_conversion/prepare_models.py
python3 tools/host_fixture.py
python3 tools/validate_host.py
cmake -S . -B build-asan -DMSLITE_ROOT="$PWD/.deps/mindspore-lite-2.1.0-linux-x64" -DMOTIONACCESS_SANITIZE=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build-asan -j4
ASAN_OPTIONS=detect_leaks=0 ./build-asan/motionaccess_tests
ASAN_OPTIONS=detect_leaks=0 ./build-asan/motionaccess_infer entry/src/main/resources/rawfile/models/face_detection_short_range.ms entry/src/main/resources/rawfile/models/face_landmark.ms build/portrait.ppm 3
```

La fixture se descarga explícitamente, no se incluye su imagen ni landmarks individualizados en el paquete. El informe conserva sólo features y métricas para comparación. Las dependencias de instalación se describen en el README.

## Gates sin cumplir

Compilación y ejecución OHOS API20+ / ABI real; inferencia estática allí; cámara real; prueba de tres gestos de una persona; calibración de una persona y dos sensibilidades sobre ejemplos nuevos; N-API; ArkUI; persistencia; acciones del sistema; .hap firmado y grabación. El módulo sólo implementa la parte C++ y define el contrato. No se midió memoria pico ni falsos positivos/hora, recall o latencias p95 de cámara.
