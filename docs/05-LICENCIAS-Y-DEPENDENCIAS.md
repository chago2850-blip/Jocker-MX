# 05 · Licencias, dependencias y funciones "con licencia"

## 1. Licencia del proyecto
Jocker-MX se distribuye bajo **GNU General Public License v3.0 o posterior** (`GPL-3.0-or-later`). Todo archivo fuente llevará la cabecera SPDX:
```
// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
```

## 2. Cómo se resuelven las funciones que en VirtualDJ requieren licencia
| Función con licencia en VirtualDJ | Situación en Jocker-MX |
|---|---|
| Uso profesional (cobrar por tocar) | Permitido siempre (la GPL no restringe el uso) |
| Cualquier controlador / definiciones personalizadas | Libre, sin activación ni límite de dispositivos |
| Quitar/cambiar logo en video, sin *audio drop* | Nunca hay marca de agua ni *drop*; logo personalizable |
| IA avanzada (asistente, letras de cualquier canción) | Libre, ejecutada localmente con modelos abiertos |
| Almacenamiento de podcasts | Autoalojado (Jocker Cloud) o el servicio que elija el usuario |
| Licencias multiusuario (Business) | Perfiles ilimitados, instalación en cualquier número de equipos |
| Soporte prioritario | Comunidad + posibilidad de soporte comercial ofrecido por terceros (permitido por la GPL) |
| Catálogos y streaming (iDJPool, Digitrax, VJ-Pro, TIDAL, Deezer, SoundCloud, Beatport, Beatsource) | **No pueden regalarse**: son contenidos de terceros. Se ofrecen como conectores con API oficial cuando el proveedor lo autorice, usando la suscripción del propio usuario |

## 3. Dependencias previstas y compatibilidad con GPL-3.0+
| Componente | Licencia | ¿Compatible? | Notas |
|---|---|---|---|
| Qt 6 | LGPL-3.0 / GPL-3.0 | Sí | Al ser Jocker-MX GPL-3.0+, puede usarse la opción GPL de Qt en todas las plataformas (incluida Android) |
| FFmpeg | LGPL-2.1+ / GPL-2.0+ | Sí | Puede compilarse en modo GPL; evitar `--enable-nonfree` |
| Rubber Band (incluido en `third_party/`) | GPL-2.0+ | Sí | Key lock desde la versión 0.1 |
| SoundTouch | LGPL-2.1 | Sí | |
| qm-dsp | GPL-2.0+ | Sí | |
| libKeyFinder | GPL-3.0 | Sí | |
| Chromaprint | LGPL-2.1 | Sí | |
| libebur128 | MIT | Sí | |
| Modelo Spleeter 4 stems (Deezer) | MIT | Sí | Pesos convertidos al formato propio `jx-stems-4.bin` con `tools/export_stems_model.py` |
| Eigen 3.4 (incluido en `third_party/`) | MPL-2.0 | Sí | Álgebra lineal del motor de inferencia de stems (compilado con `EIGEN_MPL2_ONLY`) |
| libopus 1.5.2 (incluido en `third_party/opus`, sólo C genérico) | BSD-3-Clause | Sí | Codificador Opus para la transmisión en vivo (y decodificador en las pruebas) |
| Shine (incluido en `third_party/shine`) | LGPL-2.0-or-later | Sí | Codificador MP3 de punto fijo para la transmisión en vivo |
| QR Code generator de Nayuki (incluido en `third_party/qrcodegen`) | MIT | Sí | Código QR de la radio local |
| OpenH264 2.5.0 de Cisco (incluido en `third_party/openh264`, sólo el codificador, sin ensamblador) | BSD-2-Clause | Sí | Video H.264 para el video en vivo (RTMP) |
| FAAC 2.2 (incluido en `third_party/faac`, sólo libfaac) | LGPL-2.1-or-later | Sí | Audio AAC-LC para el video en vivo (RTMP) |
| HIDAPI 0.15.0 (incluido en `third_party/hidapi`, sólo Windows y macOS; en Linux se usa código propio sobre hidraw) | BSD-3-Clause (elegida entre sus licencias GPL-3.0/BSD/HIDAPI) | Sí | Controladores HID |
| Cabeceras CLAP 1.2.2 (incluidas en `third_party/clap`) | MIT | Sí | Cargar plugins de efectos CLAP |
| OpenSSL 3 para Android (KDAB/android_openssl, se descarga al compilar el APK) | Apache-2.0 | Sí | TLS para `rtmps://` (Facebook) en Android |
| Qt Network / Qt Multimedia | LGPL-3.0 | Sí | Conexión con Icecast/SHOUTcast y RTMP/RTMPS; video y decodificador de respaldo |
| ONNX Runtime | MIT | Sí | Proveedores CUDA/TensorRT usan bibliotecas propietarias de NVIDIA: opcionales, cargadas en tiempo de ejecución, nunca incluidas |
| llama.cpp / whisper.cpp | MIT | Sí | |
| Piper TTS | GPL-3.0 | Sí | Verificar licencia de cada voz |
| SQLite | Dominio público | Sí | |
| TagLib | LGPL-2.1 / MPL-1.1 | Sí | |
| RtMidi / hidapi | MIT / BSD | Sí | |
| miniaudio (incluido en `third_party/`) | Dominio público / MIT-0 | Sí | E/S de audio y decodificación MP3/WAV/FLAC desde la versión 0.1 |
| Ableton Link 4.1.1 (incluido en `third_party/link`, sólo cabeceras) | GPL-2.0-or-later (o comercial) | Sí | Tempo compartido por la red local |
| Asio 1.38.2 independiente (incluido en `third_party/link/modules/asio-standalone`) | BSL-1.0 | Sí | Red de Ableton Link |
| libsrt 1.5.7 de Haivision (incluido en `third_party/srt`, sin cifrado) | MPL-2.0 | Sí | Transmisión de video por SRT |
| libshout | LGPL-2.0+ | Sí | |
| projectM | LGPL-2.1 | Sí | Revisar licencia de cada paquete de presets |
| Oboe | Apache-2.0 | Sí (con GPL-3.0) | |
| CLAP | MIT | Sí | |
| VST3 SDK | MIT (desde v3.8, oct-2025) | Sí | |
| ASIO SDK | GPL-3.0 (opción abierta desde oct-2025) | Sí | Seguir las pautas de marca "ASIO" |
| LV2 / lilv | ISC | Sí | |
| Decodificador de timecode (xwax) | GPL | Sí | |
| Mapeos de Mixxx (importación) | GPL-2.0+ | Sí | Conservar créditos |
| NDI SDK | Propietario | **No** | Sólo como plugin separado opcional, nunca en la distribución principal |
| Bibliotecas de conectores de streaming propietarias | Propietario | **No** | Sólo APIs HTTP públicas/autorizadas |

> **Nota sobre H.264 y AAC.** Las licencias de OpenH264 y FAAC permiten distribuir su código con Jocker-MX (GPL-3.0-or-later). La licencia de patentes que Cisco paga por H.264 cubre sólo sus binarios oficiales, no el código compilado por terceros; en algunos países el uso comercial de H.264/AAC puede requerir licencias de patentes (MPEG LA / Via LA). Las plataformas de transmisión (YouTube, Facebook, Twitch) exigen estos formatos.

## 4. Modelos de IA y datos
- Sólo se distribuyen pesos con licencia compatible (MIT, Apache-2.0, BSD, CC-BY, CC0, GPL). Modelos con cláusulas **no comerciales** (p. ej. CC-BY-NC) **no** se incluyen.
- Cada modelo tendrá una "tarjeta de modelo" en `models/` con origen, datos de entrenamiento, licencia, hash y métricas.
- Datos de entrenamiento propios: conjuntos con licencia que permita el uso, contenido CC y donaciones con consentimiento.

## 5. Marcas y "clean room"
- "VirtualDJ", "VDJScript", "Stems 2.0", "ScratchDNA", "AIPrompt", "ShoutOut" y demás son marcas o nombres de Atomix Productions; Jocker-MX usa nombres propios (JockerScript, ScratchSeq, Asistente Jocker, etc.).
- No se copian código, binarios, skins, gráficos, sonidos, efectos, textos ni manuales de VirtualDJ. La compatibilidad (p. ej. importar `database.xml`) se basa en interoperabilidad de formatos de datos del usuario.
- Los nombres de marcas de hardware sólo se usan para indicar compatibilidad.

## 6. Herramientas de cumplimiento
- `reuse lint` en CI (especificación REUSE).
- SBOM en formato SPDX/CycloneDX generado en cada versión.
- Archivo `THIRD_PARTY_NOTICES.md` en cada instalador.
