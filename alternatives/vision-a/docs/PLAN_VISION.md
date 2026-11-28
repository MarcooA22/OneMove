# MotionAccess — plan del grupo 1

Fecha de inicio: 28/11/2026. Fuente de alcance: GRUPO_1_VISION_AI.md.

No había repositorio del equipo al comenzar; Marco confirmó que lo creará un compañero. Se trabaja en un módulo integrable sin tocar ArkUI ni N-API. SDK, hvigor, HDC, emulador y dispositivo no están presentes en este entorno. El alcance actual está autorizado por el pedido explícito de implementar el adjunto.

## Orden y gates

1. Compilar núcleo C++17 sin dependencias de plataforma y probar buffers, features y estados.
2. Convertir modelos oficiales con MindSpore Lite 2.1.0: BlazeFace short-range y Face Landmark sin attention. Conversión de ambos verificada, resultado SUCCESS:0. Inferencia host verificada por separado: 468 landmarks reales, con casos de rotación, espejo, ausencia y dos rostros.
3. Implementar detección 128x128, anchors 896, decode, NMS y recorte rotado 192x192; proyectar 468 landmarks a píxeles originales upright.
4. Probar inferencia estática host con imagen pública de ejemplo. Este gate NO sustituye prueba en HarmonyOS.
5. Validar cuatro gestos P0 con secuencias sintéticas, filtros, reposo, cierre sostenido y calibración personal.
6. Entregar API C++, tipos ArkTS y contrato al grupo 2. Contrato propuesto, no acordado todavía.
7. En el SDK del equipo: compilar enlace OH_AI con mindspore_lite_ndk, integrar captura/N-API y medir emulador/dispositivo.

## Decisiones

No portar MediaPipe completo para el MVP. El framework requiere grafo/calculators, Bazel, protobuf, Abseil, TensorFlow Lite, adaptación de cámara/GPU y build por ABI. No hay un target OpenHarmony verificado aquí; el beneficio no justifica ese trabajo antes de la primera demo. Se reutilizan los modelos y se reimplementa el pipeline necesario en C++.

Ruta elegida: MindSpore Lite CPU. Se usa el runtime Linux sólo para prueba de desarrollo; la app final debe usar la librería nativa de su SDK. No reutilizar un .so Linux o Android en OpenHarmony. No se usa .task ni se presupone que un bundle pueda convertirse directamente.

P0: HEAD_LEFT, HEAD_RIGHT, MOUTH_OPEN, EYES_CLOSED. P1/P2 quedan fuera hasta probar P0 en destino. El yaw es un proxy geométrico relativo al rostro, no grados ni posición de la cara en pantalla. La calibración determina la polaridad real por persona/cámara.

## Riesgos y dependencias

| Riesgo | Resolución / responsable |
|---|---|
| Repositorio y SDK ausentes | Grupo 2 aporta repo y SDK/ABI; no afirmar .hap existente |
| Operadores/modelo distinto en destino | probar load y predict en SDK real; guardar status exacto |
| Cámara NV12/NV21 | contrato inicial acepta RGB/RGBA/BGRA; grupo 2 convierte o se acuerdan planos/strides antes de ampliar |
| Rotación/espejo incorrectos | metadatos obligatorios y pruebas de orientación |
| Falsas activaciones | calibración, hold, calidad, cooldown, regreso a reposo; no afirmar voluntariedad cierta |
| Seguimiento de otro rostro | MVP de un rostro, usuario frontal, no identidad; no usar con terceros entrando en campo |
| Acciones de otras apps | grupo 2 verifica permisos/app de sistema; este módulo sólo emite eventos |
| Privacidad/licencias | no retener imágenes; hashes y procedencia de pesos, conservar avisos de terceros |

## Aceptación pendiente en destino

Modelo local + landmarks reales + tres gestos observables + dos sensibilidades personales + ausencia de repetición sostenida + suspensión por pérdida + eventos N-API + .hap firmado sin Python ni ordenador externo en ejecución. Los resultados host se documentarán por separado.

## Estado al empaquetar

Núcleo implementado, 24 casos sintéticos aprobados, conversión reproducida con hashes idénticos y siete comprobaciones host de inferencia/errores. Comprobados Address/UB sanitizers; LeakSanitizer no disponible por ptrace. Sin repo del equipo ni SDK local, se entrega ZIP independiente para comparar, según instrucción posterior de Marco. No se tocó el trabajo del compañero. Evidencia y límites en VALIDATION.md.
