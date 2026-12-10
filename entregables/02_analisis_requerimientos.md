> Alcance vigente: cámara USB en Raspberry Pi 4/PC con daemon C++/ncnn; fuente archivo de video no soportada. Las menciones Python/Lichee que siguen registran antecedentes académicos, no el runtime actual. Véase [descripción vigente](01_descripcion_sistema.md).

# Requisitos de esta implementación

Alcance vigente: cámara USB V4L2 en Raspberry Pi 4 ARM64 y PC Linux, pesos propios knife/pistol en ncnn y seguimiento web mediante daemon C++17. El servicio no admite archivos de video ni carga directa de checkpoints `.pt`. Lichee RV Dock y el runtime Python son antecedentes de desarrollo. «Implementado» significa presente en código; la [matriz](03_matriz_verificacion.md) distingue pruebas host, registros físicos y pendientes.

## Correspondencia con el enunciado académico

La [matriz visual](03_matriz_verificacion.html) identifica `ACA-01…08` para equipo, comunicación MCU, sensado, bring-up, reset, interfaz, carcasa e instrumentación; `ENT-01…05` para descripción/requisitos, repositorio, aportes, declaración IA y video. `FUN-01…15` y `INT-PI-01` relacionan funcionalidades concretas con pruebas y límites. La existencia de código o un test host no acredita por sí sola un requisito físico.

| Exigencia original | Estado sustentado ahora | Evidencia para cerrar |
|---|---|---|
| Equipo ≤4 | Tres integrantes y aportes actualizados por confirmación del usuario | Reporte vigente en team_contributions.md |
| SBC–microcontrolador | Excepción reportada en documentos históricos; sin soporte docente adjunto | Adjuntar excepción o implementar comunicación si no es aceptada |
| Sensado/actuación física | Raspberry+cámara+detección operativas según confirmación actual del equipo | La aceptación académica del sensado visual se distingue de la integración |
| Bring-up + manual | Manual y estado inicial probados parcialmente host | Ensayo real con usuario no experto y reinicio |
| Factory reset | Ruta/capacidades probadas host | Reset→bring-up completo y persistencia en Pi |
| Interfaz local o LEDs+web | Dashboard web implementado; no hay LED/interfaz local física añadida | Confirmar alternativa aceptada por docente y demostrarla |
| Carcasa | Materialización reportada por equipo | Fotos e inspección del prototipo |
| Instrumentación soft y red | Código/telemetría implementados, CPU con prueba host | Contrastar métricas y registrar uso sostenido Pi |
| Matriz con implementador/verificador/herramientas | Matriz de 29 escenarios, responsables vigentes, herramientas y resultados; Raspberry confirmada | Identidad humana por caso solo cuando consta, sin atribución automática |
| IA con resultados de chats y verificación | Declaración, prompts, resultados, fuentes aportadas y anexos SHA-256 disponibles | Los anexos no se presentan como transcripción completa |
| Video | Fuera del cierre solicitado por el usuario | No se afirma exención académica |

El antecedente CTX-17 no se usa como evidencia de autorización docente independiente. Tampoco se interpreta la exclusión inicial de micros de esta tarea documental como aprobación académica del requisito.

## Criterios operativos vigentes

| Área | Aceptación actual | Evidencia y pendiente |
|---|---|---|
| Fuente/modelo | USB, manifest/clases/hashes y dimensiones coherentes | CTest host y herramientas offline; cámara física por plataforma requiere registro |
| Bring-up/reset | Guardado atómico, workers autónomos, retorno a needs_setup conservando pesos | Pruebas de contrato nativo; reboot/power-cycle físico pendiente |
| Video/tracking | Cadencias separadas, memoria acotada, cajas asociadas al timestamp de captura | Regresión host; calidad visual y estabilidad sostenida Pi pendientes |
| Instrumentación | FPS, espera V4L2, JPEG, CPU total/núcleo/hilo y RSS con alcance explícito | CTest y contrato JSON; comparación sostenida en placa pendiente |
| Detección | Dos clases propias sin inventar cajas ni clases del preset público | Paridad de exportación; precisión/recall requieren escenas etiquetadas |

## Confirmación de integración y responsabilidades vigentes

El usuario confirma que la implementación Raspberry, cámara y detección en
tiempo real está realizada. La matriz identifica esa evidencia en `INT-PI-01`;
no se mantiene la instalación de la placa como una tarea pendiente.
El reporte vigente asigna integración a Sergio Alejandro Gil Rios, modelo y
machine learning a Jeronimo Novoa Giralda, y arquitectura/flujos a Sebastion
Torres Gamboa. El [reporte](05_roles_actividades_aportes.md) desarrolla los aportes y la
[declaración IA](06_declaracion_uso_ia.md) adjunta el material disponible.

La atribución de roles, los pendientes de video y los estados de publicación
que aparecen en la matriz histórica siguiente fueron sustituidos por esta
confirmación y por la [matriz vigente](03_matriz_verificacion.md).

## Matriz académica histórica

Las filas siguientes preservan IDs y resultados originales del pipeline anterior. Archivo de video, worker único, comandos Python y escenarios Lichee que aparecen aquí no describen funciones vigentes ni amplían el alcance del daemon actual.

| ID | Requisito | Criterio de aceptación | Estado |
|---|---|---|---|
| RF-001 | Configurar fuente USB o archivo y parámetros | Entrada validada y guardada, archivos requeridos existentes, errores observables | Tests OK; cámara USB y vídeo temporal reales procesados |
| RF-002 | Cargar modelo y entregar detecciones reales | Etiquetas knife/pistol, cajas/confianza; sin cajas entrega lista vacía | Modelo real cargado e inferencia ejecutada; precisión/recall/falsos positivos sin evaluar |
| RF-003 | Procesar sin navegador | Configuración persistida inicia worker al crear servicio; contador avanza sin HTTP | Tests sin HTTP OK; servicio usuario enabled/active/running; reboot y estabilidad prolongada no probados |
| RF-004 | Compartir vídeo y estado | Un worker para múltiples consumidores; JPEG y JSON coherentes | Tests HTTP y dashboard/MJPEG reales OK; no prueba de carga multicliente |
| RF-005 | Bring-up para usuario | Desde needs_setup guardar configuración, mostrar actividad y conservarla al reiniciar | Ciclo HTTP histórico en PC; prueba con persona no experta y persistencia tras reinicio en Lichee pendientes |
| RF-006 | Factory reset y nuevo bring-up | Detener worker, defaults/configured=false, limpiar eventos, conservar modelo/vídeos y configurar otra vez | Tests unitarios/HTTP históricos en PC; ciclo físico factory reset → bring-up en Lichee pendiente |
| RF-007 | Final de vídeo y recuperación USB | EOF termina o repite según opción; cámara desconectada reintenta con backoff cancelable | EOF de vídeo y captura USB reales históricas en PC; desconexión/reconexión USB física en Lichee pendiente |
| RI-001 | Monitorear CPU/RSS/periféricos | Valores con unidades y alcance; inaccesibilidad explícita | Muestras puntuales con/sin inferencia registradas; ensayo sostenido controlado pendiente |
| RI-002 | Monitorear red y puertos | RX/TX por interfaz y sockets del proceso, sin atribuir tráfico de interfaz exclusivamente a la app | Interfaces/contadores, TCP 3001 y descriptor vídeo observados; caracterización de tráfico definido pendiente |
| RNF-001 | Limitar uso de recursos | Un fotograma compartido, FPS configurable e historial máximo 100 | Implementado; no se establecen promesas de consumo sin medición |
| RNF-002 | Defaults locales y mutaciones protegidas | Loopback inicial; credenciales para escucha externa; setup/reset solo local con token | Tests web OK; servicio prototipo loopback activo. Producto/escucha externa requiere WSGI de producción con un solo worker |
| RD-001 | Documentar procedimientos y uso de IA | Manual, declaración de IA y verificación humana por área, distinguiendo evidencia y faltantes | Declaración, aportes y resumen no literal de conversaciones disponibles; exportaciones completas de chat/referencias siguen pendientes |
| RH-001 | Prototipo físico y carcasa | Carcasa física diseñada y materializada para el prototipo | **Completado — carcasa física diseñada y materializada** por Sebastián Torres según confirmación del equipo. La inspección física y las fotografías son evidencias separadas pendientes; no se declara inspección realizada. Sergio Gil es verificador propuesto |
| RD-002 | Entregables académicos | Roles, exportaciones de chats, video y repositorio de entrega | Roles documentados; resumen conversacional y guion listos en `ai_usage.md` y `video_script.md`; exportaciones completas, grabación/enlace de video y fotos/inspección de carcasa pendientes; GitHub/main en `6968e07` según registro local |
| RF-008 | Enumerar, seleccionar y probar cámara sin guardar | Enumeración sin apertura; prueba POST local con exclusión, timeout y restauración del runtime previo, sin modificar selección persistente | Implementado; pruebas simuladas e integración HTTP; comprobación física nueva pendiente |
| RF-009 | Señal de detección visible y sonido opt-in | Clase/hora/confianza visibles; activación explícita; deduplicación y cooldown; desactivar audio sin perder visualización | Implementado; política probada con Node; audio/navegador físicos pendientes |
| RD-003 | Diagnóstico y preparación de plataforma | Doctor read-only y perfil ajustable de hilos/carga, sin instalación automática | Implementado; doctor detectó dependencia de evaluación ausente en el entorno actual |
| RV-003 | Evaluación de modelo con datos provistos | Dataset y etiquetas validados, YOLO.val local, salida JSON/CSV con métricas del framework | Implementado y probado con API simulada; dataset y evaluación real pendientes |

| CTX-17 | Comunicación SBC–microcontrolador (antecedente académico) | El antecedente académico solicitaba comunicación adicional entre SBC y microcontrolador | **No aplica — excepción autorizada por el docente.** Se preserva el antecedente; no existe subsistema objetivo ni tarea/incumplimiento pendiente |

La referencia académica CTX-06 de interfaz queda cualificada: la interfaz web está implementada, pero la modalidad física específica del enunciado (si es obligatoria para este proyecto) no se declara satisfecha y debe aclararse. La integración general es responsabilidad transversal del equipo; el mapa funcional y las asignaciones de revisión cruzada pendientes están en [contribuciones](05_roles_actividades_aportes.md). Para CTX-03 se confirma sensado implementado/comprobado por el equipo, pero la calidad del modelo con ground truth etiquetado (precisión, recall, falsos positivos) sigue sin medir.

La recomendación académica de herramientas nativas/compiladas se considera al instrumentar con stdlib y `/proc`. Python mantiene la base existente; su presencia no demuestra eficiencia. El equipo confirma pruebas en caliente en PC y Lichee, sin resultados cuantitativos o escenarios por caso atribuidos a Lichee. Se conoce la plataforma objetivo y el sistema reportado; faltan mediciones y resultados por caso. Las pruebas de ciclo de vida (desconexión/reconexión USB, factory reset → bring-up, persistencia/reinicio y estabilidad) y la evaluación con dataset etiquetado siguen **pendientes**. La integración por área comprende lógica/modelo/pipeline (Jerónimo Novoa), plataforma/dependencias/cámara/periféricos/despliegue/instrumentación (Sergio Gil) e interfaz/presentación/interacción/carcasa (Sebastián Torres); integración general del sistema es transversal. Bring-up/reset tienen responsabilidades lógicas, de plataforma e interfaz respectivas y pruebas HTTP/unitarias históricas en PC.

Estado documental consolidado: los conteos históricos 14/14, 30/30, 38/38 y 41/41 corresponden a snapshots distintos, conservados cronológicamente en la [matriz](03_matriz_verificacion.md), no a una nueva ejecución de suite en esta actualización. El test web dirigido de esta consolidación tuvo 10 casos omitidos por falta de Flask en el intérprete activo; no es un pase y no se instalaron paquetes. El equipo reporta aparte resultados iniciales de PC: 14–20 FPS (rango), RSS 410,3 MB y 20 ms de inferencia+anotación. No son métricas de Lichee ni benchmark controlado.
