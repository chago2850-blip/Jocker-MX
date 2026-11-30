<p align="center">
  <img src="assets/logo/jocker-mx-hero.png" alt="Jocker-MX" width="100%">
</p>

<h1 align="center">Jocker-MX</h1>
<p align="center"><b>Free DJ software for audio, video, karaoke and AI stems</b><br>
Windows · Linux · macOS · Android — <a href="LICENSE">GPL-3.0-or-later</a><br>
<a href="README.md">Español</a> · English</p>

---

**Jocker-MX** is an open-source DJ application that aims to offer **the same features as VirtualDJ 2026**, including the ones that need a PRO or Business license there (any controller, professional use, advanced AI, no watermarks), but **free, open and on four platforms**.

The interface is available in **Spanish and English**: it follows your system language, and the **ES/EN** button in the top bar (or **More → 🌐** on the touch interface) switches it on the fly.

<p align="center"><img src="assets/screenshots/jocker-mx-dvs.png" alt="Control vinyl (DVS)" width="100%"></p>

## What already works
- **Decks and mixer**: 2 to 99 decks (C, D and beyond as layers, like 4-channel controllers; crossfader curves, per-deck crossfader assignment and an external-mixer mode that sends each deck to its own output pair) (MP3, WAV, FLAC, OGG, AAC/M4A, AIFF, MIDI/KAR and video), automatic BPM, beatgrid and key detection (Camelot), pitch up to ±100 %, key lock, SYNC and LOCK, CDJ-style CUE, 8 hot cues, loops, beat jump, reverse, slip mode, brake, backspin, censor and slicer pads, scratch on a virtual platter, 3-band EQ with kill, filter, headphone cue (PFL or SPLIT), limiter and 3-band waveforms.
- **AI stems**: vocals, drums, kick, bass and melody separated on your own computer; acapella and instrumental in one click.
- **Library**: SQLite database, incremental folder scan, tags, accent-insensitive search with `bpm:` and `key:` filters, history, most played, playlists and beatgrid editing.
- **Automix**: a queue that mixes itself in time with the beat, with structure detection (intro, body, break, drop, outro), transition styles (blend, filter, echo, cut) and an event scheduler.
- **Jocker Assistant**: suggests **what to play next** from your own library, offline (compatible key, close tempo, genre, your favorites, no repeats), to keep, raise or lower the energy; **Endless Automix** fills the queue by itself; downloads **synced lyrics** for karaoke from LRCLIB.
- **Karaoke**: CD+G (MP3+G), LRC and **MIDI karaoke (.kar)** with its own General MIDI synthesizer, pitch per singer, singer rotation, background music between singers and an audience screen.
- **Video and visuals**: video in the decks following the audio, video mixing with the crossfader, visuals driven by the music and video effects for the audience screen.
- **Live**: Icecast/SHOUTcast radio, **live video to YouTube, Facebook and Twitch** (RTMP/RTMPS) with your webcam on top, **MP4 recording of the set**, a **local radio** over Wi-Fi with a QR code, and a WAV recording of the mix with its track list.
- **DJ microphone** with talkover, low cut, noise gate, compressor and MC echo.
- **Pide-MX**: the crowd scans a QR code, searches your music from their phones and **requests songs**; they vote and you send them to Automix or a deck.
- **Controllers**: any USB MIDI controller with **MIDI learn** for 65 actions plus a **SHIFT layer**, **HID controllers** learned the same way, **17 ready-made beta templates** offered automatically when the device is plugged in (Pioneer DDJ-400/FLX4/200/SB2/SB3, Numark Mixtrack Platinum FX/Platinum/Pro FX/Pro 3, Party Mix, Mixstream Pro, Hercules Inpulse 300/Starlight, Denon MC4000/MC6000MK2/MC7000, Reloop Mixage; converted from Mixxx's community mappings and not yet tested on every unit) plus generic pads, **button lights**, 14-bit faders and mapping **import/export**.
- **Control vinyl (DVS)**: turntables or CDJs with **Serato** (1 kHz) or **Traktor** (2 kHz) control records move the tracks: speed, direction and scratching, plus a beta **absolute mode** (Serato CV02, Traktor MK2) where the needle sets the position.
- **CLAP effect plugins** on each deck, with their parameters as knobs.
- **Touch interface** for phones, tablets and TV boxes (remote control), in landscape and portrait.
- **Cue points (POI)**: **16 hot cues per track** on two pad pages, each with its own name and color, plus **saved loops** per track.
- **Import from Rekordbox, Traktor and Serato**: tracks, beatgrids, cues, named/colored hot cues, loops, play counts, ratings and playlists (Rekordbox XML, Traktor `collection.nml`, Serato `_Serato_` crates), without duplicating or overwriting your own edits.
- **Smart folders and advanced search**: saved searches with `genre:`, `artist:`, `year:`, `plays:`, `rating:`, `added:30d`, `played:7d`, `notplayed:3m` and `-word`.
- **Fluid BeatGrid and BPM Stabilizer** for variable-tempo tracks (live drums, old records): a beat map for sync, loops and quantize, and a stabilizer that plays them at a steady tempo.
- **Sandbox**: rehearse your next mix in the headphones while the crowd keeps hearing the current one (`Ctrl+B`).
- **Ableton Link, OS2L and DMX over Art-Net** (**💡 Link & lights** tab), and **SRT** live video streaming besides RTMP.
- **Remote control from a phone**: scan a QR code (PIN-protected) to drive the decks, crossfader, Automix, recording and sampler from any browser on the same Wi-Fi.
- **Update notices and crash reports**: a daily check for new versions (can be turned off) and local crash reports you can copy or file as a GitHub issue.

## Install
Download the installer for your system from [Releases](https://github.com/chago2850-blip/Jocker-MX/releases) (built automatically by GitHub Actions):

| System | File |
|---|---|
| macOS 12+ (Apple Silicon and Intel) | `.dmg` — drag the app to Applications. If macOS won't open it (build without notarization): open it once, then *System Settings → Privacy & Security → Open Anyway* |
| Windows 10/11 | `.exe` installer or portable `.zip` |
| Ubuntu 24.04+ / Debian 13+ | `.deb` → `sudo apt install ./jocker-mx_*.deb` |
| Fedora 40+ | `.rpm` → `sudo dnf install ./jocker-mx-*.rpm` |
| Android 9+ (ARM64) | `.apk` (alpha; designed for tablets in landscape) — allow installing unknown apps |

## Build from source
```bash
# Requirements: CMake ≥ 3.21, a C++20 compiler, Qt 6.4+ (Quick, QuickControls2, Concurrent, Sql, Network)
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/jx-tests            # engine tests
tools/smoke-ui.sh build/jocker-mx   # opens every panel in Spanish and English and checks for QML errors
./build/jocker-mx           # run
```
The stems model is not stored in the repository (78 MB); see [README.md](README.md#compilar-desde-el-código) for the command that generates it. Without it the app works the same, just without stems.

## Translating
The original text is Spanish. Each language is a JSON dictionary in `resources/i18n/` (`"Spanish text": "translation"`); `en.json` is the English one. To add a language, copy `en.json`, translate the values and add the file to `CMakeLists.txt`. The `[30]` test fails if any text in the interface is missing from the dictionary.

## Documentation
**Version 1.0 "Jocker" is out**: download it from [Releases](https://github.com/chago2850-blip/Jocker-MX/releases). The [user manual is available in English](docs/en/USER-MANUAL.md); the roadmap and architecture docs in [docs/](docs/) are in Spanish.

## License
Copyright © 2026 Santiago Miguel and Jocker-MX contributors. Distributed under the [GNU GPL v3.0 or later](LICENSE).

Jocker-MX is an independent project, unrelated to Atomix Productions. "VirtualDJ" and other trademarks mentioned belong to their respective owners and are mentioned only for descriptive and compatibility purposes.
