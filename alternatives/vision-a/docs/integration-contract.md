# Grupo 1 ↔ Grupo 2 — contrato propuesto v1

Estado: implementación independiente de comparación. No fue acordado aún con el otro grupo. Las funciones son propias de MotionAccess; no son APIs de HarmonyOS. No incluye N-API ni ArkUI.

## Ownership, concurrencia y errores

Una instancia `motionaccess::MotionAccess` en un único worker serial. Todas las llamadas, también configuración, reset y release, deben ejecutarse allí. Las APIs OH_AI de modelo no son thread-safe. No ejecutar inferencia en el hilo de UI. Mantener como máximo un frame pendiente y descartar frames viejos si el productor supera el procesamiento.

`FrameView` toma un buffer prestado válido hasta que `processFrame` termine. No guarda punteros a píxeles ni imágenes. Para trabajo asíncrono de N-API el grupo 2 debe copiar el ArrayBuffer o mantener su propiedad y referencia hasta completar; no liberar ImageReceiver antes. Sólo el puente devuelve eventos/resultados al hilo de ArkTS. `release` espera primero a que terminen las tareas pendientes; no puede competir con `processFrame`.

El API C++ lanza `invalid_argument` para entradas incorrectas, `logic_error` para ciclo de vida inválido y `runtime_error` para fallos de inferencia. El puente debe capturar excepciones y devolver códigos/errores explícitos, nunca atravesar N-API con una excepción C++. Frente a error, pérdida, mala calidad, salto >250ms o timestamps repetidos/regresivos se suspende reconocimiento. Se exige reposo de 120ms antes de armar cada gesto.

## Frames y coordenadas

| Campo | Definición |
|---|---|
| data, sizeBytes | Memoria RGB/RGBA/BGRA de 8 bits, tamaño real |
| width, height | Dimensiones del buffer antes de rotación, 2..8192 |
| rowStrideBytes | Bytes reales de cada fila, incluidos padding |
| format | RGB888 / RGBA8888 / BGRA8888; alpha ignorado |
| rotationClockwise | 0 / 90 / 180 / 270 para poner el buffer derecho |
| bufferMirrored | Si true, deshacer espejo horizontal después de rotar; no describe sólo el preview |
| timestampMs | Milisegundos monótonos, no decrecientes, de un solo reloj; distintos por frame |

NV12, NV21 y YUV420 no están soportados en este módulo. Grupo 2 convierte a RGB o acuerda formato, planos, pixel stride y rango/color antes de implementar una conversión. No reinterpretar YUV como RGB.

Los landmarks son **píxeles upright sin espejo**, no coordenadas normalizadas ni del preview. `z` está en píxeles equivalentes del ancho del recorte, no milímetros. Para dibujar el preview hay que transformar escala, letterboxing y espejo por separado. El motor no confunde traslación de la cara con giro de cabeza: usa relaciones internas del rostro; yawProxy sigue siendo aproximado, sin garantía de pose 3D exacta.

## Perfil v1 y semántica de umbrales

Los campos obligatorios del adjunto se conservan. Se añaden `polarity` (1 o -1) y `minQuality` (0..1). Al cargar perfiles previos que no los incluyan, el grupo 2 debe completar los valores del gesto a partir de `defaultProfile()`, no asumir una polaridad común.

`orientedValue = polarity * (featureRaw - baseline)`.

`activationThreshold` y `releaseThreshold` son magnitudes positivas en unidades del feature, y activation > release >= 0. `baseline` es la mediana de reposo del feature bruto. Ojos usa max(EAR izquierdo, EAR derecho), de modo que ambos deban cerrarse. Boca usa distancia 13↔14 / distancia 61↔291. Cabeza usa nariz 1 relativa al eje ocular 33↔263, dividida por la distancia ocular. La calibración aprende el signo para HEAD_LEFT / HEAD_RIGHT y rechaza ambos con el mismo signo. No representa grados.

Todas las configuraciones iniciales están deshabilitadas. Las constantes iniciales son ejemplos de ingeniería, no umbrales universales ni una calibración de una persona.

`GestureEvent` mantiene schemaVersion, gesture, confidence, durationMs, timestampMs. Sólo se emiten los cuatro P0. El timestamp usa el mismo reloj del frame. `durationMs` mide desde el candidato filtrado que superó umbral, no duración total del movimiento físico. `confidence` es calidad × min(valor/umbral,1); por emitirse sólo arriba del umbral normalmente equivale al score de presencia. **No es probabilidad calibrada ni prueba de voluntariedad.**

## API implementada en C++

```cpp
MotionAccess engine;
engine.initialize(detectorMsPath, landmarkMsPath, options);
FrameResult result = engine.processFrame(frame);
engine.startCalibration("REST"); // o HEAD_LEFT/HEAD_RIGHT/MOUTH_OPEN/EYES_CLOSED
bool captured = engine.captureCalibrationSample(); // último frame nuevo y válido
bool repetition = engine.markCalibrationRepetition(); // fin de cada hold disponible
CalibrationReport report = engine.finishCalibration(0.5f); // sensibilidad [0,1]
const CalibrationProfile& p = engine.getCalibrationProfile();
engine.setCalibrationProfile(profile);
engine.setGestureEnabled(Gesture::MouthOpen, true);
engine.reset();
engine.release();
```

`initialize` y `release` limpian perfiles. `reset` cancela una calibración activa y conserva el perfil instalado. `setCalibrationProfile` cancela la sesión de calibración y descarta su reposo anterior. Persistir sólo los escalares del perfil; la UI administra ID personal, guardado y selección.

Durante calibración no se emiten comandos. REST exige ≥30 capturas válidas sobre ≥2 segundos sin huecos >250ms. Se registran las muestras de reposo y luego ≥3 holds separados usando `markCalibrationRepetition`. Cada hold exige ≥5 capturas sobre ≥300ms; para EYES_CLOSED debe durar al menos 650ms. Capturar un segmento de hold, no toda la secuencia de reposo→movimiento→reposo: el operador/UI decide cuándo está demostrando el gesto. No exigir gestos no disponibles.

El informe devuelve amplitud, variabilidad, duración mediana y velocidad máxima mediana de los segmentos. Esta velocidad sólo describe los segmentos capturados, no la velocidad completa de entrada al gesto. Se prueban separación de ruido, repetibilidad de amplitudes y conflictos con gestos ya activados. Las fracciones de reposo/repetibilidad son comprobaciones sobre las muestras de calibración, no precisión de validación independiente. Dos sensibilidades modifican activación entre 35% y 75% de la separación reposo/gesto. Duración mínima se adapta de forma conservadora, manteniendo el mínimo para ojos. Cooldown sigue editable y arranca en 800ms.

Para dos gestos que se confundan, la UI puede desactivar uno y repetir. Después de calibrar, probar reposo nuevo y repeticiones nuevas. No se diagnostican capacidades médicas.

## Integración de build en DevEco

Agregar este directorio con `add_subdirectory` desde el CMake existente del grupo 2 y enlazar su librería N-API contra `motionaccess_vision`. El target detecta el toolchain OHOS y enlaza `mindspore_lite_ndk`. No sustituir el CMake principal existente ni renombrar su módulo N-API.

Copiar los dos `.ms` a `entry/src/main/resources/rawfile/models/`. El grupo 2 resuelve/copía a `filesDir` para obtener rutas legibles por `OH_AI_ModelBuildFromFile`, sin rutas rawfile inventadas. Alternativamente debe añadirse una variante que reciba bytes usando OH_AI_ModelBuild; no está implementada en esta versión.

Pendiente en el SDK real del equipo: includes y enlace del adaptador OH_AI, disponibilidad SystemCapability.Ai.MindSpore, ABI x86_64/arm64-v8a, load/predict, permisos de cámara, sincronización y eventos N-API, acciones de sistema y firma del `.hap`. Hasta comprobarlo no hay integración HarmonyOS validada.
