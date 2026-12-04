"""Documentary snapshot for /project; browser marks cannot alter this evidence."""

SNAPSHOT_DATE = "2026-12-04"

# Source of truth: ../CONTEXTO_Y_REQUISITOS.md, docs/requirements.md and
# docs/verification_matrix.md. Update deliberately when new evidence is recorded.
REQUIREMENTS = (
    {
        "id": "CTX-01", "title": "Funcionamiento autónomo", "kind": "Objetivo académico", "state": "partial",
        "evidence": "Worker sin navegador probado; servicio de usuario habilitado y activo, con cámara procesando en PC Linux.",
        "next": "Verificar el comportamiento después de reiniciar el equipo y acordar condiciones de operación estable.",
        "source": "docs/verification_matrix.md · REAL-07 a REAL-09; docs/requirements.md · RF-003",
    },
    {
        "id": "CTX-02", "title": "Uso por personas no expertas", "kind": "Objetivo académico", "state": "partial",
        "evidence": "Dashboard y acceso HTTP implementados y probados técnicamente. No hay ensayo con usuario representativo.",
        "next": "Una persona no experta debe completar un guion de operación y reconocer estados y errores; registrar observaciones.",
        "source": "../CONTEXTO_Y_REQUISITOS.md · CTX-02; docs/verification_matrix.md · verificaciones pendientes",
    },
    {
        "id": "CTX-03", "title": "Sensado de una variable física", "kind": "Mínimo académico", "state": "partial",
        "evidence": "Captura USB y modelo con etiquetas knife/pistol ejecutados. Imagen negra sin cajas; evento knife de confianza 0,5115 sin ground truth, que no acredita un acierto.",
        "next": "Confirmar la aceptación del sensado visual y evaluar escenas positivas y negativas etiquetadas. Precisión, recall y falsos positivos no están medidos.",
        "source": "docs/verification_matrix.md · REAL-01, REAL-02 y REAL-08; docs/requirements.md · RF-002",
    },
    {
        "id": "CTX-04", "title": "Bring-up con manual de usuario", "kind": "Mínimo académico", "state": "partial",
        "evidence": "Manual disponible; configuración HTTP real devuelve 200 y comienza a procesar cámara/modelo.",
        "next": "Ejecutar el manual desde el estado inicial con un usuario no experto y conservar los pasos y resultados.",
        "source": "docs/user_manual.md · sección 2; docs/verification_matrix.md · REAL-05 y REAL-07",
    },
    {
        "id": "CTX-05", "title": "Factory reset y retorno al bring-up", "kind": "Mínimo académico", "state": "partial",
        "evidence": "Reset HTTP real devuelve needs_setup y configured=false. Otro bring-up dejó el servicio procesando; el reset conserva modelo y vídeos.",
        "next": "Confirmar con un usuario el ciclo completo siguiendo el manual y documentar datos afectados y resultado.",
        "source": "docs/user_manual.md · sección 4; docs/verification_matrix.md · REAL-05 y REAL-07",
    },
    {
        "id": "CTX-06", "title": "Interfaz de usuario del dispositivo", "kind": "Mínimo académico", "state": "partial",
        "evidence": "Dashboard web, JSON y MJPEG probados. No se ha demostrado la alternativa física completa del enunciado.",
        "next": "Confirmar pantalla/pantalla táctil/botones, o LEDs con seguimiento web, y aportar evidencia de la alternativa elegida.",
        "source": "../CONTEXTO_Y_REQUISITOS.md · sección 2 y CTX-06; docs/verification_matrix.md · REAL-04",
    },
    {
        "id": "CTX-07", "title": "Caja o carcasa prototipo", "kind": "Mínimo académico", "state": "pending",
        "evidence": "No hay evidencia física de carcasa aportada.",
        "next": "Construir o identificar el prototipo; registrar material, montaje, acceso de operación y fotografías.",
        "source": "../CONTEXTO_Y_REQUISITOS.md · CTX-07; docs/requirements.md · RH-001",
    },
    {
        "id": "CTX-08", "title": "Instrumentación de CPU, memoria y periféricos", "kind": "Mínimo académico", "state": "partial",
        "evidence": "Monitor /proc implementado; muestras de CPU/RSS, dispositivos y descriptor de vídeo registradas. Son observaciones puntuales.",
        "next": "Definir carga, intervalo y criterios; contrastar medidas con herramientas de inspección y registrar responsables y evidencia.",
        "source": "docs/verification_matrix.md · REAL-06 a REAL-08; docs/requirements.md · RI-001",
    },
    {
        "id": "CTX-09", "title": "Uso del canal de red", "kind": "Mínimo si se usa red", "state": "partial",
        "evidence": "Contadores RX/TX por interfaz y TCP local 3001 observados. El tráfico de interfaz incluye otras aplicaciones.",
        "next": "Medir entrada/salida y puertos durante una sesión con condiciones definidas; no atribuir todo el tráfico al servicio.",
        "source": "docs/verification_matrix.md · REAL-07 y REAL-08; docs/requirements.md · RI-002",
    },
    {
        "id": "CTX-10", "title": "Temática y equipo de hasta cuatro personas", "kind": "Condición académica", "state": "partial",
        "evidence": "La implementación aborda detección visual knife/pistol. Integrantes y cantidad confirmada no están registrados.",
        "next": "Confirmar el equipo (máximo cuatro personas) y acordar temática y criterios de aceptación.",
        "source": "../CONTEXTO_Y_REQUISITOS.md · CTX-10 y sección 7",
    },
    {
        "id": "CTX-11", "title": "Descripción y análisis de requerimientos", "kind": "Entregable", "state": "documented",
        "evidence": "Descripción, arquitectura y catálogo de requisitos existen y distinguen implementación, pruebas y pendientes.",
        "next": "El equipo debe revisar y confirmar su correspondencia con el prototipo final; no hay aprobación humana registrada.",
        "source": "docs/system_description.md; docs/architecture.md; docs/requirements.md",
    },
    {
        "id": "CTX-12", "title": "Matriz con pruebas unitarias e integración", "kind": "Entregable", "state": "partial",
        "evidence": "Matriz disponible: 14/14 tests OK y pruebas reales de cámara, vídeo, HTTP, bring-up/reset y cierre; faltan escenarios y personas responsables.",
        "next": "Asignar persona implementadora y verificadora por funcionalidad; completar pruebas faltantes, herramientas y evidencias.",
        "source": "docs/verification_matrix.md; ../CONTEXTO_Y_REQUISITOS.md · CTX-12",
    },
    {
        "id": "CTX-13", "title": "Repositorio GitHub con el código", "kind": "Entregable", "state": "pending",
        "evidence": "Hay repositorio local. Destino remoto y versión de entrega no se han verificado en esta ejecución.",
        "next": "Identificar el repositorio de entrega y verificar que contiene la versión correspondiente al sistema demostrado.",
        "source": "../CONTEXTO_Y_REQUISITOS.md · CTX-13; docs/requirements.md · RD-002",
    },
    {
        "id": "CTX-14", "title": "Roles, actividades y aportes del equipo", "kind": "Entregable", "state": "pending",
        "evidence": "Existe una plantilla; no hay nombres, roles ni aportes personales confirmados.",
        "next": "Cada integrante debe registrar y confirmar su rol, actividades y aportes con evidencia rastreable.",
        "source": "docs/team_contributions.md; ../CONTEXTO_Y_REQUISITOS.md · CTX-14",
    },
    {
        "id": "CTX-15", "title": "Declaración de IA y resultados de chats", "kind": "Entregable", "state": "partial",
        "evidence": "Hay registro de herramientas, propósitos y verificaciones. No están adjuntas las exportaciones completas de chats ni revisión humana.",
        "next": "Adjuntar los chats disponibles y vincular resultados, comprobaciones y correcciones realizadas por el equipo.",
        "source": "docs/ai_usage.md; ../CONTEXTO_Y_REQUISITOS.md · CTX-15",
    },
    {
        "id": "CTX-16", "title": "Video explicativo del funcionamiento", "kind": "Entregable", "state": "pending",
        "evidence": "No se ha aportado un video final o enlace verificable de entrega.",
        "next": "Grabar el funcionamiento, la interacción y los procedimientos demostrados; identificar la versión del sistema y el enlace de entrega.",
        "source": "../CONTEXTO_Y_REQUISITOS.md · CTX-16; docs/requirements.md · RD-002",
    },
)

STATES = (
    {"key": "documented", "label": "Documentado", "description": "Artefactos existentes; revisión humana pendiente."},
    {"key": "partial", "label": "Evidencia parcial", "description": "Hay implementación o pruebas; faltan criterios o evidencias."},
    {"key": "pending", "label": "Pendiente", "description": "Falta el entregable o evidencia para acreditarlo."},
)

TECHNICAL_CHECKS = (
    ("Recuperación USB física", "El backoff está implementado y probado con fuentes controladas; falta cortar y reconectar la cámara real."),
    ("Reinicio del equipo", "El servicio de usuario está habilitado y activo. No se ha probado persistencia tras reboot ni arranque previo al login."),
    ("Estabilidad y recursos", "La matriz propone dos horas de ensayo; esa duración pertenece al plan de prueba, no al enunciado académico. Faltan carga e intervalos controlados."),
    ("Opción SBC", "PC Linux funciona; Raspberry Pi/Lichee requieren validación propia de plataforma y rendimiento. La SBC es una opción posterior del prototipo."),
    ("Servidor de producción", "Werkzeug sirve el prototipo local. Antes de producto o exposición externa, sustituirlo por WSGI de producción con un solo worker y revisar transporte/exposición."),
)


OPERATOR_GUIDE = (
    ("Abrir la aplicación", "Abra http://127.0.0.1:3001 en el navegador del mismo equipo y pulse la pestaña «Cámara». Si la página ya responde, no lance otra instancia. Si no abre, solicite al administrador comprobar el servicio. En una instalación con otro puerto use la dirección indicada por él."),
    ("Abrir la selección de fuente", "Despliegue «Configuración y mantenimiento». En «Tipo de fuente» elija «Cámara USB» o «Archivo de vídeo local». Si ya aparece «Procesando» y solo desea observar, puede ir directamente al paso 7."),
    ("Elegir USB o vídeo", "Para USB, conecte la cámara, pulse «Actualizar cámaras» y elija su nombre en «Cámaras USB enumeradas»; revise «Índice o ruta local». /dev/videoN puede cambiar al reconectar o reiniciar: actualice la lista y vuelva a identificar el dispositivo por su nombre. Para vídeo, escriba la ruta de un archivo existente en el equipo que ejecuta la aplicación, no en otro ordenador."),
    ("Probar la cámara sin guardar", "Solo para USB, pulse «Probar cámara sin guardar» y espere nombre, estado y resolución efectiva. La prueba pausa temporalmente el procesamiento e intenta restaurar la configuración anterior; no guarda la cámara elegida. Si falla, revise la solución de problemas antes de guardar. Para archivo de vídeo omita esta prueba."),
    ("Confirmar modelo y opciones", "Revise «Archivo local del modelo»: normalmente ya muestra el modelo best.pt preparado por el equipo. Mantenga los demás valores inicialmente; no elija un archivo desconocido. Para vídeo puede activar «Repetir vídeo al finalizar». Si falta el modelo, solicite al administrador corregir su ubicación."),
    ("Guardar y comenzar", "Pulse «Guardar e iniciar». Espere «Iniciando» y después «Procesando»; el guardado no garantiza que la cámara o el modelo hayan cargado. Si aparece «Error» o «Reconectando cámara», lea el mensaje y siga la solución de problemas."),
    ("Comprobar que está funcionando", "Compruebe que el vídeo y la hora de «Último fotograma» se actualizan y que «Fotogramas procesados» aumenta. Revise «Detecciones actuales» y «Historial de eventos». «Sin detecciones» significa que el modelo no produjo cajas en ese resultado, no que haya fallado la cámara ni que se garantice ausencia de objetos."),
    ("Activar o desactivar audio", "Espere que se habilite «Activar sonido» y púlselo expresamente. Revise volumen del equipo y permisos del sitio. «Desactivar sonido» lo silencia sin ocultar señales visuales. El tono puede sonar ante una detección actual reciente al activarlo; después se deduplican cambios de clase y hay un máximo de un tono cada 15 segundos. No se repite por cada fotograma ni se reproduce todo el historial."),
    ("Cambiar de cámara o de archivo", "Vuelva a «Configuración y mantenimiento», seleccione la nueva fuente y, si es USB, actualice la lista y pruebe sin guardar. Pulse «Guardar e iniciar» para aplicar el cambio. La prueba sola no cambia la selección guardada; el procesamiento anterior se reemplaza al guardar."),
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
