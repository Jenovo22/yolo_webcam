"""Documentary snapshot for /project; browser marks cannot alter this evidence."""

SNAPSHOT_DATE = "2026-12-04"

# Source of truth: ../CONTEXTO_Y_REQUISITOS.md, docs/requirements.md and
# docs/verification_matrix.md. Update deliberately when new evidence is recorded.
REQUIREMENTS = (
    {
        "id": "CTX-01", "title": "Funcionamiento autónomo", "kind": "Objetivo académico", "state": "partial",
        "evidence": "Worker sin navegador y bring-up/reset tienen pruebas históricas PC. El equipo confirma pruebas en caliente en PC Linux y Lichee, sin escenarios individuales atribuidos.",
        "next": "Verificar reboot, estabilidad prolongada y resultados específicos Lichee; no se ejecutaron pruebas ahora.",
        "source": "docs/verification_matrix.md · REAL-07 a REAL-09; docs/requirements.md · RF-003",
        "owner": "Jerónimo Novoa (lógica); Sergio Gil (integración plataforma); integración general: equipo", "verifier": "Verificación personal por área confirmada; ejecución individual por caso no atribuida",
    },
    {
        "id": "CTX-02", "title": "Uso por personas no expertas", "kind": "Objetivo académico", "state": "partial",
        "evidence": "Dashboard y acceso HTTP implementados y probados técnicamente. No hay ensayo con usuario representativo.",
        "next": "Una persona no experta debe completar un guion de operación y reconocer estados y errores; registrar observaciones.",
        "source": "../CONTEXTO_Y_REQUISITOS.md · CTX-02; docs/verification_matrix.md · verificaciones pendientes",
        "owner": "Equipo; interfaz: Sebastián Torres", "verifier": "Verificación por área confirmada; prueba con usuario pendiente",
    },
    {
        "id": "CTX-03", "title": "Sensado de una variable física", "kind": "Mínimo académico", "state": "completed",
        "evidence": "Captura/modelo PC constan en registros históricos; el equipo confirma sensado implementado y comprobado. Cámara/modelo y características Lichee no se generalizan.",
        "next": "Evaluar escenas positivas y negativas etiquetadas; precisión, recall y falsos positivos no medidos.",
        "source": "docs/verification_matrix.md · REAL-01, REAL-02 y REAL-08; docs/requirements.md · RF-002",
        "owner": "Jerónimo Novoa (modelo/lógica); Sergio Gil (plataforma/cámara)", "verifier": "Verificación personal por área confirmada; persona por ejecución no atribuida",
    },
    {
        "id": "CTX-04", "title": "Bring-up con manual de usuario", "kind": "Mínimo académico", "state": "completed",
        "evidence": "Manual disponible; configuración HTTP real devuelve 200 y comienza a procesar cámara/modelo.",
        "next": "Ejecutar el manual desde el estado inicial con un usuario no experto y conservar los pasos y resultados.",
        "source": "docs/user_manual.md · sección 2; docs/verification_matrix.md · REAL-05 y REAL-07",
        "owner": "Jerónimo Novoa (lógica); Sergio Gil (plataforma); Sebastián Torres (interfaz)", "verifier": "Verificación personal por área confirmada; prueba con usuario pendiente",
    },
    {
        "id": "CTX-05", "title": "Factory reset y retorno al bring-up", "kind": "Mínimo académico", "state": "completed",
        "evidence": "Reset HTTP real devuelve needs_setup y configured=false. Otro bring-up dejó el servicio procesando; el reset conserva modelo y vídeos.",
        "next": "Confirmar con un usuario el ciclo completo siguiendo el manual y documentar datos afectados y resultado.",
        "source": "docs/user_manual.md · sección 4; docs/verification_matrix.md · REAL-05 y REAL-07",
        "owner": "Jerónimo Novoa (lógica); Sergio Gil (plataforma); Sebastián Torres (interfaz)", "verifier": "Verificación personal por área confirmada; prueba con usuario pendiente",
    },
    {
        "id": "CTX-06", "title": "Interfaz de usuario del dispositivo", "kind": "Mínimo académico", "state": "partial",
        "evidence": "Interfaz web implementada; presentación e interacción asignadas a Sebastián Torres. No se afirma que satisfaga una modalidad física específica del enunciado.",
        "next": "Confirmar con el docente si se exige modalidad física (pantalla/controles o alternativa indicada) y documentar el criterio.",
        "source": "../CONTEXTO_Y_REQUISITOS.md · sección 2 y CTX-06; docs/verification_matrix.md · REAL-04",
        "owner": "Sebastián Torres (interfaz); integración: equipo", "verifier": "Verificación personal por área confirmada; cualificación de modalidad física pendiente",
    },
    {
        "id": "CTX-07", "title": "Caja o carcasa prototipo", "kind": "Mínimo académico", "state": "completed",
        "evidence": "Completado — carcasa física diseñada y materializada por Sebastián Torres, según confirmación del equipo. No se declara inspección ejecutada.",
        "next": "Sergio Gil es verificador propuesto; fotografías pendientes de suministro.",
        "source": "../CONTEXTO_Y_REQUISITOS.md · CTX-07; docs/requirements.md · RH-001",
        "owner": "Sebastián Torres", "verifier": "Sergio Gil (propuesto; inspección no confirmada)",
    },
    {
        "id": "CTX-08", "title": "Instrumentación de CPU, memoria y periféricos", "kind": "Mínimo académico", "state": "partial",
        "evidence": "Monitor /proc implementado; muestras de CPU/RSS, dispositivos y descriptor de vídeo registradas. Son observaciones puntuales.",
        "next": "Definir carga, intervalo y criterios; contrastar medidas con herramientas de inspección y registrar responsables y evidencia.",
        "source": "docs/verification_matrix.md · REAL-06 a REAL-08; docs/requirements.md · RI-001",
        "owner": "Sergio Gil (instrumentación/plataforma); Jerónimo Novoa (integración lógica)", "verifier": "Verificación personal por área confirmada; cobertura completa pendiente",
    },
    {
        "id": "CTX-09", "title": "Uso del canal de red", "kind": "Mínimo si se usa red", "state": "partial",
        "evidence": "Contadores RX/TX por interfaz y TCP local 3001 observados. El tráfico de interfaz incluye otras aplicaciones.",
        "next": "Medir entrada/salida y puertos durante una sesión con condiciones definidas; no atribuir todo el tráfico al servicio.",
        "source": "docs/verification_matrix.md · REAL-07 y REAL-08; docs/requirements.md · RI-002",
        "owner": "Sergio Gil (plataforma/instrumentación)", "verifier": "Verificación personal por área confirmada; caracterización definida pendiente",
    },
    {
        "id": "CTX-10", "title": "Temática y equipo de hasta cuatro personas", "kind": "Condición académica", "state": "completed",
        "evidence": "Equipo confirmado de tres personas (dentro del máximo de cuatro) y temática visual knife/pistol.",
        "next": "Sin pendiente de composición; criterios de evaluación del modelo siguen en la matriz.",
        "source": "../CONTEXTO_Y_REQUISITOS.md · CTX-10 y sección 7",
        "owner": "Jerónimo Novoa; equipo de tres integrantes", "verifier": "Composición confirmada por el equipo",
    },
    {
        "id": "CTX-11", "title": "Descripción y análisis de requerimientos", "kind": "Entregable", "state": "documented",
        "evidence": "Descripción, arquitectura y catálogo de requisitos existen y distinguen implementación, pruebas y pendientes.",
        "next": "El equipo debe revisar y confirmar su correspondencia con el prototipo final; no hay aprobación humana registrada.",
        "source": "docs/system_description.md; docs/architecture.md; docs/requirements.md",
        "owner": "Equipo", "verifier": "Verificación personal por área confirmada; no es aprobación cruzada",
    },
    {
        "id": "CTX-12", "title": "Matriz con pruebas unitarias e integración", "kind": "Entregable", "state": "completed",
        "evidence": "Matriz conserva snapshots históricos 14/14, 30/30, 38/38, 41/41 y 15 aserciones Node, más resultados REAL y reportes de equipo separados.",
        "next": "Completar evidencias por escenario/plataforma; esta actualización no rerun de suite.",
        "source": "docs/verification_matrix.md; ../CONTEXTO_Y_REQUISITOS.md · CTX-12",
        "owner": "Equipo; responsable funcional según área", "verifier": "Verificación personal por área confirmada; persona por caso no atribuida",
    },
    {
        "id": "CTX-13", "title": "Repositorio GitHub con el código", "kind": "Entregable", "state": "completed",
        "evidence": "Historial del repositorio registra GitHub y main en 8a4904b como línea base de esta consolidación; no se hizo operación remota ahora.",
        "next": "Mantener la versión de entrega alineada; no se publica ningún cambio en esta tarea.",
        "source": "../CONTEXTO_Y_REQUISITOS.md · CTX-13; docs/requirements.md · RD-002",
        "owner": "Equipo", "verifier": "Versión main confirmada por antecedente del repositorio; sin consulta remota actual",
    },
    {
        "id": "CTX-14", "title": "Roles, actividades y aportes del equipo", "kind": "Entregable", "state": "completed",
        "evidence": "Tres personas, responsabilidades y verificación personal por área documentadas según confirmación del equipo.",
        "next": "Asignaciones de revisión cruzada permanecen pendientes de ejecución; no se inventan fechas/commits.",
        "source": "docs/team_contributions.md; ../CONTEXTO_Y_REQUISITOS.md · CTX-14",
        "owner": "Equipo", "verifier": "Verificación personal por área confirmada; revisiones cruzadas asignadas, no ejecutadas",
    },
    {
        "id": "CTX-15", "title": "Declaración de IA y resultados de chats", "kind": "Entregable", "state": "partial",
        "evidence": "Declaración y verificación humana por área completadas según confirmación del equipo; faltan exportaciones completas y referencias adjuntas.",
        "next": "Adjuntar solo exportaciones reales disponibles; no se crean transcripciones ficticias.",
        "source": "docs/ai_usage.md; ../CONTEXTO_Y_REQUISITOS.md · CTX-15",
        "owner": "Equipo", "verifier": "Revisión humana propia por área confirmada; cruce no ejecutado",
    },
    {
        "id": "CTX-16", "title": "Video explicativo del funcionamiento", "kind": "Entregable", "state": "in_progress",
        "evidence": "En elaboración — pendiente de publicación e incorporación del enlace.",
        "next": "Pendiente de publicación e incorporación del enlace.",
        "source": "../CONTEXTO_Y_REQUISITOS.md · CTX-16; docs/requirements.md · RD-002",
        "owner": "Equipo", "verifier": "Pendiente de evidencia publicada",
    },
    {
        "id": "CTX-17", "title": "Comunicación SBC–microcontrolador (antecedente académico) — No aplica — excepción autorizada por el docente", "kind": "Antecedente / excepción autorizada", "state": "not_applicable",
        "evidence": "El antecedente requería comunicación adicional; el docente autorizó explícitamente su excepción. No es un pendiente ni una no conformidad.",
        "next": "Ninguno: no se implementa ni planifica subsistema de comunicación SBC–microcontrolador.",
        "source": "docs/requirements.md · CTX-17; confirmación del equipo/usuario",
        "owner": "No aplica", "verifier": "Excepción docente confirmada",
    },
)

STATES = (
    {"key": "documented", "label": "Documentado", "description": "Artefactos registrados; verificación o aprobación se evalúa por elemento."},
    {"key": "completed", "label": "Completado", "description": "Entregable o actividad completados según la procedencia indicada."},
    {"key": "not_applicable", "label": "No aplica", "description": "Excepción autorizada; no representa un pendiente."},
    {"key": "in_progress", "label": "En elaboración", "description": "Entregable en curso; publicación o incorporación todavía pendiente."},
    {"key": "partial", "label": "Evidencia parcial", "description": "Hay implementación o pruebas; faltan criterios o evidencias."},
    {"key": "pending", "label": "Pendiente", "description": "Falta el entregable o evidencia para acreditarlo."},
)

TECHNICAL_CHECKS = (
    ("Recuperación USB física", "El backoff está implementado y probado con fuentes controladas; falta cortar y reconectar la cámara real."),
    ("Reinicio del equipo", "El servicio de usuario está habilitado y activo. No se ha probado persistencia tras reboot ni arranque previo al login."),
    ("Estabilidad y recursos", "La matriz propone dos horas de ensayo; esa duración pertenece al plan de prueba, no al enunciado académico. Faltan carga e intervalos controlados."),
    ("Plataformas", "El equipo confirma desarrollo inicial en PC Linux y adaptación/comprobación en caliente en Lichee. Modelo/CPU/RAM/OS/características eléctricas y resultados por caso de Lichee no constan; hoy no hay hardware conectado."),
    ("Mediciones PC reportadas", "Equipo reporta inicialmente 14–20 FPS (rango, no promedio), RSS 410,3 MB (unidad tal como fue reportada) y 20 ms inferencia+anotación (no extremo a extremo); sin duración/carga informadas."),
    ("Carcasa", "Diseño y materialización física completados por Sebastián Torres, según el equipo. Sergio Gil es verificador propuesto; inspección no confirmada y fotos pendientes."),
    ("Comunicación adicional", "No aplica — excepción autorizada por el docente; no es un requisito pendiente."),
    ("Servidor de producción", "Werkzeug sirve el prototipo local. Antes de producto o exposición externa, sustituirlo por WSGI de producción con un solo worker y revisar transporte/exposición."),
)


OPERATOR_GUIDE = (
    ("Abrir la aplicación", "Abra http://127.0.0.1:3001 en el navegador del mismo equipo y pulse la pestaña «Cámara». Si la página ya responde, no lance otra instancia. Si no abre, solicite al administrador comprobar el servicio. En una instalación con otro puerto use la dirección indicada por él."),
    ("Abrir la selección de fuente", "Despliegue «Configuración y mantenimiento» y elija «Cámara USB». La opción de archivo de vídeo no está implementada en el daemon C++; al seleccionarla, el servidor devuelve HTTP 422. Si ya aparece «Procesando» y solo desea observar, puede ir directamente al paso 7."),
    ("Elegir USB", "Conecte la cámara, pulse «Actualizar cámaras» y elija su nombre en «Cámaras USB enumeradas»; revise «Índice o ruta local». `/dev/videoN` puede cambiar al reconectar o reiniciar: actualice la lista y vuelva a identificar el dispositivo por su nombre. Enumerar cámaras consulta sysfs y no abre dispositivos."),
    ("Probar la cámara sin guardar", "Pulse «Probar cámara sin guardar» y espere nombre, estado y resolución efectiva. La prueba pausa temporalmente el procesamiento e intenta restaurar la configuración anterior; no guarda la cámara elegida. Si falla, revise la solución de problemas antes de guardar."),
    ("Confirmar modelo y opciones", "Para detectar ambas clases use el preset **YOLOv8 · cuchillos y pistolas · 320×256**: selecciona `models/best_map_ncnn_320x256`, un export ncnn FP32 con `model.ncnn.param`, `model.ncnn.bin` y manifest. No indique `best.pt` al daemon. FastestV2 COCO incluye knife, pero no pistol; lea la advertencia antes de seleccionarlo. En «Video mostrado», elija cámara continua con seguimiento o solo fotogramas analizados. «Dibujar cajas» controla la superposición y conserva detecciones, alertas e historial cuando se desactiva. Mantenga entrada 320 y tres hilos como punto de partida en Raspberry Pi 4; medir recursos y precisión antes de aumentar a 640. No hay un artefacto INT8 calibrado en el repositorio."),
    ("Guardar y comenzar", "Pulse «Guardar e iniciar». Espere «Iniciando» y después «Procesando»; el guardado no garantiza que la cámara o el modelo hayan cargado. Si aparece «Error» o «Reconectando cámara», lea el mensaje y siga la solución de problemas."),
    ("Comprobar que está funcionando", "Compruebe que el video y la hora de «Último fotograma» se actualizan. Los FPS de cámara, video e inferencia son métricas separadas. Con video continuo, la cámara avanza mientras YOLO procesa el frame más reciente; TRACK indica una caja estimada entre inferencias mediante clase, IoU y velocidad, que puede desviarse con movimiento brusco u oclusiones. Con solo fotogramas analizados, cada imagen corresponde al resultado de YOLO y la frecuencia depende del tiempo de inferencia. En el video continuo con seguimiento, el retardo inicial es 1.500 ms y se puede ajustar entre 0 y 3.000 ms; el buffer tiene un límite de 32 MiB, así que una fuente grande puede acortar el retardo efectivo. La salida del dashboard parte de un máximo de 15 FPS, independiente de captura e inferencia. `/status.stream` informa el modo y si se dibujan cajas; `metrics.video_encode_errors` cuenta fallos de codificación. «Sin detecciones» significa que el modelo no produjo cajas en ese resultado, no que haya fallado la cámara ni que se garantice ausencia de objetos."),
    ("Activar o desactivar audio", "Espere que se habilite «Activar sonido» y púlselo expresamente. Revise volumen del equipo y permisos del sitio. «Desactivar sonido» lo silencia sin ocultar señales visuales. El tono puede sonar ante una detección actual reciente al activarlo; después se deduplican cambios de clase y hay un máximo de un tono cada 15 segundos. No se repite por cada fotograma ni se reproduce todo el historial."),
    ("Cambiar de cámara", "Vuelva a «Configuración y mantenimiento», actualice la lista y pruebe la nueva cámara sin guardar. Pulse «Guardar e iniciar» para aplicar el cambio. La prueba sola no cambia la selección guardada; el procesamiento anterior se reemplaza al guardar."),
    ("Volver a configuración inicial", "Pulse «Restablecer configuración» dentro de «Configuración y mantenimiento» y confirme el diálogo. Espere «Configuración inicial». Se detiene el procesamiento y se limpian configuración e historial; el modelo y los vídeos se conservan. Para volver a operar repita los pasos 2 a 8."),
)

OPERATOR_STATES = (
    ("Configuración inicial", "Falta guardar una fuente; siga los pasos 2 a 6."),
    ("Iniciando", "El modelo y la fuente están preparando el procesamiento; espere o lea el error si aparece."),
    ("Procesando", "La fuente entrega datos al worker. Confirme además hora y contador recientes."),
    ("Probando cámara", "La prueba temporal tiene el acceso a cámara; espere el resultado y la reanudación."),
    ("Reconectando cámara", "No llegan fotogramas; se reintenta automáticamente. Revise cable, dispositivo, permisos y otras aplicaciones."),
    ("Vídeo finalizado", "El archivo llegó al final. Active repetición y guarde, o guarde de nuevo para iniciarlo otra vez."),
    ("Error", "Lea el mensaje. Puede fallar fuente, modelo o procesamiento; corrija el dato y guarde de nuevo."),
    ("Detenido / Sin conexión", "No hay actividad o el navegador no puede confirmar el estado. Actualice la página; si persiste solicite revisar el servicio."),
)

OPERATOR_HELP = (
    ("No se pudo abrir la fuente", "Pulse «Actualizar cámaras», identifique de nuevo el nombre y seleccione su ruta actual: el número /dev/videoN puede haber cambiado. Cierre otras aplicaciones que usen esa cámara y compruebe conexión USB. Un mismo nombre puede tener varios nodos y alguno no entregar vídeo; pruebe otra entrada del mismo dispositivo. Si persiste, pida al administrador comprobar permisos. Use «Probar cámara sin guardar» y solo después «Guardar e iniciar»; no haga reset como primer diagnóstico."),
    ("Vídeo ausente o desactualizado", "Revise estado y hora del último fotograma. Si la fuente es un archivo, confirme que existe en el equipo del servicio. Si finalizó, guarde de nuevo o habilite repetición. Para USB revise conexión, selección y prueba; si persiste copie el mensaje de error para el administrador."),
    ("Modelo inexistente o error de carga", "Confirme con el administrador el archivo local del modelo, permisos y compatibilidad del entorno. No descargue ni sustituya pesos por un archivo desconocido."),
    ("No suena", "Pulse «Activar sonido» después de abrir Cámara, compruebe volumen/permisos y el indicador del canal de alertas. El audio puede ser bloqueado o suspendido por el navegador; volver de Proyecto exige activarlo otra vez. El mismo conjunto de clases sostenido no produce otro tono por cada fotograma, y los tonos están separados por al menos 15 segundos."),
    ("No hay cajas, o una caja parece incorrecta", "Observe imagen, confianza y escena; las predicciones pueden omitir objetos o confundirlos. No interprete la confianza como precisión validada ni reduzca umbrales al azar. El equipo debe evaluar con datos etiquetados; no se promete detección perfecta ni latencia cero."),
    ("La prueba no restauró la imagen", "Compruebe el estado del worker: reanudar puede volver a cargar el modelo. Si el error dice que no se pudo detener la fuente, no abra otro proceso contra la misma cámara; solicite al administrador revisar el servicio. No se puede garantizar recuperación de un controlador nativo bloqueado."),
)


def snapshot():
    return {
        "date": SNAPSHOT_DATE,
        "requirements": REQUIREMENTS,
        "states": [{**state, "count": sum(item["state"] == state["key"] for item in REQUIREMENTS)} for state in STATES],
        "state_labels": {state["key"]: state["label"] for state in STATES},
        "technical_checks": TECHNICAL_CHECKS,
        "operator_guide": OPERATOR_GUIDE,
        "operator_states": OPERATOR_STATES,
        "operator_help": OPERATOR_HELP,
    }
