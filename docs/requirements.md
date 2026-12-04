# Requisitos de esta implementación

Alcance: PC Linux, fuente USB/archivo local, modelo confiable `knife`/`pistol`, seguimiento web. «Implementado» significa presente en código; ver [matriz de evidencia](verification_matrix.md) antes de atribuir validación física o precisión.

| ID | Requisito | Criterio de aceptación | Estado |
|---|---|---|---|
| RF-001 | Configurar fuente USB o archivo y parámetros | Entrada validada y guardada, archivos requeridos existentes, errores observables | Tests OK; cámara USB y vídeo temporal reales procesados |
| RF-002 | Cargar modelo y entregar detecciones reales | Etiquetas knife/pistol, cajas/confianza; sin cajas entrega lista vacía | Modelo real cargado e inferencia ejecutada; precisión/recall/falsos positivos sin evaluar |
| RF-003 | Procesar sin navegador | Configuración persistida inicia worker al crear servicio; contador avanza sin HTTP | Tests sin HTTP OK; servicio usuario enabled/active/running; reboot y estabilidad prolongada no probados |
| RF-004 | Compartir vídeo y estado | Un worker para múltiples consumidores; JPEG y JSON coherentes | Tests HTTP y dashboard/MJPEG reales OK; no prueba de carga multicliente |
| RF-005 | Bring-up para usuario | Desde needs_setup guardar configuración, mostrar actividad y conservarla al reiniciar | Configuración HTTP real 200 y cámara/modelo running; usabilidad y reinicio físico pendientes |
| RF-006 | Factory reset y nuevo bring-up | Detener worker, defaults/configured=false, limpiar eventos, conservar modelo/vídeos y configurar otra vez | Tests de ciclo OK; reset HTTP real vuelve a needs_setup; nuevo bring-up de servicio completado; usuario pendiente |
| RF-007 | Final de vídeo y recuperación USB | EOF termina o repite según opción; cámara desconectada reintenta con backoff cancelable | EOF de vídeo y captura USB reales OK; corte/reconexión física USB pendiente |
| RI-001 | Monitorear CPU/RSS/periféricos | Valores con unidades y alcance; inaccesibilidad explícita | Muestras puntuales con/sin inferencia registradas; ensayo sostenido controlado pendiente |
| RI-002 | Monitorear red y puertos | RX/TX por interfaz y sockets del proceso, sin atribuir tráfico de interfaz exclusivamente a la app | Interfaces/contadores, TCP 3001 y descriptor vídeo observados; caracterización de tráfico definido pendiente |
| RNF-001 | Limitar uso de recursos | Un fotograma compartido, FPS configurable e historial máximo 100 | Implementado; no se establecen promesas de consumo sin medición |
| RNF-002 | Defaults locales y mutaciones protegidas | Loopback inicial; credenciales para escucha externa; setup/reset solo local con token | Tests web OK; servicio prototipo loopback activo. Producto/escucha externa requiere WSGI de producción con un solo worker |
| RD-001 | Documentar procedimientos y uso de IA | Manual y registro de verificación sin resultados inventados | Documentado; aprobación humana pendiente |
| RH-001 | Prototipo físico y carcasa | Hardware identificado y carcasa inspeccionada en prueba real | Pendiente, sin sustitución por software |
| RD-002 | Entregables académicos restantes | Roles, chats completos, video y repo de entrega verificados | Pendiente |
| RF-008 | Enumerar, seleccionar y probar cámara sin guardar | Enumeración sin apertura; prueba POST local con exclusión, timeout y restauración del runtime previo, sin modificar selección persistente | Implementado; pruebas simuladas e integración HTTP; comprobación física nueva pendiente |
| RF-009 | Señal de detección visible y sonido opt-in | Clase/hora/confianza visibles; activación explícita; deduplicación y cooldown; desactivar audio sin perder visualización | Implementado; política probada con Node; audio/navegador físicos pendientes |
| RD-003 | Diagnóstico y preparación de plataforma | Doctor read-only y perfil ajustable de hilos/carga, sin instalación automática | Implementado; doctor detectó dependencia de evaluación ausente en el entorno actual |
| RV-003 | Evaluación de modelo con datos provistos | Dataset y etiquetas validados, YOLO.val local, salida JSON/CSV con métricas del framework | Implementado y probado con API simulada; dataset y evaluación real pendientes |

La recomendación académica de herramientas nativas/compiladas se considera al instrumentar con stdlib y `/proc`. Python mantiene la base existente; su presencia no demuestra eficiencia. Para SBC, compatibilidad y mediciones preceden cualquier compromiso de rendimiento.

Estado actualizado el 2026-12-04: 14/14 tests OK, cero omisiones. La [matriz](verification_matrix.md) conserva las mediciones reales y sus límites. La instancia de usuario activa es un prototipo; la plantilla del repo sigue siendo ejemplo. No se afirma reboot probado ni servicio de producto validado.
