# Arquitectura de visión y gestos

Este módulo es una implementación C++ independiente para comparar con la del compañero. No depende de MediaPipe, Python ni servicios durante ejecución. Reutiliza dos modelos MediaPipe convertidos; el framework no se porta. La aplicación y el puente N-API pertenecen al grupo 2.

## Flujo

1. Validar buffer, dimensiones, stride, orientación, espejo y timestamp.
2. Muestrear RGB bilineal en coordenadas upright; padding negro, sin guardar imagen intermedia de cámara.
3. Si no hay tracking, o cada 500ms, ejecutar BlazeFace short-range: 128x128 RGB float32 NHWC [-1,1], letterbox cuadrado sin deformar aspecto.
4. Generar 896 anchors fixed-size (16x16x2 + 8x8x6). Aplicar sigmoid a logits, decode XYWH y seis keypoints con escalas 128; proyectar desde letterbox a píxeles upright. Greedy NMS IoU 0.3, distinto del weighted NMS de MediaPipe.
5. Exigir una detección; ninguna o varias suspenden tracking. Rotar ROI por el eje ocular y agrandar 1.5 el lado máximo.
6. Muestrear el recorte 192x192 RGB float32 NHWC [0,1]. El modelo de landmarks sin attention produce 1404 valores XYZ y un logit de presencia. Validar tamaños/tipos, sigmoid y umbral.
7. Proyectar los 468 puntos a píxeles upright. Exigir ≥445 dentro de imagen y geometría no degenerada. ROI siguiente a partir del bounding box de landmarks, eje 33↔263 y expansión 1.5.
8. Extraer yaw relativo a la cara, MAR simple y EAR bilateral. No estimar posición en pantalla ni movimiento corporal con este modelo.
9. Aplicar mediana de 3 y EMA temporal tau=65ms por feature orientado; gating de validez/calidad, activación/liberación, hold, cooldown y retorno a reposo.
10. Emitir un evento por gesto sostenido. Exigir liberar y volver a reposo. Descartar activaciones superpuestas incluso con holds distintos. Nunca ejecutar acciones del sistema.

## Estados y pérdidas

IDLE espera superar umbral después de 120ms en reposo. CANDIDATE exige permanencia por holdMs; bajar de activación cancela el candidato para no acumular intervalos de movimiento discontinuos. CONFIRMED emite una vez y pasa a COOLDOWN. Sólo liberar bajo releaseThreshold durante 120ms y cumplir cooldown permite IDLE armado.

La histéresis diferencia activar y rearmar, sin contar tiempo en banda intermedia para confirmar. Parpadeos breves no alcanzan el hold de EYES_CLOSED (mínimo 500ms al importar perfiles; la calibración exige 650ms). No existe garantía de distinguir intención de un cierre involuntario prolongado.

Pérdida, error, frame discontinuo y calidad insuficiente desarman. Si la cara reaparece con un gesto ya sostenido, no hay comando hasta reposo. Cambios de dimensiones/orientación reinician tracking. Las configuraciones iniciales están deshabilitadas.

## Runtime y compatibilidad

Dos `.tflite` oficiales se convirtieron realmente con MindSpore Lite **2.1.0** y se ejecutaron con el runtime Linux x86_64 de la misma distribución. Este dato no implica compatibilidad binaria con una librería Android, Linux o un runtime HarmonyOS diferente.

Host usa API C++ de MindSpore para ownership explícito de `shared_ptr<Context>`. Un primer adaptador a su API C causó doble liberación del contexto al destruir el modelo: el código r2.1 de ModelC toma ownership. El adaptador fue reemplazado y la inferencia/cierre se verificaron con AddressSanitizer y UndefinedBehaviorSanitizer, con detector de leaks deshabilitado por limitación del entorno. HarmonyOS usa las APIs documentadas OH_AI y el ciclo model-destroy seguido de context-destroy; este camino todavía no fue compilado ni ejecutado con un SDK real.

No se necesitó runtime alternativo tras convertir y ejecutar ambos modelos. Se conservó un build core-only para pruebas sin MindSpore. No se evaluó ni se afirma soporte de todos los operadores de attention, iris o blendshapes. Un `.task` no es entrada directa para el script de conversión.

## Límites

No hay validación clínica ni pruebas con personas con discapacidad. Las pruebas temporales son sintéticas y la inferencia estática usa una imagen pública de demostración. No hay una medición real de recall, falsas activaciones/hora ni FPS de cámara. El score de presencia no detecta con certeza blur, fatiga o intención. Antes de usar comandos se necesita calibración personal y pruebas nuevas.

Un rostro, frontal y relativamente cercano. El detector periódico puede tardar hasta redetectMs en advertir una segunda persona; no hay identificación ni verificación de continuidad de identidad. Mantener el área de captura sin terceros; para requisitos más fuertes hay que diseñar un bloqueo de identidad/operador, no asumirlo resuelto.

No hay persistencia de imágenes ni perfiles en el motor. Los tensores temporales sí contienen información facial mientras dura el procesamiento; no se promete borrado seguro de memoria. Grupo 2 debe controlar logs, persistencia, permisos y vida de los buffers.

## Fuentes primarias consultadas

- [Huawei challenge oficial](https://github.com/onirodeveloper/hackatum2026-challenge/blob/main/huawei-challenge.md).
- [Guía nativa OpenHarmony](https://github.com/openharmony/docs/blob/master/en/application-dev/ai/mindspore/mindspore-guidelines-based-native.md).
- [model.h y APIs no thread-safe](https://github.com/openharmony/docs/blob/master/en/application-dev/reference/apis-mindspore-lite-kit/capi-model-h.md).
- [MindSpore Lite 2.1.0 release](https://ms-release.obs.cn-north-4.myhuaweicloud.com/2.1.0/MindSpore/lite/release/linux/x86_64/mindspore-lite-2.1.0-linux-x64.tar.gz).
- [BlazeFace short-range graph](https://github.com/google-ai-edge/mediapipe/blob/master/mediapipe/modules/face_detection/face_detection_short_range.pbtxt).
- [Face Landmark CPU graph](https://github.com/google-ai-edge/mediapipe/blob/master/mediapipe/modules/face_landmark/face_landmark_cpu.pbtxt).
- [Detección a ROI](https://github.com/google-ai-edge/mediapipe/blob/master/mediapipe/modules/face_landmark/face_detection_front_detection_to_roi.pbtxt).
- [Landmarks a ROI](https://github.com/google-ai-edge/mediapipe/blob/master/mediapipe/modules/face_landmark/face_landmark_landmarks_to_roi.pbtxt).
- [Ownership contexto API C MindSpore r2.1](https://github.com/mindspore-ai/mindspore/blob/r2.1/mindspore/lite/src/litert/c_api/model_c.cc).
- [EAR, paper de Soukupová y Čech](https://vision.fe.uni-lj.si/cvww2016/proceedings/papers/05.pdf). El EAR es un feature; la máquina temporal y calibración de aquí son decisiones de implementación propias.
