# Plan de portabilidad multiplataforma

Estado: propuesta de planificación, 2026-12-29.

Progreso: primera separación del selector de carpetas implementada y validada
en Linux. Linux conserva el portal y Qt DBus por defecto, mientras
Windows/macOS compilan con el selector nativo de Qt y sin la integración
portal. `MAQ_USE_XDG_DESKTOP_PORTAL=OFF` permite compilar y probar también la
variante nativa en Linux. `Theme` ahora es común y neutral; la lectura de
`colors.toml` de Omarchy y el redondeo de Hyprland viven en un adaptador Linux
separado.

Fase 2 en curso: los atajos QML, el filtro del numpad y los botones de
transporte ya envían identificadores de comando estables al mismo dispatcher.
La reasignación/configuración de teclas queda pendiente; primero se valida la
paridad funcional con los bindings actuales.

Despliegue (estado actual): el workflow `Desktop builds` compila y ejecuta la
suite en runners Linux/Windows/macOS. Windows genera un ZIP con Qt runtime +
`ffmpeg`/`ffprobe`; macOS genera un `.app`/`.dmg` con Qt runtime +
`ffmpeg`/`ffprobe` en `Contents/Resources/bin`; Linux genera un tarball staged
y un AppImage (con Qt y `ffmpeg`/`ffprobe` incluidos). Los tres jobs verifican
contenido del bundle antes de subirlo como artifact. Los bundles no se publican
como release por ese workflow; la firma/notarización (Windows/macOS) y la
prueba manual en instalaciones limpias siguen pendientes. Los binarios FFmpeg
incluidos se construyen desde FFmpeg 9.1 (fuente verificada por SHA-256),
configuración LGPL (sin GPL/nonfree/autodetect), y los bundles incluyen
licencias, fuente/configuración y script de build.

## Objetivo

Preparar una beta básica de `maq-local-music` para Windows, macOS y Linux que
comparta el reproductor y su navegación mediante teclado. Skins y plugins no
forman parte de la beta. La arquitectura evitará acoplamientos que impidan
incorporarlos más adelante, sin implementar ahora sus formatos, APIs ni
sistemas de carga. Las integraciones con el sistema operativo se implementan
mediante adaptadores; no se promete que los diálogos, instalación, permisos o
apariencia nativa sean idénticos.

## Decisiones de dirección

- Mantener C++17, Qt 6 y Qt Quick/QML. La interfaz y el backend ya son Qt y
  Qt Multimedia es la ruta natural para llevar el reproductor a los tres SO;
  reescribirlo en Tauri no aporta una ventaja suficiente para justificar el
  costo y riesgo.
- Tomar de `maq-cinema-screenwriter` la separación explícita entre frontend y
  backend/plataforma, una API común entre ambos, documentación viva y builds
  independientes por plataforma. No copiar su stack: usa Tauri/React/Rust.
- Tratar la paridad como igualdad de funciones y comandos comunes; permitir
  diferencias justificadas en integración nativa y distribución.
- La integración Omarchy seguirá siendo opcional, no un requisito de arranque.
  La beta mantiene un tema neutral común, sin ofrecer skins instalables.
- Skins y plugins quedan fuera del alcance de la beta. El código de UI debe
  consumir comandos y valores de tema de forma ordenada, para que esas
  capacidades puedan añadirse después; no se construirá anticipadamente un
  framework, formato ni loader de extensiones.

## Inventario actual

### Buenas bases existentes

- `AudioEngine` separa la lógica del backend del motor de audio.
- `FilePicker` separa la selección de carpetas y ya tiene un fake para pruebas.
- `QStandardPaths` se usa para datos de aplicación y carpeta de música.
- C++/Qt Quick/QML es una base con disponibilidad en Windows, macOS y Linux.

### Bloqueos y riesgos a resolver

- `PortalFilePicker` depende de D-Bus y del portal de escritorio, y se crea
  como selector de producción por defecto.
- CMake requiere Qt DBus para integrar el portal en Linux; Windows/macOS no
  compilan esa integración. El instalador, desktop entry y workflows de
  publicación actuales son Linux/Arch.
- El adaptador Linux de Omarchy/Hyprland sigue siendo específico de ese
  escritorio; las demás plataformas conservan la paleta neutral integrada.
- Los bundles Qt de Windows/macOS se preparan en CI, pero todavía no son
  descargas beta publicadas ni incluyen las herramientas externas de metadatos.
- El escaneo y las carátulas dependen opcionalmente de `ffprobe`/`ffmpeg`.
  La búsqueda en `PATH`, el aviso visible y el fallback sin `ffprobe` ya están
  implementados; falta probar ausencia real en los tres SO y decidir si se
  distribuyen empaquetados.
- Qt Multimedia delega codecs y salida de audio al backend del SO; formatos,
  dispositivos, seek y visualizador necesitan pruebas reales en cada sistema.
- Los atajos numéricos y caracteres como `º` dependen de distribución y
  hardware de teclado; hay que conservar comandos estables y permitir bindings
  adecuados a cada distribución.
- `maq-cinema-screenwriter` sirve como referencia de arquitectura y
  documentación; su workflow consultado compila Linux, así que no demuestra por
  sí mismo builds funcionales en Windows o macOS.

## Fases

### 0. Fijar alcance y matriz de aceptación

- Mantener como alcance Windows 10/11, macOS compatible con Qt 6 y Linux
  x86_64 como primer objetivo; precisar versiones mínimas al preparar CI.
- Enumerar los flujos que deben ser comunes: descubrir música, leer etiquetas,
  cola, reproducción/pausa, seek, repetición, aleatorio, volumen, letras,
  carátulas, persistencia, hotkeys y temas.
- Etiquetar pruebas existentes como lógica común, integración Linux o prueba
  visual/manual. No convertir fallos de servicios del escritorio en fallos
  inexplicables del núcleo.

**Salida:** matriz funcional por SO y lista de dependencias explícitas.

### 1. Aislar integraciones de plataforma

- Añadir una fábrica de `FilePicker`: usar diálogo nativo/Qt en Windows y
  macOS, y el portal D-Bus por defecto en Linux. El código portal se compila
  solo para Linux cuando la opción CMake `MAQ_USE_XDG_DESKTOP_PORTAL` está
  activa; Windows/macOS no requieren ese módulo ni esas fuentes.
- Separar la lectura de colores/tokens del sistema de `Theme`. Mantener el
  adaptador Omarchy/Hyprland en Linux y proporcionar tema neutral consistente
  para los tres SO. **Implementado y probado en Linux**; Windows/macOS aún
  requieren sus builds y pruebas.
- Verificar todos los datos, cachés y configuraciones con ubicaciones Qt
  (`QStandardPaths`), y normalizar rutas con `QDir`/`QFileInfo`; no construir
  rutas con separadores asumidos.
- Definir un contrato de disponibilidad para `ffprobe` y `ffmpeg`: ejecución
  desde PATH o distribución empaquetada, errores visibles y comportamiento
  útil sin esas herramientas. Elegir empaquetado después de comparar tamaño,
  mantenimiento y licencias. **En curso**: detección desde PATH, aviso en la
  biblioteca y descubrimiento/reproducción por nombre de archivo sin
  `ffprobe`; el empaquetado y las pruebas sin herramientas en cada SO siguen
  pendientes.
- Hacer que las integraciones nativas opcionales fallen de forma controlada
  sin impedir iniciar el reproductor.

**Salida:** los builds que no sean Linux compilan sin Qt DBus ni fuentes del
portal; Linux mantiene el portal y sus dependencias explícitas.

### 2. Unificar comandos y bindings de teclado

- Crear identificadores estables de comando (por ejemplo,
  `playback.toggle`, `track.next`, `shuffle.toggle`, `playback.seekForward`)
  separados de las teclas que los activan. Enrutamiento central en
  `Main.qml::executeCommand`; las teclas del numpad se traducen a estos IDs en
  `NumpadFilter`.
- Mantener los mismos comandos en botones, menú de ayuda y atajos; eliminar
  lógica específica de plataforma de cada acción.
- Definir bindings iniciales coherentes y admitir reasignación/configuración
  cuando las distribuciones de teclado o conflictos del sistema lo exijan.
- Probar fila numérica, numpad, modificadores, repetición de tecla, layouts
  habituales y foco en campos de búsqueda en Windows, macOS y Linux.
- Evaluar y añadir configuración/reasignación de teclas después de probar los
  bindings base y sus diferencias de layout; no cambiar la navegación por SO
  sin evidencia de conflictos en los sistemas objetivo.

**Salida:** comportamiento común comprobado con bindings apropiados por
layout, no atajos codificados al azar por SO.

### 3. Mantener el alcance básico y preparar evolución futura

- Priorizar el reproductor local y los flujos que lo diferencian: navegación
  por teclado, reproducción, cola, búsqueda, controles, persistencia,
  metadatos, carátulas y letras, según las capacidades disponibles en cada SO.
- Conservar la separación entre comportamiento y adaptadores de plataforma;
  evitar que la lógica de navegación dependa directamente de Hyprland,
  Windows o macOS.
- Mantener la UI basada en propiedades de tema centralizadas y componentes
  compartidos, sin diseñar todavía un formato de skin instalable.
- No añadir carga dinámica de código ni APIs de plugins a la beta. Cuando haya
  requisitos concretos, decidir su modelo portable, versionado y permisos en
  una fase posterior.

**Salida:** alcance beta acotado; puntos de separación limpios para que skins
y plugins puedan evaluarse después sin reescribir el núcleo.

### 4. Builds y pruebas por sistema

- **Implementado parcialmente**: `Desktop builds` usa runners
  `windows-latest`, `macos-latest` y `ubuntu-latest` con Qt 6.10.2.
- El workflow está configurado para compilar y ejecutar la suite en los tres
  runners. Los fakes de `ffprobe` ahora son un ejecutable auxiliar C++
  portable; las pruebas de Omarchy/Hyprland siguen siendo solo Linux. En la
  primera ejecución con Qt 6.10.2, Linux compiló pero falló una aserción sobre
  una escala animada transitoria. La siguiente ejecución pasó en Linux; macOS
  falló la aserción de feedback visual de play/pausa y Windows volvió a
  reportar un fallo de CTest sin detalles del proceso. Se conserva la verificación funcional del toggle y se quita esa aserción visual
  dependiente del entorno; Linux y macOS pasan tests y macOS completa el
  staging del `.app`/`.dmg`. Windows compila, pero su proceso de test termina
  con código 1 sin salida útil incluso con CTest verbose; la próxima ejecución
  reveló que el test usaba rutas POSIX absolutas en Windows y no detectaba el
  artista del fallback; se cambia a una ruta temporal construida con `QDir`.
  Falta confirmar Windows y repetir la matriz completa.
- Publicar artefactos beta por SO: ZIP en Windows, `.dmg` en macOS y AppImage
  más paquete/tarball Linux (y el flujo Arch existente). **Parcial**: ZIP, DMG,
  tarball y AppImage se generan como artifacts en CI; faltan publicación beta
  firmada/notarizada y prueba en instalaciones limpias.
- **Implementado**: CI genera ZIP Windows con FFmpeg/FFprobe, `.dmg` macOS con
  herramientas dentro de `Contents/Resources/bin`, y en Linux un tarball
  staged y un AppImage (Qt + FFmpeg/FFprobe incluidos). Cada sistema sube su
  resultado como artifact separado; el workflow no crea releases ni exige
  cuentas de distribución. `Backend` resuelve primero herramientas junto al
  ejecutable/app bundle y luego usa `PATH`. Los FFmpeg/FFprobe redistribuidos se
  construyen desde FFmpeg 9.1 (archivo oficial verificado por SHA-256), sin
  habilitar GPL/nonfree ni autodetectar librerías externas. Los bundles incluyen
  la fuente exacta, textos LGPL, configuración efectiva y scripts de build. El
  workflow de release (tags `v*`) publica el tarball Arch y el AppImage Linux.
  Sigue pendiente la prueba manual en instalaciones limpias (Windows/macOS) y
  la firma/notarización.
- **Ejecución histórica (2026-12-30)**: `52676311374` pasó Linux, Windows y
  macOS con los bundles anteriores; sus artifacts Windows/macOS fueron
  eliminados al reemplazarlos por builds FFmpeg desde fuente.
- **Historial de CI multiplataforma**: los primeros intentos encontraron flags
  GCC incompatibles con MSVC, un link de macOS/Qt 6.8.3 que no encontraba AGL,
  falta de paquetes Windows para Qt 6.12.1 y la dependencia Linux
  `libva-dev`; se fijó Qt 6.10.2, se agregó la dependencia y se corrigieron los
  flags. Una matriz posterior pasó con los bundles anteriores; la validación
  LGPL actual se registra arriba.
- Tratar firma de Windows, Developer ID/notarización de macOS y firma de
  actualizaciones como tareas de distribución posteriores; una beta sin firmar
  debe advertir de sus pasos de instalación y límites.
- Antes de publicar bundles Qt/FFmpeg, incorporar avisos de terceros y una
  forma de obtener los fuentes correspondientes; verificar la configuración
  LGPL del FFmpeg redistribuido y cualquier licencia de códec.
- Probar dependencias y codecs de Qt Multimedia con música local real en los
  tres runners/dispositivos, no asumir que un build verde garantiza
  decodificación equivalente.

**Salida:** el workflow valida los tres targets y, cuando hay runners
disponibles, genera artifacts separados; releases beta reproducibles.

### 5. Cerrar la beta multiplataforma

En cada SO verificar instalación, primer inicio, acceso a carpetas locales,
escaneo y etiquetas, reproducción/pausa/seek, cola persistente, carátulas,
letras, navegación y controles por teclado y desinstalación. Probar escalado
HiDPI, tema claro/oscuro, varios layouts de teclado y rutas con espacios y
Unicode.

**Criterio de beta:** ninguna función común depende de la integración Omarchy;
los tres builds pasan pruebas automatizadas y el checklist manual; las
diferencias conocidas (codecs, firma, diálogos y paquetes) quedan documentadas.
No se exige soporte de skins ni plugins; ambos se consideran trabajo posterior.

## Orden recomendado de ejecución

1. Empezar por fases 0 y 1, con el selector de carpetas y `Theme` como primeras
   fronteras.
2. Una vez que el núcleo compile sin integraciones Linux obligatorias, activar
   el build de los tres SO en CI.
3. Después estabilizar comandos/bindings y comprobar la paridad del flujo de
   navegación por teclado. No implementar skins ni plugins para la beta.
4. Cerrar la beta con paquetes y pruebas manuales en equipos Windows y macOS.
5. Tras la beta, priorizar skins y plugins por separado según necesidades
   reales, empezando por definir sus requisitos antes de diseñar APIs.

Este documento registra una propuesta de trabajo, no declara compatibilidad ya
alcanzada ni autoriza por sí mismo a publicar releases.
