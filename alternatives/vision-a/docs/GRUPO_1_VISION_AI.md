# MotionAccess — Computer Vision & Adaptive Gesture Engine

## Contexto y restricciones
Somos cuatro desarrolladores en hackaTUM 2026, Huawei Challenge: Imagine What's NEXT. MotionAccess es una capa de accesibilidad adaptativa para personas con discapacidad motora: un cuidador configura los movimientos disponibles y sus acciones, y el usuario controla el dispositivo sin tocar la pantalla. Categoría Intelligence; aspiramos a System Feature.

- HarmonyOS/OpenHarmony, API compatible 20, SDK recomendado 23, DevEco Studio.
- C++ con NDK/CMake; comunicación con ArkTS mediante Node-API.
- Inferencia y procesamiento local; sin cloud, servidores ni ordenador externo durante la ejecución. Python solo para desarrollo, conversión y pruebas.
- Entrega integrada en un .hap funcional.
- Grupo 1: visión, reconocimiento y calibración. Grupo 2: cámara, ArkUI, N-API, perfiles persistentes y acciones del sistema.

## Rol y forma de trabajar
Actúa como ingeniero senior de visión artificial, ML, C++ y sistemas embebidos. Inspecciona el repositorio y SDK, consulta documentación oficial, verifica compatibilidad y crea `docs/PLAN_VISION.md` con prioridades, dependencias y riesgos. Implementa y prueba de forma incremental, no te limites a recomendar. No inventes APIs ni resultados. Coordina cambios compartidos con el grupo 2.

## Reparto interno
- Persona 1: modelos, conversión, inferencia nativa, preprocesamiento y landmarks.
- Persona 2: extracción de características, gestos, filtros, calibración y pruebas. Puede comenzar con landmarks sintéticos o MediaPipe Python de referencia sin esperar a la persona 1.

## 1. Selección de modelos y runtime
Evalúa brevemente el port completo de MediaPipe (Bazel, dependencias, TFLite, ARM64/x86_64, dependencias Android/Linux). No inviertas demasiado tiempo si exige portar el framework entero.

Ruta preferida: reutilizar BlazeFace y Face Landmark/Face Mesh con MindSpore Lite. Investiga APIs del SDK, modelos TFLite, conversión a `.ms`, operadores, tensores, licencias y arquitectura objetivo. Un `.task` puede contener varios modelos y recursos: no asumas conversión directa. Verifica preprocesamiento, anchors, decodificación, recorte, transformación de coordenadas y seguimiento según el modelo elegido.

Fallback: modelos ligeros equivalentes con runtime compatible verificado (MindSpore Lite, ONNX, TFLite, ncnn u otro). Prioriza funcionamiento nativo sobre utilizar MediaPipe obligatoriamente. Registra la decisión y prueba inferencia con imagen estática en el entorno objetivo.

## 2. Pipeline de visión
Camera frame → preprocessing → face detection → facial landmarks → features → temporal filtering → personalized calibration → gesture recognition → events.

Recibir frames del grupo 2; acordar formato RGB/RGBA/YUV, dimensiones, stride, rotación, espejo, timestamps y propiedad de memoria. Implementar normalización, detección facial, ROI, landmarks y transformación al espacio original. MVP con un solo rostro; gestionar pérdida de seguimiento y calidad, evitar inferencias innecesarias y no almacenar imágenes por defecto.

## 3. Gestos
P0: HEAD_LEFT, HEAD_RIGHT, MOUTH_OPEN, EYES_CLOSED (cierre sostenido voluntario). P1: HEAD_UP, HEAD_DOWN, LEFT_WINK, RIGHT_WINK, EYEBROWS_RAISED, movimientos oculares si son fiables. P2: HAND_RAISED, FINGER_MOVEMENT, SHOULDER_MOVEMENT y otros movimientos corporales. No ampliar antes de validar P0.

Investiga EAR para ojos, MAR para boca y estimación de pose o ratios geométricos para cabeza. No confundas desplazamiento con rotación. Emite gestos, nunca acciones del sistema.

## 4. Calibración individual
- Registrar varios segundos de reposo: orientación, apertura natural de ojos y boca, variabilidad y calidad.
- Registrar varias repeticiones de cada movimiento disponible: amplitud, duración, velocidad, variabilidad y repetibilidad. No exigir movimientos imposibles.
- Generar baseline, umbral de activación y liberación, duración mínima, cooldown, sensibilidad y requisito de calidad por gesto; permitir edición posterior.
- Validar repetibilidad y falsas activaciones en reposo. Advertir si dos gestos son difíciles de distinguir; permitir desactivar uno. No realizar diagnóstico médico.

## 5. Robustez temporal
Implementa EMA, filtro mediano cuando proceda, histéresis, duración mínima, debounce, cooldown, retorno a reposo y gating por calidad. Máquina de estados IDLE → CANDIDATE → CONFIRMED → COOLDOWN → IDLE. Un movimiento sostenido no debe generar eventos repetidos. El parpadeo natural no debe activar selección. Suspender comandos cuando se pierde el rostro o la calidad es insuficiente. No afirmar que una cámara distingue con certeza la voluntariedad: reducir falsas activaciones mediante calibración y análisis temporal.

## 6. Contrato compartido (versión 1)
```typescript
interface GestureEvent {
  schemaVersion: number;
  gesture: string;
  confidence: number;
  durationMs: number;
  timestampMs: number;
}
interface GestureConfig {
  gesture: string;
  enabled: boolean;
  baseline: number;
  activationThreshold: number;
  releaseThreshold: number;
  holdMs: number;
  cooldownMs: number;
}
interface CalibrationProfile {
  schemaVersion: number;
  profileId: string;
  gestures: GestureConfig[];
}
```
Ejemplo: `{"schemaVersion":1,"gesture":"HEAD_RIGHT","confidence":0.95,"durationMs":450,"timestampMs":1795860000000}`. Confidence es una puntuación documentada, no necesariamente una probabilidad calibrada.

API funcional propuesta: `initialize(modelPaths, options)`, `processFrame(frame)`, `startCalibration(gesture)`, `captureCalibrationSample()`, `finishCalibration()`, `getCalibrationProfile()`, `setCalibrationProfile(profile)`, `setGestureEnabled(gesture, enabled)`, `reset()`, `release()`. Son contratos propios, no APIs existentes de HarmonyOS. Acordar tipos C++, estados, errores, unidades, timestamps, buffers y concurrencia antes del puente N-API. Documentar en `docs/integration-contract.md` conjuntamente.

## 7. Estructura propuesta
```text
entry/src/main/cpp/
├── CMakeLists.txt
├── vision/                 # inference_engine, face_detector, face_landmarker, image_processor
├── gestures/               # gesture_engine, head_tracker, eye_tracker, mouth_tracker
│                           # temporal_filters, gesture_state_machine
├── calibration/            # calibration_engine, user_profile
└── common/                 # frame, landmarks, gesture_event
entry/src/main/resources/rawfile/models/
tests/{vision,gestures,calibration}/
tools/model_conversion/
docs/vision-engine.md
```
Adaptar al repositorio real. No modificar ArkUI ni N-API del otro grupo sin coordinación. Ramas `feature/vision-engine` y `feature/gesture-engine`; integrar en `develop`.

## 8. Pruebas y métricas
Landmarks sintéticos, imágenes autorizadas, secuencias temporales, gestos mantenidos, parpadeos naturales, movimientos pequeños, temblores simulados, pérdida de seguimiento, posiciones de reposo y perfiles diferentes. Medir latencia de inferencia y reconocimiento, FPS, falsas activaciones, aciertos y memoria cuando sea posible. No inventar resultados ni afirmar pruebas clínicas inexistentes.

## 9. Orden de ejecución
1. Verificar compilación nativa.
2. Seleccionar modelo/runtime y ejecutar inferencia estática.
3. Obtener landmarks reales.
4. Reconocer tres gestos; desarrollar pruebas en paralelo.
5. Añadir filtros y calibración.
6. Exponer API C++ e integrar con grupo 2.
7. Validar tiempo real, optimizar y documentar.

## 10. Criterios de aceptación
Modelo local en entorno objetivo; landmarks reales; al menos tres gestos; dos configuraciones de sensibilidad; sin repeticiones accidentales al mantener gesto; pausa por pérdida de seguimiento; eventos consumibles mediante N-API; sin Python en ejecución final.

## 11. Entregables
Código C++, modelos y licencias, scripts reproducibles de conversión, CMake y dependencias, pruebas, plan, arquitectura, instrucciones de compilación, contrato común y contribuciones a README.md y AI_WORKFLOW.md. Documentar herramientas y modelos de IA utilizados, prompts principales, revisión y pruebas, flujo de inferencia, datos, privacidad, limitaciones e incompatibilidades. No publicar credenciales ni datos personales.

Comienza inspeccionando el repositorio y resolviendo la compatibilidad del primer modelo facial. Si una funcionalidad no puede verificarse, indícalo expresamente. Prioriza una demostración real e incremental.
