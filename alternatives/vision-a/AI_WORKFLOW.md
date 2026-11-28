# AI workflow — implementación independiente A

Este documento cubre sólo este módulo del grupo 1. El equipo debe sumar herramientas/prompts de los otros integrantes antes de entregar.

## Herramientas y participación

Asistente de programación Codex, familia GPT-6 según la configuración de esta sesión. No se verificó un identificador de modelo más específico. Se usaron ejecución local, apply_patch, compilador GNU C++, CMake, clang-format, AddressSanitizer, UndefinedBehaviorSanitizer, conectores GitHub/Drive/Library y búsquedas web para documentación primaria. No se usaron subagentes. Las utilidades de Drive/Library son infraestructura de desarrollo, no dependencias de la aplicación. No se afirma trabajo manual de implementación de Marco sobre este código.

El usuario pidió primero cargar su contexto y ejecutar `GRUPO_1_VISION_AI.md`; luego indicó que otro compañero estaba usando el mismo prompt y autorizó continuar para comparar implementaciones. No existía repo del equipo al comenzar. No se publicaron commits, PRs ni mensajes externos.

## Prompt técnico principal

Se conserva el adjunto de alcance en `docs/GRUPO_1_VISION_AI.md`. Instrucciones principales: implementar visión/gestos/calibración en C++ con procesamiento local, evaluar brevemente port de MediaPipe, preferir BlazeFace/Face Landmark con MindSpore Lite, no inventar APIs ni resultados, acordar contrato con grupo 2, priorizar cuatro gestos P0, aplicar gating temporal, probar incrementos y no tocar ArkUI/N-API sin coordinación.

Las decisiones de implementación del asistente están en `docs/PLAN_VISION.md` y el contrato. La aprobación para producir una alternativa de código no significa que el equipo haya revisado o aceptado arquitectura, contrato o umbrales.

## Modelos, datos e inferencia

Se reutilizan BlazeFace short-range y Face Landmark legacy sin attention, descargados de MediaPipe oficial, hash-pinned y convertidos con MindSpore Lite 2.1.0. No se entrenó ni ajustó una red. No se usa LLM en la app. Los umbrales personales de gestos se estiman estadísticamente de capturas de reposo y repeticiones explícitas, sin diagnóstico.

Entrada local RGB/RGBA/BGRA → crop/normalización → detección/landmarks CPU → geometría → filtros → calibración/estados → eventos. La inferencia final no llama a un servidor. Los modelos y scripts reproducibles se incluyen. Python sólo prepara/convierten archivos o imágenes en desarrollo.

Sólo se usó una imagen pública de ejemplo para pruebas de inferencia host. Los gestos se verificaron con features/landmarks sintéticos; no hubo pruebas clínicas ni usuarios reales. El motor no persiste imágenes; el puente del grupo 2 debe conservar esta propiedad. La salida de CLI muestra landmarks de la imagen de desarrollo; no es una opción de logging de producción.

## Revisión, pruebas y límites

El asistente compiló el módulo, ejecutó pruebas temporales y de calibración, verificó inferencia real de modelos convertidos y repitió comprobaciones con sanitizers. Se corrigieron errores observados, incluidos glog/RPATH y una doble liberación de contexto en la API C Linux. Se cambió el adaptador host a la API C++ con ownership explícito. La rama OH_AI usa documentación oficial pero no fue compilada ni probada en el SDK del equipo.

`docs/VALIDATION.md` y `validation/` contienen evidencia y límites del entorno. El detector de memory leaks no se pudo ejecutar por restricción ptrace del entorno; Address/UB sanitizers sí se ejecutan con detect_leaks=0. No presentar eso como un análisis completo de fugas o de librerías del proveedor, que no están instrumentadas.

No hay .hap, UI, N-API implementado, prueba en emulador/dispositivo, permisos de control de otras apps ni grabación real. No se logró toda la aceptación del adjunto en este entorno; el módulo sirve para comparar e integrar esos pasos. Los comentarios y documentación generados requieren revisión humana antes de la entrega pública.
