# 06 · Manual de usuario — Jocker-MX 1.1

*English version: [en/USER-MANUAL.md](en/USER-MANUAL.md).*

## 0. Instalar
Descarga el archivo de tu sistema en [Releases](https://github.com/chago2850-blip/Jocker-MX/releases):
- **Windows 10/11**: instalador `.exe` (o `.zip` portátil). Si Windows muestra «Windows protegió su PC», pulsa **Más información → Ejecutar de todas formas** (pasa mientras el instalador no tenga firma digital).
- **macOS 12+**: `.dmg`; arrastra Jocker-MX a Aplicaciones. Si macOS no la deja abrir, ve a *Ajustes del Sistema → Privacidad y seguridad → Abrir de todos modos*.
- **Linux**: `.AppImage` para cualquier distribución (recomendado: dale permiso de ejecución con clic derecho → *Propiedades* → *Permitir ejecutar*, o `chmod +x jocker-mx-*.AppImage`, y ábrelo), `.tar.gz` portátil (abre `Jocker-MX/AppRun`), `.deb` (Ubuntu/Debian: `sudo apt install ./jocker-mx_*.deb`) o `.rpm` (Fedora: `sudo dnf install ./jocker-mx-*.rpm`).
- **Android 9+**: `.apk` (permite instalar apps de orígenes desconocidos).

## 1. Primer arranque
1. Abre **Jocker-MX**. En la barra superior verás tu tarjeta de sonido, la frecuencia, la latencia y el número de canales de salida. **Haz clic ahí (🔊)** para elegir otra tarjeta (por ejemplo la de tu controlador, para usar sus audífonos) y el tamaño de bloque: menos latencia responde más rápido al scratch; si oyes cortes o chasquidos, súbelo. Se aplica al momento y se recuerda.
2. Pulsa **📁 Carpeta** (abajo) y elige dónde está tu música. Se aceptan **MP3, WAV, FLAC, OGG, AAC/M4A y AIFF**.
3. Carga una pista con los botones **A** o **B** de cada fila, con **doble clic** (va al deck libre) o **arrastrándola** sobre un deck. También puedes arrastrar archivos desde el explorador de tu sistema.
4. Al cargar, la pista se **analiza** (BPM, beatgrid y forma de onda). El BPM queda guardado y aparece en el navegador.

## 2. Los decks
| Control | Función |
|---|---|
| **▶ / ❚❚** | Reproducir / pausar |
| **CUE** | Reproduciendo: regresa al punto cue y se detiene. Detenido en otro lugar: fija ahí el cue. Detenido sobre el cue: **mantenlo pulsado** para escuchar y suelta para regresar |
| **SYNC** | Iguala el tempo y alinea los beats con el otro deck |
| **LOCK** | Sync permanente: sigue los cambios de tempo del otro deck |
| **KEY** | *Key lock*: cambia el tempo sin cambiar el tono |
| **Q** | Cuantizar: cues y loops caen exactamente en los beats |
| **±8 %** | Cambia el rango del fader de pitch (8, 16, 25, 50, 100 %) |
| **Fader de pitch** | Arriba = más lento, abajo = más rápido. Doble clic = 0 % |
| **− / +** | Empujón temporal para corregir la fase a mano |
| **Plato** | Arrastra el **centro** para hacer *scratch*; arrastra el **aro** para empujar o frenar; la rueda del ratón salta ¼ de beat |
| **HOT CUE 1-8 / 9-16** | Clic: crea el hot cue (si está vacío) o salta a él. **Clic derecho**: ponerle **nombre**, elegir su **color** o borrarlo. Hay **16 por pista**: el botón **9-16** cambia de página. Se guardan por pista. Clic en la palabra **HOT CUE** cambia los pads a **SLICER** |
| **SLICER 1-8** | La frase de 8 beats donde va la pista se parte en 8 tramos (el que suena se ilumina). **Mantén** un pad y ese beat se repite; **suelta** y la pista sigue donde iba, a tempo |
| **REV** | Reversa: la pista suena hacia atrás hasta que lo apagues |
| **SLIP** | Con SLIP encendido, haz scratch, loops o reversa: la pista sigue corriendo "por debajo" y, al soltar, continúa donde habría ido. Se ilumina mientras hay un regreso pendiente |
| **FRENO** | Frena la pista como un tocadiscos al apagarlo (▶ durante el freno = sigue tocando) |
| **⟲ SPIN** | *Backspin*: el plato gira rápido hacia atrás y se detiene |
| **CENSURA** | Mientras lo mantienes, reversa; al soltar, la pista sigue a tempo (para tapar una grosería) |
| **LOOP ½…16** | Loop automático de N beats (otro clic lo quita). **÷2 / ×2** acortan o alargan. **◀ / ▶** saltan 4 beats |
| **Vista general** | Clic o arrastre para ir a cualquier parte de la pista |

Las **formas de onda grandes** (arriba) muestran graves en magenta, medios en oro y agudos en cian, con líneas de beat (más brillantes cada compás), cues y loops. Arrástralas para hacer scratch fino; la rueda del ratón cambia el zoom.

### Secciones de la pista (estructura)
Al cargar una pista con BPM, Jocker-MX reconoce sus partes por compases y las dibuja como una franja de colores debajo de la vista general:
**Intro** (cian), **Cuerpo** (azul), **Break** (verde), **Drop** (rosa) y **Outro** (oro). El nombre de la sección que suena aparece junto al indicador de beats.
- **Clic en un color** salta al inicio de esa sección. Si la pista está sonando y la cuantización (**Q**) está activa, conserva la posición dentro del compás, así que no pierdes el ritmo.
- La detección se basa en la energía y en los graves de cada compás, así que funciona mejor con música electrónica, pop y urbana de estructura marcada. Si el beatgrid está mal, las secciones también; corrígelo y se recalculan al instante.

### Tonalidad y mezcla armónica
Junto al BPM aparece la **tonalidad** en notación Camelot (por ejemplo **8A** = La menor). Si una pista ya trae la tonalidad en sus etiquetas («Am», «F#m», «1m», «8A»…), se usa esa; si no, Jocker-MX la detecta al analizarla. El recuadro se pone **verde** cuando combina con la pista del otro deck: misma clave, ±1 en la rueda (8A ↔ 7A/9A) o su relativa (8A ↔ 8B). En la biblioteca, la columna TONO se pone en verde para las pistas que combinan con lo que está sonando.

### Stems: voz, batería, bombo, bajo y melodía (IA)
Al cargar una pista, Jocker-MX la **separa en segundo plano** en cinco partes con inteligencia artificial que corre en tu equipo (sin Internet). En la fila **STEMS** verás «Separando stems con IA… %» y, al terminar, se activan los botones:
| Botón | Qué hace |
|---|---|
| **VOZ / BATERÍA / BOMBO / BAJO / MELODÍA** | Encienden o apagan esa parte de la canción (el cambio es suave, sin chasquidos). **BOMBO** es el golpe grave de la batería, separado del resto (platillos, tarola): quítalo para mezclar dos bombos sin que choquen |
| **ACAPELLA** | Deja sólo la voz (otro clic regresa todo) |
| **INSTRUMENTAL** | Quita la voz (otro clic regresa todo) |
Ideas: mezcla la voz de una canción sobre el instrumental de otra (mashup), quita la batería para una transición limpia o deja sólo el bajo y la batería para un *breakdown*.
- Tarda aproximadamente entre 1/8 y 1/4 de la duración de la canción (unos 30-60 s para una de 4 minutos, según tu computadora). Puedes tocar la pista mientras tanto; los botones se activan al terminar.
- Si cargas la misma pista en el otro deck, se reutiliza la separación.
- Atajos: `Shift+Q` / `Shift+W` acapella / instrumental del deck A; `Shift+O` / `Shift+P` del deck B.
- Usa bastante memoria (unos 250 MB por pista de 4 minutos). En equipos con poca memoria puedes desactivar la separación automática (próximamente en Ajustes).

### Efectos (FX)
Cada deck tiene una fila **FX** con seis efectos, todos sincronizados al beat de la pista:
| Efecto | Qué hace | El botón de beats controla |
|---|---|---|
| **ECO** | Repite el sonido; al apagarlo (o pausar) la cola se desvanece | El tiempo entre repeticiones |
| **REVERB** | Sala/espacio | — (la perilla controla tamaño y mezcla) |
| **FLANGER** | Barrido metálico tipo «avión» | La duración del barrido |
| **PHASER** | Barrido suave de fase | La duración del barrido |
| **CRUSH** | Reduce bits y frecuencia (sonido «retro») | — |
| **GATE** | Corta el sonido en ritmo (trance gate) | El tamaño de cada corte |
Clic en un efecto lo enciende (otro clic lo apaga). El botón numérico cambia la duración (¼, ½, 1, 2, 4, 8 beats; clic derecho para bajar) y la perilla naranja la **cantidad**.

## 3. El mezclador
- **GAIN**: ganancia de entrada (±12 dB).
- **HIGH / MID / LOW**: ecualizador. Al fondo a la izquierda la banda se **elimina por completo** (*kill*, la perilla se pone roja).
- **FILTER**: a la izquierda filtro pasa-bajos, a la derecha pasa-altos. Centro = apagado.
- **🎧**: manda el canal a los audífonos (PFL).
- **Fader de canal** y **crossfader** (doble clic lo centra).
- **MASTER**: volumen general; **CUE/MST** mezcla lo que oyes en audífonos; **PHONES** volumen de audífonos; **LIMIT** se enciende cuando el limitador protege la salida de saturar.
- **⚙ XFADER** abre los ajustes del mezclador:
  - **Curva del crossfader**: *Suave* (los dos al 100 % en el centro), *Mezcla larga* (potencia constante, para transiciones lentas) o *Corte (scratch)* (el otro lado entra completo apenas mueves el crossfader).
  - **Lado de cada deck**: manda cada deck a la izquierda, a la derecha o **fuera** del crossfader (sólo con su fader).
  - **Número de decks**: 2, 4, 6, 8 o, con **−** / **+**, hasta **99**. Los decks impares (A, C, 5, 7…) van del lado izquierdo y los pares (B, D, 6, 8…) del derecho. Pasar de 4 a más decks pide reiniciar la app (te lo avisa); `--decks 12` los abre directamente. Con más de 4, cambia el deck de cada lado con la **lista desplegable** sobre el deck y sobre el canal del mezclador, con `Shift+←` / `Shift+→` (recorren los decks de ese lado) o con los botones de capa del controlador. El menú de la biblioteca tiene **Cargar en otro deck**.
  - Con 4 decks, el lado izquierdo controla **A o C** y el derecho **B o D**. Cambia de capa con un clic en la letra del deck (la pastilla pequeña muestra el otro deck, con un punto verde si está sonando), con un clic en la letra del canal del mezclador (A·c / a·C), con `Shift+←` / `Shift+→` o con un botón de capa del controlador (acciones *Cambiar deck izquierdo/derecho* en la sección «4 decks» del MIDI). Los 4 decks se ven arriba en la forma de onda. **SYNC** se sincroniza con el deck que esté sonando más fuerte.
  - **Mezcladora externa** (con tarjetas de 4 salidas o más): cada deck sale por su propio par de salidas (A por 1-2, B por 3-4, C por 5-6, D por 7-8) con su gain, EQ, filtro y efectos; el fader, el crossfader y los audífonos los pone tu mezcladora física.
- **Audífonos**: funcionan con tarjetas de **4 salidas** (salidas 3-4) o con **SPLIT** activo en tarjetas estéreo (izquierda = audífonos, derecha = master en mono, con un cable divisor).

## 4. La biblioteca
- **Carpeta…** elige dónde está tu música. Jocker-MX la escanea en segundo plano y la vuelve a revisar cada vez que abres la app (sólo lee archivos nuevos o modificados). **⟳** fuerza un nuevo escaneo.
- Lee las **etiquetas** de tus archivos (título, artista, álbum, género, BPM y tonalidad). Si un archivo no tiene etiquetas, usa el nombre «Artista - Título».
- **Vistas** (barra izquierda): *Toda la música*, *Historial* (lo que has tocado, con fecha y hora), *Más tocadas* y *Agregadas* recientemente.
- **Ordenar**: clic en el encabezado de una columna; otro clic invierte el orden.
- **Buscar**: escribe palabras de título, artista, álbum o género; no importan acentos ni mayúsculas. Filtros especiales (se pueden combinar):

| Filtro | Qué busca |
|---|---|
| `bpm:120-128` · `bpm:124` | rango de tempo |
| `key:8A` | tonalidad (Camelot) |
| `genre:house` · `artist:…` · `album:…` · `title:…` · `format:flac` | sólo en ese campo (usa `_` en lugar de espacio: `genre:hip_hop`) |
| `year:1990-1999` | año |
| `plays:5` · `plays:0` | tocadas 5 veces o más · nunca tocadas |
| `rating:4` | 4 estrellas o más (importadas de otro programa) |
| `added:30d` · `played:7d` · `notplayed:3m` | agregadas en 30 días · tocadas en 7 días · sin tocar en 3 meses (`d` días, `w` semanas, `m` meses, `y` años) |
| `-remix` · `-genre:reggaeton` | el signo menos excluye |
- **⚡ Analizar todo** calcula en segundo plano el BPM, la tonalidad y la duración de las pistas que aún no se han analizado (puedes seguir mezclando; pulsa otra vez para detenerlo).
- El BPM, el beatgrid, el cue y los hot cues de cada pista se guardan en la biblioteca (`biblioteca.sqlite` en la carpeta de datos de la app).

### Listas de reproducción
- En la barra izquierda, sección **LISTAS**: **+** crea una lista nueva. Clic en una lista la abre; clic derecho (o **⋯**) para **Reproducir en Automix**, **Agregar a la cola**, **Renombrar** o **Borrar**.
- Para agregar pistas: **arrástralas** sobre el nombre de la lista, o clic derecho en la pista → **Agregar a lista ▸**.
- Dentro de una lista el orden es el tuyo: clic derecho en una pista → **Subir**, **Bajar** o **Quitar de la lista**. Ordenar por columna sólo cambia la vista; vuelve a abrir la lista para ver su orden.
- Las listas guardan la ruta de cada archivo, así que sobreviven a los reescaneos de la carpeta.

### Carpetas inteligentes
Una carpeta inteligente es una búsqueda guardada que se actualiza sola. En la sección **INTELIGENTES** de la barra izquierda, **+** guarda lo que tengas escrito en la búsqueda (o te pide una regla si está vacía), por ejemplo `genre:cumbia bpm:90-100 -en_vivo` o `plays:0 added:30d` («lo nuevo que aún no toco»). Clic derecho para agregarla al Automix, cambiar la regla, renombrarla o borrarla.

### Importar de Rekordbox, Traktor o Serato
**⇪ Importar de Rekordbox / Traktor / Serato** (barra izquierda) trae tus pistas con sus datos, **beatgrid**, **cue**, **hot cues con nombre y color**, **loops guardados**, veces tocadas, estrellas y **listas de reproducción** (las carpetas se ven como «Carpeta / Lista»). Jocker-MX ofrece las colecciones que encuentra en tu equipo, o eliges:
- **Rekordbox**: en Rekordbox, *Archivo → Exportar colección en formato xml*, y elige ese archivo.
- **Traktor**: `collection.nml` en *Documentos/Native Instruments/Traktor x.y.z/*.
- **Serato**: la carpeta `_Serato_` (en tu carpeta Música o en la raíz del disco externo). Se importan pistas, BPM, tonalidad y *crates*; los cues de Serato van dentro de cada archivo y por ahora no se leen.

No se pierde nada de lo que ya tenías: los beatgrids y hot cues que ya editaste en Jocker-MX se respetan, y repetir la importación no duplica nada (actualiza las listas). Si un archivo cambió de lugar, se busca por nombre en tu biblioteca. También desde la terminal: `jocker-mx --import ruta`.

### Loops guardados
Con un loop activo, **💾** lo guarda en la pista; el botón de al lado (**N ▾**) lista los loops guardados: clic para saltar y activarlo, o renombrarlos y borrarlos. Se guardan junto con los hot cues.

### Corregir el beatgrid
Junto al BPM de cada deck: **½** y **×2** (si se detectó a mitad o al doble), **TAP** (pulsa al ritmo varias veces), **◂ / ▸** (mueve la rejilla 10 ms) y **⌖** (marca un beat justo en la posición actual). Una vez corregido, el beatgrid queda guardado y no se vuelve a analizar.

### Tempo variable: Fluid BeatGrid y BPM Stabilizer
En canciones con batería en vivo, discos viejos o rolas que aceleran, el tempo no es fijo. Jocker-MX lo detecta al analizar y arma un **mapa de beats** que sigue cada golpe (*Fluid BeatGrid*); en las pistas de tempo constante no cambia nada.
- Cuando una pista tiene mapa aparece **≈** junto a las herramientas del beatgrid: encendido usa el mapa; apagado vuelve a la rejilla fija. Si corriges la rejilla a mano, manda tu corrección.
- Con el mapa, el **SYNC**, los loops, los saltos y la cuantización caen en los golpes reales, y el sync bloqueado corrige la fase solo mientras el tempo cambia.
- **EST** (*BPM Stabilizer*) hace sonar la pista a su BPM promedio: acelera los tramos lentos y frena los rápidos, para mezclarla como una de tempo fijo. En la táctil: toca **≈** para el estabilizador y mantenlo presionado para cambiar entre mapa y rejilla fija.

## 5. Sampler
Abre la pestaña **🥁 Sampler** (abajo, junto a Biblioteca). Hay 8 pads con sonidos incluidos: BOCINA, SIRENA, LÁSER, BOMBO, PALMAS, SUBIDA, IMPACTO y REWIND (creados por Jocker-MX, libres de derechos).
- **Clic** (o teclas `Z X C V B N M ,`) dispara el pad. La barra inferior muestra su avance.
- Botón de **modo** en cada pad: **ONE** (suena completo una vez), **LOOP** (se repite hasta que lo vuelvas a tocar) y **HOLD** (suena mientras lo mantienes presionado).
- **Tu propio sonido**: clic derecho en el pad para elegir un archivo (WAV, MP3, FLAC u OGG) o arrástralo sobre el pad. **↺** regresa al sonido incluido. Se recuerda al volver a abrir la app.
- **Volumen** del sampler, **🎧 Audífonos** para escucharlo también en cue y **Detener todo**.
- Los pads, su volumen y el botón de grabar también se pueden asignar a tu controlador MIDI.

## 5 bis. Automix
El Automix toca y mezcla solo la música de su **cola**, usando los decks A y B como lo haría un DJ.
1. Llena la cola: botón **+** verde de cada pista en la biblioteca, clic derecho → **Agregar a la cola de Automix** / **reproducir a continuación**, arrastrar pistas al panel **🔁 Automix**, **Agregar lo visible** (todo lo que muestra la biblioteca ahora) o **▶ Reproducir en Automix** desde una lista.
2. Pulsa el gran botón **AUTOMIX** (o el indicador **AUTO** de la barra superior, o `Ctrl+M`). Si ya hay algo sonando continúa desde ahí; si no, carga la primera pista.
3. Mientras suena una pista, la siguiente se **precarga** en el otro deck. Llegado el punto de mezcla:
   - salta el silencio del final y del principio de cada pista;
   - la salida empieza **al inicio de un compás** y la entrada en el primer beat;
   - si los BPM son compatibles (±8 %, o medio/doble tiempo) **iguala tempo y fase**, cruza el crossfader e **intercambia los graves** a mitad de la mezcla para que no choquen los bajos;
   - si no son compatibles, hace un **fundido** sin sincronizar.
4. **Duración de la mezcla**: **AUTO** (recomendado) usa la estructura: empieza en la **outro** de la pista que sale y arranca la nueva en el punto exacto de su **intro** para que su cuerpo o drop entre justo cuando la anterior termina (hasta 16 compases). Si alguna pista no tiene intro/outro clara, o los tempos no son compatibles, usa el punto fijo. También puedes fijar 8, 16 o 32 beats. Bajo la pista que sigue verás cómo será la mezcla (p. ej. «outro → intro · 8 compases»). **⏩ Mezclar ya** (o `Ctrl+Intro`) mezcla en el siguiente compás; **Saltar** descarta la pista preparada y prepara la siguiente.
5. **Estilo de transición**:
   - **Auto** (recomendado): *Mezcla* si los tempos se pueden sincronizar; *Eco* si no (evita que choquen dos ritmos distintos).
   - **Mezcla**: las dos suenan juntas, sincronizadas, cruzando el crossfader e intercambiando los graves a la mitad.
   - **Filtro**: como la mezcla, pero la que sale se va quedando sin graves (paso alto) y la que entra empieza apagada (paso bajo) y se abre.
   - **Eco**: la que sale suena con eco durante su último compás, se detiene en el compás exacto y la nueva entra de golpe (en su cuerpo, si tiene intro); la cola del eco se apaga de fondo.
   - **Corte**: cambio seco en el compás exacto, sin solapar.
   Al terminar, el Automix deja el EQ, el filtro y el efecto del deck como estaban.
6. Opciones: **Intercambiar graves**, **Volver al tempo original** (tras una mezcla sincronizada, la pista regresa poco a poco a su tempo, ≈1 % cada 10 s) y **Repetir la cola**.
- En la barra superior, **AUTO** muestra cuánto falta para la siguiente mezcla. Puedes tocar los decks, efectos y sampler mientras el Automix trabaja; si pausas el deck que suena, el Automix espera.
- **💾 Guardar lista** guarda la cola como lista de reproducción. La cola se recuerda al cerrar la app.
- El Automix también se puede asignar al controlador MIDI: encender/apagar, mezclar ya y saltar.

## 5 ter. Programar eventos
En el panel **🔁 Automix**, pestaña **⏰ PROGRAMACIÓN**, puedes dejar acciones que se ejecuten solas a una hora:
- **Encender / Apagar Automix**, **Automix: mezclar ya**.
- **Reproducir lista en Automix**: reemplaza la cola por la lista elegida y enciende el Automix; si ya suena algo, mezcla desde ahí.
- **Empezar a grabar / Detener la grabación**.
- **Bajar volumen y parar**: fundido del volumen maestro (10 s a 2 min), luego apaga el Automix y pausa los decks, y deja el volumen como estaba para la próxima vez.

Cada evento tiene: interruptor de activado, hora (escríbela como `21:30`), acción, lista o duración si aplica, **diario** o **1 vez** (se desactiva solo al cumplirse), **▶** para probarlo ahora y **✕** para borrarlo. Arriba se muestra el próximo evento; abajo, el último que se disparó.
- La app tiene que estar abierta. Si estaba cerrada a la hora del evento, no lo ejecuta tarde (sólo hasta 90 segundos después de la hora).
- Los eventos se guardan al cerrar la app.

## 5 quater. Karaoke
**Archivos.** Jocker-MX usa los formatos de karaoke más comunes, que van **al lado** de la canción y con **el mismo nombre**:
- `Cancion.mp3` + `Cancion.cdg` → gráficos **CD+G** (el formato clásico de los discos de karaoke, «MP3+G»).
- `Cancion.mp3` + `Cancion.lrc` → **letra sincronizada** (también el formato con tiempos por palabra).
- `Cancion.kar` (o `.mid` con letra) → **karaoke MIDI**: la música y la letra vienen en el mismo archivo. Jocker-MX toca la música con su **propio sintetizador** (piano, órgano, guitarra, bajo, cuerdas, metales, flautas, sintetizadores y batería General MIDI) y muestra la letra sílaba por sílaba. Se usa como cualquier canción: tempo, tono, efectos, Automix y grabación.
En la biblioteca esas canciones llevan 🎤, y en el deck aparece el distintivo 🎤 al cargarlas. Si vienen en un .zip, descomprímelo primero en la carpeta de tu música.

**Panel 🎤 Karaoke.**
- **Vista previa** del deck del cantante (gráficos o letra con barrido dorado).
- **TONO −/+**: sube o baja de −6 a +6 semitonos sin cambiar la velocidad, para acomodar la canción a la voz. Al cargar otra canción el tono vuelve a 0.
- **📺 Pantalla del público**: abre una ventana aparte para la TV o el proyector; arrástrala a esa pantalla y haz **doble clic** para ponerla a pantalla completa (Esc para salir). Muestra los gráficos o la letra en grande, quién canta y quién sigue.
- **Rotación**: agrega cantantes arrastrando una canción al panel o desde la biblioteca (clic derecho → **🎤 Agregar a karaoke…**) y escribe su nombre. Cada turno guarda su **tono**; puedes reordenar (▲▼), cambiar el nombre (doble clic) o quitar.
- **SIGUIENTE CANTANTE** (o `Ctrl+K`): carga su canción en el deck libre **desde el principio** y con su tono, sin cortar al cantante actual. Con **Reproducir al llamar** activado, además mueve el crossfader a ese deck y la arranca.
- La rotación se guarda al cerrar la app.

**🎵 Música de fondo entre cantantes.** Para que nunca haya silencio mientras pasa el siguiente:
1. En la biblioteca crea una lista (p. ej. «Fondo karaoke») con canciones tranquilas.
2. En el panel Karaoke pulsa **📃 Elegir lista…** y elígela; pulsa **🎵 FONDO** para activarla y elige el **VOL** (40 a 100 %).
3. Cuando ningún deck suena (al terminar un cantante), en 1,5 s entra sola la música de fondo en el deck libre, subiendo poco a poco. Al cantar el siguiente, **baja con fundido** en 2,5 s y se detiene; el deck recupera su volumen. Con **Reproducir al llamar**, el crossfader pasa al cantante al terminar el fundido.
- **▶ / ■** la arranca o la baja a mano en cualquier momento. Si una canción de fondo termina, sigue la siguiente de la lista.

## 5 quinquies. Video y visuales
- **Cargar**: los videos (MP4, M4V, MOV, MKV, WebM, AVI…) aparecen en la biblioteca con 🎬 y se cargan como cualquier pista. El deck muestra 🎬 cuando tiene imagen.
- **Sincronía**: el sonido lo reproduce Jocker-MX (con EQ, efectos, stems, key lock y todo lo demás) y la imagen lo sigue: misma velocidad si cambias el tempo, se detiene en pausa, salta con el cue y los hot cues, y en scratch muestra el cuadro exacto.
- **Panel 🎬 Video**: arriba a la izquierda, la **mezcla** que verá el público; a la derecha, la imagen de cada deck. La mezcla sigue al **crossfader**:
  - **Fundido**: una imagen se funde en la otra.
  - **Barrido**: la imagen del deck B entra de izquierda a derecha.
  - **Corte**: cambia de golpe al pasar el crossfader por el centro.
  Si sólo un deck tiene video, se muestra ese aunque el otro esté sonando. **Llenar pantalla** recorta para no dejar bandas negras; **Ajustar** muestra la imagen completa.
- **📺 Pantalla del público**: es la misma ventana que la del karaoke. Muestra el karaoke cuando hay un cantante o suena una pista con gráficos/letra; si no, la mezcla de video; si no, los visuales (mientras suena música); si no, la pantalla de espera. Doble clic: pantalla completa.
- **Visuales** (pestaña *Visuales* del panel): imágenes generadas que se mueven con la música.
  - **Mostrar visuales**: *Si no hay video* (lo normal), *Siempre* (aunque haya video) o *Apagados*.
  - **Estilo**: Espectro (barras y forma de onda), Ondas (anillo de espectro y ondas en cada golpe), Partículas (estallan en el golpe), Túnel y Láser. **Siguiente ▸** cambia al momento; con **Cambio automático** pasa al siguiente cada 16 compases.
  - El golpe sigue el **BPM del deck que más se oye** (según crossfader y volumen); si la pista no tiene BPM, se detecta con el bajo.
  - **Mostrar canción y DJ**: el título abajo y tu nombre arriba a la derecha (escríbelo en *Nombre del DJ*).
  - Los medidores de graves, medios, agudos y golpe muestran lo que «oyen» los visuales.
- **Efectos** (pestaña *Efectos*): se aplican a lo que ve el público, sea video o visuales: Blanco y negro, Invertir, **Estrobo** (destello en cada golpe), Espejo, Caleidoscopio y **Pulso** (acercamiento al ritmo). *Ninguno* los quita.
- En la interfaz táctil está en **Más → 🎬 Video**.
- Los videos de karaoke con la letra «quemada» en la imagen se usan como cualquier video; el tono (panel Karaoke) también funciona con ellos.

## 5 sexies. Transmitir en vivo (radio por internet)
Necesitas un servidor **Icecast 2** o **SHOUTcast** (propio o contratado con un proveedor de radio por internet), con su dirección, puerto y contraseña de fuente.
1. Abre la pestaña **📡 En vivo** y elige **Icecast 2** o **SHOUTcast**.
2. Escribe la **dirección del servidor**, el **puerto** y:
   - Icecast: el **punto de montaje** (p. ej. `/jocker`), el **usuario** (normalmente `source`) y la **contraseña**.
   - SHOUTcast: la **contraseña** (y, en SHOUTcast 2, el **ID del stream**, normalmente `1`). Jocker-MX envía al puerto siguiente al indicado, como pide SHOUTcast.
3. **Formato**: **Opus** suena mejor con menos datos (96–128 kbps es excelente); **MP3** lo reproduce cualquier aparato. SHOUTcast sólo acepta MP3.
4. Nombre, género, descripción y sitio web aparecen en los reproductores y, si marcas **Emisión pública**, en el directorio del servidor.
5. Pulsa **📡 SALIR EN VIVO**. Se transmite exactamente lo que sale por el master (decks, efectos, sampler). En la barra superior aparece **EN VIVO**.
- Si se cae internet o el servidor, Jocker-MX **se reconecta solo** cada pocos segundos y sigue desde el audio actual.
- **Enviar el título**: manda «Artista - Título» de la pista que más se oye. En MP3 se actualiza en cuanto cambia; en Opus el título va al inicio de cada conexión.
- Errores típicos: «Usuario o contraseña incorrectos», «El punto de montaje está en uso» (ya hay otra fuente conectada), «No se pudo conectar» (dirección o puerto equivocados, o un cortafuegos).
- La configuración (incluida la contraseña) se guarda en este equipo. Desde la línea de comandos, `--broadcast` sale en vivo al abrir la app.

## 5 sexies quater. Micrófono del DJ
- **🎤 MIC** en la barra superior (o `Ctrl+T`) abre y cierra el micrófono. En la interfaz táctil, el botón 🎤 de arriba hace lo mismo; mantenlo pulsado para ver los ajustes (también en **Más → 🎤 Micrófono**).
- La primera vez, macOS y Android piden permiso para usar el micrófono.
- **Talkover**: *Cuando hablo* (lo normal) baja la música en cuanto empiezas a hablar y la regresa suave medio segundo después de callar. *Siempre* la mantiene baja mientras el micrófono esté abierto. Elige cuánto baja: -6, -12, -18 o -24 dB.
- **Voz**: *Quitar graves* elimina golpes y retumbe (90 Hz); *Quitar ruido* calla el micrófono cuando no hablas; *Compresor* empareja la voz para que se entienda; *Eco de MC*, para animar.
- **Ganancia**: súbela si la barra *Entrada* casi no se mueve; bájala si *Voz* llega al rojo. **Volumen en la mezcla**: qué tan fuerte queda la voz frente a la música.
- **Se oye en**: *Bocinas del lugar* y/o *Transmisión y grabación* (video en vivo, radio por internet, radio local y grabación). Si se acopla (pitido) porque el micrófono está frente a las bocinas, quita *Bocinas del lugar*: el público en línea te seguirá oyendo.
- **Entrada de audio**: la del sistema o la que elijas (micrófono USB, interfaz de audio, entrada de línea).

## 5 sexies ter. Video en vivo (YouTube, Facebook, Twitch)
- Pestaña **📹 Video en vivo** (en la interfaz táctil: **Más → 📹 Video en vivo**).
- **Plataforma**: YouTube, Facebook o Twitch llenan la dirección del servidor; con *Otro (RTMP o SRT)* escribe la de tu servidor (Kick, Restream, nginx-rtmp, Owncast…). Si la dirección ya trae la clave al final, deja la clave vacía.
- **SRT** (baja latencia, aguanta mejor una red inestable): escribe `srt://equipo:puerto` —por ejemplo hacia OBS, vMix, un servidor SRT o un decodificador de hardware— y la clave se manda como *streamid* (o ponlo en la dirección: `?streamid=…`; `?latency=200` cambia la latencia en ms). Esta versión envía SRT sin cifrado, así que no uses `passphrase`.
- **Clave de transmisión**: cópiala de la plataforma (el panel dice dónde está). Se guarda en este equipo.
  - YouTube: YouTube Studio → Crear → Transmitir en vivo.
  - Facebook: Video en vivo → Usar clave de transmisión (usa `rtmps://`, conexión cifrada).
  - Twitch: Panel del creador → Configuración → Transmisión.
- **Calidad**: 480p, 720p (recomendado) o 1080p, a 24, 30 o 60 cuadros por segundo. Los kbps de video se ajustan solos a lo que recomiendan las plataformas (puedes cambiarlos). Audio AAC de 128 a 256 kbps.
- **Qué se transmite**: lo mismo que la pantalla del público —karaoke, la mezcla de video (con su efecto), los visuales o la pantalla de espera con tu nombre— más la mezcla final de audio. La canción y tu nombre de DJ salen si están activados en *Video → Visuales*.
- **📹 TRANSMITIR VIDEO** empieza; en la barra superior aparece **📹 VIDEO EN VIVO**. La vista previa muestra lo que se envía. *Cuadros/s* debe acercarse a la cadencia elegida; si *Saltados* sube, baja la calidad o los kbps (la red o el equipo no dan abasto; el audio nunca se corta).
- Si se cae internet, se reconecta solo. Si la plataforma rechaza la clave, se detiene y lo dice.
- **Guardar también una copia** graba lo mismo en un archivo `.mp4` en la carpeta de grabaciones (se abre en el celular, QuickTime, Windows, VLC o cualquier editor de video).
- Ten en cuenta: YouTube tarda unos segundos en mostrar la señal; en el TV Box, usa 480p.
- **Tu cámara encima**: en el mismo panel (o en *Video → Cámara*), **📷 Encender cámara**. La primera vez, macOS y Android piden permiso.
  - *Dónde va*: cualquier esquina o **pantalla completa** (sólo tú, sin visuales; útil para hablar con el público).
  - *Tamaño y forma*: chica, mediana o grande; rectángulo con esquinas redondeadas o **círculo**; **Espejo** te muestra como en un espejo (lo natural); apágalo si muestras algo escrito.
  - *Se ve en*: el video en vivo (encendido de fábrica) y/o la **pantalla del público**.
  - Si tienes varias cámaras, elige cuál. La cámara nunca se enciende sola al abrir Jocker-MX.
  - Si la canción y el DJ están activados y la cámara va abajo a la izquierda, el título se pasa a la derecha.

## 5 sexies bis. Radio local (por la Wi-Fi, con código QR)
Para que los asistentes escuchen la mezcla en su celular **sin internet ni servidor**: en una silent disco, en otro salón, en el estacionamiento o simplemente si están lejos de las bocinas.
1. Abre la pestaña **📻 Radio** (en la interfaz táctil: **⋯ Más → 📻 Radio local**).
2. Escribe el nombre de la radio y, si quieres, cambia la calidad (128 kbps va muy bien) o el puerto (8000).
3. Pulsa **ENCENDER RADIO LOCAL**. Aparece un **código QR** con la dirección (p. ej. `http://192.168.1.50:8000/`).
4. Quien esté **en la misma red Wi-Fi** lo escanea con la cámara del celular y toca **▶**. La página muestra lo que suena y cuántas personas escuchan.
- Se transmite lo mismo que sale por el master. Cada persona tiene unos segundos de retraso respecto a las bocinas (normal en cualquier radio por internet).
- También funciona en VLC, en una bocina inteligente o en otra computadora: abre la dirección y agrega `stream.mp3` (o `stream.ogg` para Opus).
- Si los celulares no abren la página: comprueba que estén en la misma Wi-Fi (no en datos móviles) y que el cortafuegos de la computadora permita el puerto. Algunas redes de hoteles o «Wi-Fi de invitados» aíslan a los dispositivos entre sí; ahí no funciona.
- La página sale en el idioma del celular de cada persona (español o inglés).
- Puedes tener la radio local y la transmisión a Icecast/SHOUTcast al mismo tiempo. Desde la línea de comandos, `--radio` la enciende al abrir.

## 5 sexies quinquies. Pide-MX (el público pide canciones con QR)
Los invitados buscan en **tu** música desde su celular y piden canciones; tú decides qué suena. Sin internet, sin apps ni cuentas.
1. Abre la pestaña **🙋 Pide-MX** (en la interfaz táctil: **⋯ Más → 🙋 Pide-MX**).
2. Escribe el título que verán en el celular (p. ej. «Boda de Ana y Luis») y, si quieres, cambia el puerto (8090).
3. Pulsa **ENCENDER PIDE-MX** y muestra el **código QR** (en una pantalla, impreso en las mesas o en la pantalla del público).
4. Quien esté **en la misma Wi-Fi** lo escanea, escribe su nombre (opcional), busca por título o artista y toca **Pedir**. Puede votar ♥ por lo que pidieron otros; si pide algo que ya está en la lista, cuenta como voto.
5. En tu lista aparecen las peticiones ordenadas por votos, con quién la pidió y su mensaje. Para cada una:
   - **SIGUIENTE**: entra al Automix como la próxima canción. **+ COLA**: al final del Automix. **A** / **B**: la carga en ese deck.
   - **✕**: la rechaza (sólo quien la pidió lo ve).
   - Las canciones que **no están en tu biblioteca** (texto libre, marcadas con ✍) se **ACEPTAN** y se marcan como **TOCADA** a mano.
   - Cuando una petición suena en un deck, se marca sola como **tocada** y el público lo ve.
- **PAUSAR PETICIONES**: el público ya no puede pedir (sí votar); útil durante el vals o los discursos.
- **TEXTO LIBRE**: permite o no pedir canciones que no tienes.
- **DIRECTO AL AUTOMIX**: cada petición que sí tienes entra sola al final del Automix, sin que la aceptes.
- **MÁX.**: cuántas peticiones puede tener esperando cada persona (1, 2, 3 o 5). Además hay que esperar 30 s entre una petición y otra, para evitar abusos.
- En la barra superior, **🙋 PIDE · n** indica cuántas esperan. El público nunca ve las rutas de tus archivos, sólo título, artista y duración.
- **Idioma**: la página sale en el idioma del celular de cada invitado (español, o inglés para todos los demás). Si dejas el título de fábrica «Pide tu canción», en inglés aparece «Request your song».
- Funciona junto con la radio local (cada una tiene su propio QR y puerto). Desde la línea de comandos, `--requests` lo enciende al abrir.

## 5 sexies sexies. Asistente Jocker (qué tocar después y letras)
Te ayuda a elegir la siguiente canción con lo que hay en tu biblioteca, sin internet.
1. Abre la pestaña **🤖 Asistente** (en la interfaz táctil: **⋯ Más → 🤖 Asistente**).
2. Pon a sonar una canción: la lista **QUÉ TOCAR DESPUÉS** se actualiza sola. Si el Automix tiene cola, sugiere para después de la última canción de la cola.
3. Cada sugerencia tiene una calificación (0 a 100) y sus motivos: misma tonalidad o vecina en la rueda Camelot, cuánto hay que mover el pitch, mismo género, «de tus favoritas».
4. **SIGUIENTE** la manda al Automix como próxima, **+ COLA** al final, **A** / **B** la carga en un deck.
- **RUMBO**: **MANTENER** la energía, **SUBIR** (prefiere tempo más alto y +1/+2 en la rueda) o **BAJAR**.
- **AUTOMIX SIN FIN**: con el Automix encendido, cuando quedan menos de 2 canciones en la cola el asistente agrega la mejor sugerencia. Ideal para dejar la música sola durante la cena.
- Evita lo que ya sonó (historial reciente), lo que está en la cola y en los decks, y no pone dos seguidas del mismo artista.
- Funciona mejor con la biblioteca **analizada** (BPM y tonalidad); las pistas sin análisis cuentan como neutras.
- **LETRA DECK A / B**: busca la letra sincronizada de esa canción en **LRCLIB** (base libre y comunitaria; se envían sólo artista, título y duración) y la guarda como **.lrc** junto a la canción, o en la carpeta de datos de la app si la carpeta de la música es de sólo lectura. El deck la muestra al momento como karaoke. Si la canción no tiene artista en sus etiquetas, se toma del nombre del archivo («Artista - Título»).

## 5 sexies septies. Control remoto desde el celular
Pestaña **📱 Control remoto** (en la táctil: **Más → 📱 Control remoto**). Enciéndelo y escanea el código con la cámara de un celular o tableta en la **misma Wi-Fi**: se abre una página con los dos decks (play, cue, sync, 4 hot cues, loop, saltos, volumen y tempo), crossfader, master, Automix (encender, mezclar ya, saltar), grabación y los 8 pads del sampler. No hay que instalar nada.
- El código lleva un **PIN** de 4 cifras; sin él nadie puede controlar nada. **🔄 PIN NUEVO** lo cambia (los celulares que ya estaban conectados lo vuelven a pedir). Tras 5 PIN equivocados, esa dirección espera un minuto.
- Puerto 8092 (cámbialo si está ocupado). Puedes dejarlo encendido al abrir Jocker-MX.
- Ideal para moverte por la pista, controlar la música desde la barra o dejar que alguien de confianza lance el Automix.

## 5 sexies octies. Sandbox: ensayar sin que te oigan
Botón **SANDBOX** en la barra de arriba (o `Ctrl+B`, o una acción MIDI). Al entrar, el público sigue oyendo la mezcla tal como iba: los decks siguen sonando con los volúmenes, EQ, filtros y crossfader de ese momento. Tú, en audífonos, puedes mover todo, saltar, cargar otra pista y probar la transición.
- En audífonos oyes tu ensayo (con *Cue/Master* hacia master) o el PFL de cada canal, como siempre.
- Al salir, cada deck vuelve a la pista, la posición y los controles que está oyendo el público, sin cortes.
- Los efectos no pasan a la mezcla del público mientras estás en Sandbox; el volumen master sí se puede mover.

## 5 sexies nonies. Link y luces (Ableton Link, OS2L y DMX)
Pestaña **💡 Link y luces** (en la táctil: **Más → 💡 Link y luces**).
- **Ableton Link**: comparte el tempo y el compás con Ableton Live, otras apps de DJ, apps del celular y cajas de ritmos en la misma red, sin cables.
  - *Jocker-MX manda*: el deck que más suena marca el tempo y el compás de la sesión.
  - *Seguir a Link*: los decks con **LOCK** siguen el tempo y la fase de la sesión (otra app marca el tempo; también puedes escribirlo).
  - En la barra de arriba aparece **🔗 LINK** con el tempo y cuántas apps están conectadas.
- **OS2L**: manda cada beat con el BPM y la fuerza del golpe a tu programa de iluminación (Daslight/Sunlite, ONYX, Lightjockey…). Activa OS2L en ese programa y copia aquí su IP y puerto.
- **DMX por Art-Net**: maneja focos RGB directamente con un nodo Art-Net (o una consola que reciba Art-Net). Indica la IP del nodo (o `255.255.255.255` para toda la red), el universo, la dirección del primer foco, cuántos focos y si son de 3 canales (R G B) o 4 (dimmer R G B). Modos: **pulso** (destello en cada beat), **persecución** (un foco por beat), **colores** (cambia cada compás) y **fijo**, con brillo general y **apagón**.

## 5 septies. Interfaz táctil (teléfono, tableta y TV Box)
En Android se abre directamente la **interfaz táctil**. En la computadora puedes probarla con el botón **📱 TÁCTIL** de la barra superior; para volver, **⋯ Más → 🖥 Escritorio**. La elección se recuerda.
- **Pestañas de abajo**: **🎛 Decks**, **🎵 Música**, **🔁 Automix**, **🥁 Pads** (sampler), **🎤 Karaoke** y **⋯ Más** (video, en vivo, grabar, pantalla del público, MIDI y cambio a escritorio). La barra superior muestra AUTO, REC y EN VIVO cuando están activos (tócalos para ir a su panel).
- **Decks**: arrastra la forma de onda con el dedo para hacer **scratch**; toca la franja fina de abajo para saltar a esa parte. **CUE** (mantén pulsado para escuchar desde el cue), **▶/❚❚**, **SYNC** (mantén pulsado para el sync fijo), hot cues **1–4** (toca para fijar o saltar; mantén pulsado para borrar) y **LOOP 4** (mantén pulsado: loop de 8 o la mitad). Encima de los pads elige su modo:
  - **CUES**: hot cues 1–4 y LOOP 4.
  - **LOOP**: ◀◀/▶▶ saltan 4 beats; **½**, **1**, **4**, **8** y **×2** fijan o cambian el loop (toca el activo para salir).
  - **FX**: ECO, REV (reverb), FLA (flanger), PHA (phaser), CRU (crusher) y GAT (gate); toca para encender/apagar. En pantallas anchas aparece el fader de mezcla del efecto.
  - **STEMS**: VOZ, BAT, BAJO y MEL encienden o apagan cada parte; **ACAP** deja sólo la voz e **INST** la quita. Mientras la IA separa la canción verás «⏳ %»; si no se separó, toca una parte para empezar. Abajo, el **tempo** con **−/+** para empujar el ritmo y el botón de porcentaje: toca para **key lock**, mantén pulsado para volver a 0. En teléfonos en horizontal la fila de tempo se oculta para dar espacio.
- **Mezclador**: agudos, medios, graves y filtro de cada deck (arrastra hacia arriba o abajo; doble toque para centrar), volumen de cada deck y crossfader (doble toque en cualquier fader para volver a su valor normal).
- **Automix**, **Pads** y **Karaoke** tienen su versión táctil: botón grande de encendido del Automix con estilo y duración de la mezcla y la cola con ▲▼✕; 8 pads grandes (mantén pulsado un pad para cambiar su modo: una vez, bucle o mantener) con volumen y PARAR; y en karaoke la vista previa, el **TONO** −/+, la pantalla del público 📺, «SIGUIENTE» y la rotación con el tono de cada cantante (mantén pulsado un nombre para cambiarlo).
- **Música**: mantén pulsada una canción para ver sus acciones: cargar en A o B, Automix (al final o a continuación), **🎤 Karaoke…** (agrega un cantante con esa canción) y agregarla a una lista (o crear una nueva). Busca por título, artista o BPM; elige vista (Todo, Historial, Más tocadas, Recientes o tus listas). Toca una canción para cargarla en el deck libre, o usa **A**, **B** o **+** (cola del Automix). **📁** elige la carpeta y **⚡** analiza BPM y tonalidad.
- **Vertical**: deck A arriba, mezclador en medio y deck B abajo. **Horizontal**: deck A, mezclador y deck B lado a lado.

**Con el control remoto (Android TV / TV Box)**: las **flechas** mueven el recuadro blanco de un botón a otro; **OK** pulsa. Sobre un fader, las flechas en su dirección lo mueven y OK lo devuelve a su valor normal. **Atrás** vuelve a los decks; en los decks, pulsa **Atrás dos veces** para salir. Jocker-MX aparece en el lanzador de Android TV y mantiene la pantalla encendida mientras está abierto.

## 6. Grabar tu mezcla
Pulsa **REC** en la barra superior (o `Ctrl+R`). El punto rojo parpadea y verás el tiempo y cuántas pistas van. Al detenerla, en la carpeta **Música/Jocker-MX Grabaciones** quedan tres archivos con la fecha y hora:
- `Mezcla … .wav`: tu mezcla completa en WAV de 24 bits (lo que sale por el master, con efectos y sampler).
- `Mezcla … .txt`: la **lista de canciones** con el minuto en que entró cada una.
- `Mezcla … .cue`: hoja CUE para quemar un CD o dividir la mezcla en pistas con otros programas.
Un WAV de 24 bits ocupa unos 17 MB por minuto (alrededor de 1 GB por hora).

### Grabar el video del set (MP4)
Para tener el video de tu presentación (lo mismo que ve el público: karaoke, videos con su efecto o visuales, con la canción y tu nombre, más tu cámara si la encendiste) **sin transmitir a ningún lado**:
1. Abre la pestaña **📹 Video en vivo** (en la interfaz táctil: **⋯ Más → 📹 Video en vivo**) y elige la calidad (480p, 720p o 1080p y 24/30/60 cuadros por segundo).
2. Pulsa **⏺ SÓLO GRABAR VIDEO (MP4, sin internet)**. En la barra superior aparece **⏺ GRABANDO VIDEO**.
3. Pulsa **DETENER GRABACIÓN** al terminar. El archivo `Jocker-MX video <fecha y hora>.mp4` queda en la carpeta de grabaciones.
- Es un MP4 normal (H.264 + AAC) que se abre en cualquier teléfono, QuickTime, Windows, VLC y editores de video, y se puede subir directo a YouTube o redes.
- Se guarda en bloques de 2 s: si se va la luz o se cierra la app, el video sigue sirviendo hasta ese momento.
- Puedes grabar el audio en WAV con **REC** al mismo tiempo, si quieres la mezcla en máxima calidad aparte.
- Desde la línea de comandos: `--stream-record archivo.mp4` empieza a grabar al abrir.

## 7. Controladores MIDI
1. Conecta tu controlador por USB. En la barra superior el botón **MIDI** se pone verde y muestra cuántos dispositivos hay; el punto parpadea con cada mensaje recibido.
2. Pulsa **MIDI** para abrir los ajustes. Junto a cada acción pulsa **Aprender** y mueve el control de tu equipo: queda asignado.
3. Para el **plato**: asigna «Plato (jog)» girándolo y «Toque del plato» tocando su superficie. Con el plato tocado hace *scratch*; girando el aro, empuja o frena. Si el scratch va muy rápido o lento, ajusta **Pasos por vuelta**.
4. El mapeo se guarda automáticamente (`mapeo-midi.json`) y se recuerda al volver a abrir la app.
- **Plantillas**: al conectar uno de estos controladores la app ofrece cargar su plantilla: Pioneer DDJ-400, DDJ-FLX4, DDJ-200, DDJ-SB2 y DDJ-SB3; Numark Mixtrack Platinum FX, Mixtrack Platinum, Mixtrack Pro FX, Mixtrack (Pro) 3, Party Mix y Mixstream Pro; Hercules DJControl Inpulse 300 y Starlight; Denon DJ MC4000, MC6000MK2 y MC7000; Reloop Mixage. Todas están en **beta**: se hicieron a partir de los mapeos públicos de Mixxx y no se han probado con cada equipo; traen lo principal (play, cue, sync, plato, faders, EQ, filtro, hot cues, loops) y una **capa SHIFT** (con SHIFT: cue → volver al inicio, sync → key lock, hot cue → borrarlo, loop ½/×2 → saltar atrás/adelante). Si algo no responde, corrígelo con **Aprender** y exporta tu mapeo para compartirlo. Con los pads en modo **SLICER**, los botones de hot cue del controlador tocan los tramos del slicer. También hay una para **teclados y pads genéricos** (notas 36-43 = pads del sampler, 44-51 = hot cues A y B).
- **Importar… / Exportar…**: guarda tu mapeo en un archivo `.json` para respaldarlo o compartirlo con otros DJ, y carga el de alguien más.
- **Plato**: si el plato gira al revés o a saltos, prueba **Complemento a dos** o **Centrado en 64** (según la marca); **Automático** sirve para la mayoría.
- **Luces del controlador**: los botones y pads asignados se encienden según el estado (play, cue, sync, key lock, PFL, hot cues guardados, loops, efectos, stems, Automix, grabación).
- Los faders y perillas de **14 bits** (más finos) se reconocen solos: basta con aprender el control una vez.
- **Capa SHIFT**: aprende la acción *SHIFT* (sección «Controlador») en el botón SHIFT de tu equipo. Mientras lo mantienes pulsado, cada botón hace su segunda función. Para aprender una función de la capa, enciende **CAPA SHIFT** junto a la ayuda (o mantén SHIFT al pulsar **Aprender**): la asignación aparece como «SHIFT + …». Si un botón no tiene nada en la capa SHIFT, hace lo mismo que sin SHIFT.
- **Controladores HID** (los que no son MIDI, como algunos Traktor, Rane o Hercules): en **EQUIPOS HID** aparecen los conectados; enciende **USAR** y aprende sus botones, perillas y platos igual que los MIDI (aparecen como «HID 1 · botón 12»). Los platos se reconocen al aprender *Plato (jog)*. En Linux puede hacer falta una regla `udev` que dé permiso de lectura a `/dev/hidraw*`. No está disponible en Android.

### Vinilos de control (DVS)
Usa tus tocadiscos o CDJ con discos de control para mover las pistas de Jocker-MX.
1. Conecta los tocadiscos a una **tarjeta de audio con dos entradas estéreo** (tocadiscos 1 → entradas 1-2 → deck A; tocadiscos 2 → entradas 3-4 → deck B). Con una sola entrada estéreo funciona el deck A. Usa la entrada de línea (o phono si tu tarjeta tiene previo).
2. Pulsa **MIDI** en la barra superior → **💿 Vinilos de control (DVS)**.
3. Elige la **entrada de audio** y el **disco de control**: **Serato** (1 kHz) o **Traktor** (2 kHz).
4. Pulsa **ENCENDER DVS**, carga una canción en el deck y pon la aguja: la barra de **señal** se pone verde y el disco de la pantalla gira con el tuyo.
- El disco manda: a 33⅓ la pista va a su velocidad normal, el pitch del tocadiscos la acelera o la frena, hacia atrás retrocede y con la mano haces scratch.
- Al **levantar la aguja**, la pista se queda donde estaba; al volver a ponerla, sigue desde ahí (modo relativo).
- **Modo ABSOLUTO** (beta): la posición del disco manda. Si pones la aguja al minuto 3 del vinilo, la pista salta al minuto 3. Funciona con los discos **Serato CV02 (lado A)** y **Traktor MK2 (lado A)**. Enciende **ABSOLUTO** en la pestaña DVS; en **POSICIÓN** verás «leída del disco» cuando la aguja manda. Si la señal es mala, sigue en modo relativo hasta volver a leerla. Aún no se ha probado con vinilos reales: si la posición se ve mal, apágalo.
- Si la pista va al revés, pulsa **Invertir izquierda/derecha** (los cables están cruzados).
- **Controla el deck**: desactívalo para usar ese deck con el ratón o el controlador mientras el otro va con vinilo. Un tocadiscos sin disco no toma el control de su deck.
- Desde la línea de comandos, `--dvs` lo enciende al abrir y `--panel dvs` abre esta pestaña.

## Android
- Instala el archivo `.apk` (Ajustes → permitir instalar apps de orígenes desconocidos para tu navegador o administrador de archivos).
- Al abrirla por primera vez, acepta el permiso de **música y audio**; la biblioteca usa la carpeta **Music** del dispositivo.
- Se abre con la **interfaz táctil** (ver sección 5 septies), en teléfono, tableta o TV Box.
- Las grabaciones se guardan en la carpeta privada de la app.

## 8. Atajos de teclado
Pulsa **F1** (o `?`) para ver esta lista dentro de la app. Con 4 decks, los atajos de deck actúan sobre los decks que se ven (izquierda = A o C, derecha = B o D).

| Tecla | Acción |
|---|---|
| `Q` / `P` | Play/pausa deck izquierdo / derecho |
| `W` / `O` | Sync |
| `1 2 3 4` / `7 8 9 0` | Hot cues 1-4 (o tramos del slicer) del deck izquierdo / derecho |
| `A` / `L` | Loop de 4 beats |
| `E` / `I` | Reversa |
| `S` / `K` | Slip |
| `R` / `U` | Freno |
| `Shift+R` / `Shift+U` | Backspin |
| `Shift+S` / `Shift+K` | Pads: hot cues ↔ slicer |
| `Shift+Q` / `Shift+O` | Acapella (sólo voz) |
| `Shift+W` / `Shift+P` | Instrumental (sin voz) |
| `←` / `→` | Mover el crossfader |
| `Shift+←` / `Shift+→` | Con 4 o más decks: pasar al siguiente deck del lado izquierdo (A → C → 5…) / derecho (B → D → 6…) |
| `Z X C V B N M ,` | Pads 1-8 del sampler |
| `Ctrl+R` | Iniciar / detener la grabación |
| `Ctrl+M` | Encender / apagar el Automix |
| `Ctrl+Intro` | Automix: mezclar en el siguiente compás |
| `Ctrl+K` | Karaoke: siguiente cantante |
| `Ctrl+T` | Abrir/cerrar el micrófono |
| `Ctrl+B` | Entrar / salir del Sandbox |
| `Ctrl+L` | Cambiar el idioma (español / inglés) |
| `Ctrl +` / `Ctrl −` / `Ctrl 0` | Agrandar / achicar / restablecer la interfaz (en Mac, `⌘`). La interfaz ya se ajusta sola al tamaño de la ventana |
| `F1` | Ayuda de atajos |

## 8 bis. Idioma
La interfaz está en **español** e **inglés**. Al abrirla por primera vez usa el idioma de tu sistema (si no es español, inglés). Para cambiarlo:
- Escritorio: botón **ES / EN** en la barra superior.
- Táctil: **⋯ Más → 🌐 English / Español**.
El cambio es inmediato y se recuerda. Algunos datos que ya estaban en pantalla (por ejemplo el nombre de la tonalidad de una pista cargada) se actualizan al cargar la siguiente pista.

## 9. Solución de problemas
- **"Sin dispositivo de audio"**: el sistema no encontró tarjeta de sonido; la interfaz funciona pero en silencio. Conecta una salida de audio y elígela con un clic en 🔊 (barra superior).
- **Se oyen cortes o chasquidos**: clic en 🔊 y sube el bloque (512 o 1024). Cierra otros programas pesados; en Windows, usa el plan de energía «Alto rendimiento».
- **No oigo los audífonos del controlador**: clic en 🔊 y elige la tarjeta del controlador; si tiene 4 salidas, los audífonos salen por 3-4 (aparece 🎧). Con tarjetas estéreo usa **SPLIT** y un cable divisor.
- **El controlador no responde**: comprueba que el botón **MIDI** de arriba esté verde (si no, desconéctalo, vuelve a conectarlo y espera unos segundos). Si la plantilla beta no mueve algún control, asígnalo con **Aprender**.
- **El DVS no tiene señal**: revisa que el tocadiscos esté en la entrada correcta, sube la ganancia de la tarjeta y, si la pista va al revés, usa **Invertir izquierda/derecha**.
- **Los celulares no abren Pide-MX, la radio o el control remoto**: deben estar en la misma Wi-Fi que la computadora (no en datos móviles) y el cortafuegos debe permitir el puerto (8090, 8000 y 8092).
- **Una pista no carga**: se leen MP3, WAV, FLAC, OGG, AAC/M4A y AIFF. Los archivos con protección de copia (DRM, p. ej. compras antiguas de iTunes o descargas de Apple Music/Spotify) no se pueden abrir. En Linux, AAC/M4A requiere las bibliotecas de FFmpeg (se instalan con el paquete). En Android, por ahora, sólo MP3, WAV, FLAC y OGG.
- **Linux: la app no abre o se queda colgada sin ventana** (versiones 1.0 a 1.1.2): actualiza a la 1.1.3.
- **macOS dice que no puede abrir la app**: intenta abrirla una vez, luego ve a *Ajustes del Sistema → Privacidad y seguridad* y pulsa **Abrir de todos modos** (pasa con las compilaciones que no están notarizadas por Apple; las oficiales lo estarán en cuanto el proyecto configure sus certificados).

## 9 bis. Actualizaciones y reportes de fallos
- Una vez al día Jocker-MX revisa si hay una versión nueva (sólo pregunta el número de versión a GitHub; no envía datos tuyos). Si la hay, aparece un aviso abajo a la derecha con **Descargar** (el instalador de tu sistema), **Más tarde** u **Omitir esta**. Clic en el número de versión (arriba a la izquierda) para **buscar actualizaciones** al momento o apagar los avisos.
- Si la app se cierra por un error, guarda un **reporte** en tu equipo (carpeta de datos → `fallos/`) con la pila de llamadas y los últimos mensajes. Al abrir de nuevo te lo muestra para **copiarlo** o **reportarlo en GitHub**; nada se envía sin que tú lo hagas. El registro de cada sesión queda en `registro/jocker-mx.log`.

## 10. Después de la 1.0
Probar con equipos reales las plantillas beta (y su capa SHIFT), los controladores HID y el DVS absoluto; plantillas listas para equipos HID; plugins LV2 y VST3 y ventanas propias de los plugins; guardar stems en disco y transcripción automática de letras. Ver el [plan de trabajo](04-PLAN-DE-TRABAJO.md).
