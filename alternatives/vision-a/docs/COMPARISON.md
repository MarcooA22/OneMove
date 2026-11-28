# Cómo comparar las dos implementaciones

Esta alternativa A fue creada independientemente; no se leyó ni modificó el código del compañero. No elegir por cantidad de archivos o claims. Elegir por evidencia en el mismo destino.

| Prueba común | Qué revisar en A y en B |
|---|---|
| Carga real de modelos en ABI/SDK elegido | No basta conversión exitosa; load + predict + release sin crash |
| Imagen fija autorizada | Coordenadas sobre ojos/boca, no sólo count de landmarks |
| Frame RGB/RGBA con padding | Respetar rowStride y tamaño de buffer |
| Rotación y espejo | No invertir dos veces preview/cámara; mapear gesto al lado que demuestra la persona |
| Traslación y escala | Mover la cara sin girar no debe equivaler automáticamente a HEAD_LEFT/RIGHT |
| Parpadeos 100–300ms | Cero selecciones en esta secuencia controlada |
| Cierre sostenido disponible | Un evento tras hold; sin repetir durante ≥5s |
| Gesto mantenido y liberación | Sólo rearmar tras volver bajo release durante reposo y cumplir cooldown |
| Pérdida/reaparición | Mantener gesto al reaparecer no dispara hasta reposo |
| Cara no válida / multi-face | Suspender; declarar período de redetección y ausencia de identidad |
| Frames desordenados / huecos | No sumar hold a través de cortes |
| Reposo asimétrico | Baselines personales, no exigir cabeza/boca/ojos ideales |
| Movimientos pequeños pero repetibles | Umbral basado en separación de ruido, no amplitud universal |
| Dos sensibilidades | Comprobar el cambio de umbral y conducta sobre secuencia nueva |
| Dos gestos correlacionados | Reportar conflicto, desactivar o recalibrar; evitar doble comando |
| Integración N-API | Ownership de buffer, worker serial, teardown y errores |
| Rendimiento | Misma imagen/secuencia y dispositivo; latencia p50/p95, memoria y falsa activación por tiempo real |

El informe host de esta alternativa no demuestra respuesta de cámara ni rendimiento HarmonyOS. Usar sus tests como casos de comparación, no considerar el propio test sintético una validación de usuario.

No hay que fusionar ambos pipelines completos. Después de medir, elegir un runtime/visión principal y conservar del otro sólo piezas con una ventaja demostrable, como calibración o estados. El contrato definitivo debe acordarse con el grupo 2 antes de integrar.
