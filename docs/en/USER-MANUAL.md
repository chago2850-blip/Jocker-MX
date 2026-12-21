# User manual — Jocker-MX 1.1

*Versión en español: [06-MANUAL-DE-USUARIO.md](../06-MANUAL-DE-USUARIO.md).* The interface follows your system language; switch between Spanish and English at any time with the **ES / EN** button in the top bar (touch UI: **⋯ More → 🌐 English / Español**) or `Ctrl+L`.

## 0. Install
Download the file for your system from [Releases](https://github.com/chago2850-blip/Jocker-MX/releases):
- **Windows 10/11**: `.exe` installer (or portable `.zip`). If Windows shows "Windows protected your PC", click **More info → Run anyway** (this happens while the installer has no digital signature).
- **macOS 12+**: `.dmg`; drag Jocker-MX to Applications. If macOS won't open it, go to *System Settings → Privacy & Security → Open Anyway*.
- **Linux**: `.AppImage` for any distribution (recommended: make it executable with right-click → *Properties* → *Allow executing*, or `chmod +x jocker-mx-*.AppImage`, and open it), portable `.tar.gz` (open `Jocker-MX/AppRun`), `.deb` (Ubuntu/Debian: `sudo apt install ./jocker-mx_*.deb`) or `.rpm` (Fedora: `sudo dnf install ./jocker-mx-*.rpm`).
- **Android 9+**: `.apk` (allow installing apps from unknown sources).

## 1. First start
1. Open **Jocker-MX**. The top bar shows your sound card, sample rate, latency and number of output channels. **Click it (🔊)** to pick another sound card (for example your controller's, to use its headphone output) and the buffer size: lower latency makes scratching more responsive; if you hear dropouts or clicks, raise it. It applies immediately and is remembered.
2. Click **📁 Folder…** (bottom) and choose where your music is. **MP3, WAV, FLAC, OGG, AAC/M4A and AIFF** are supported, plus video and MIDI karaoke files.
3. Load a track with the **A** or **B** buttons on each row, by **double-clicking** (it goes to the free deck) or by **dragging** it onto a deck. You can also drag files from your file manager.
4. When loaded, the track is **analyzed** (BPM, beatgrid, key and waveform). The BPM is saved and shown in the browser.

## 2. The decks
| Control | What it does |
|---|---|
| **▶ / ❚❚** | Play / pause |
| **CUE** | While playing: returns to the cue point and stops. Stopped elsewhere: sets the cue there. Stopped on the cue: **hold** to preview, release to return |
| **SYNC** | Matches tempo and aligns the beats with the other deck (with 4 decks, with the loudest deck that is playing) |
| **LOCK** | Permanent sync: follows the other deck's tempo changes |
| **KEY** | *Key lock*: change tempo without changing pitch |
| **Q** | Quantize: cues and loops land exactly on the beat |
| **±8 %** | Changes the pitch fader range (8, 16, 25, 50, 100 %) |
| **Pitch fader** | Up = slower, down = faster. Double-click = 0 % |
| **− / +** | Temporary nudge to fix the phase by hand |
| **Platter** | Drag the **center** to *scratch*; drag the **rim** to nudge; the mouse wheel jumps ¼ beat |
| **HOT CUE 1-8** | Click: sets the hot cue (if empty) or jumps to it. **Right-click**: deletes it. Saved per track. Click the word **HOT CUE** to switch the pads to **SLICER** |
| **SLICER 1-8** | The 8-beat phrase the track is in is split into 8 slices (the one playing lights up). **Hold** a pad to repeat that beat; **release** and the track carries on where it would have been, in time |
| **REV** | Reverse: the track plays backwards until you turn it off |
| **SLIP** | With SLIP on, scratch, loop or reverse: the track keeps running "underneath" and, when you let go, continues where it would have been. It lights up while a return is pending |
| **BRAKE** | Stops the track like a turntable being switched off (▶ during the brake = keep playing) |
| **⟲ SPIN** | *Backspin*: the platter spins back fast and stops |
| **CENSOR** | Reverse while held; when released the track continues in time (to cover a swear word) |
| **LOOP ½…16** | Auto loop of N beats (click again to exit). **÷2 / ×2** shorten or lengthen it. **◀ / ▶** jump 4 beats |
| **Overview** | Click or drag to go anywhere in the track |

The **large waveforms** (top) show lows in magenta, mids in gold and highs in cyan, with beat lines (brighter on each bar), cues and loops. Drag them to scratch finely; the mouse wheel zooms.

### Track sections (structure)
When a track with a BPM is loaded, Jocker-MX recognizes its parts bar by bar and draws them as a colored strip below the overview: **Intro** (cyan), **Body** (blue), **Break** (green), **Drop** (pink) and **Outro** (gold). The current section's name appears next to the beat indicator.
- **Click a color** to jump to the start of that section. If the track is playing and quantize (**Q**) is on, it keeps the position within the bar so you don't lose the beat.
- Detection uses the energy and bass of each bar, so it works best with electronic, pop and urban music with a clear structure. If the beatgrid is wrong, the sections will be too; fix it and they are recalculated instantly.

### Key and harmonic mixing
Next to the BPM is the **key** in Camelot notation (e.g. **8A** = A minor). If a track already has its key in its tags ("Am", "F#m", "1m", "8A"…) that is used; otherwise Jocker-MX detects it. The box turns **green** when it matches the other deck: same key, ±1 on the wheel (8A ↔ 7A/9A) or its relative (8A ↔ 8B). In the library, the KEY column turns green for tracks that match what is playing.

### Stems: vocals, drums, kick, bass and melody (AI)
When a track is loaded, Jocker-MX **separates it in the background** into five parts with AI that runs on your computer (no Internet). The **STEMS** row shows "Separating stems with AI… %" and, when done, the buttons become active:
| Button | What it does |
|---|---|
| **VOX / DRUMS / KICK / BASS / MELODY** | Turn that part of the song on or off (smoothly, without clicks). **KICK** is the low drum hit, split from the rest of the kit (cymbals, snare): drop it to blend two kicks without clashing |
| **ACAPELLA** | Vocals only (click again to bring everything back) |
| **INSTRUMENTAL** | Removes the vocals (click again to bring everything back) |

Ideas: lay one song's vocals over another's instrumental (mashup), drop the drums for a clean transition, or leave only bass and drums for a breakdown.
- It takes roughly 1/8 to 1/4 of the song's length (about 30-60 s for a 4-minute song, depending on your computer). You can play the track meanwhile.
- Loading the same track on the other deck reuses the separation.
- It uses quite a lot of memory (about 250 MB per 4-minute track).

### Effects (FX)
Each deck has an **FX** row with six effects, all synced to the track's beat:
| Effect | What it does | The beats button controls |
|---|---|---|
| **ECHO** | Repeats the sound; when switched off (or paused) the tail fades out | Time between repeats |
| **REVERB** | Room/space | — (the knob sets size and mix) |
| **FLANGER** | Metallic "jet" sweep | Sweep length |
| **PHASER** | Soft phase sweep | Sweep length |
| **CRUSH** | Bit and sample-rate reduction ("retro" sound) | — |
| **GATE** | Rhythmic chopping (trance gate) | Size of each chop |

Click an effect to turn it on (click again to turn it off). The number button changes the length (¼, ½, 1, 2, 4, 8 beats; right-click to go down) and the orange knob sets the **amount**.

## 3. The mixer
- **GAIN**: input gain (±12 dB).
- **HIGH / MID / LOW**: equalizer. Fully left **kills** the band (the knob turns red).
- **FILTER**: left = low-pass, right = high-pass. Center = off.
- **🎧**: sends the channel to the headphones (PFL).
- **Channel fader** and **crossfader** (double-click centers it).
- **MASTER**: main volume; **CUE/MST** blends what you hear in the headphones; **PHONES** headphone volume; **LIMIT** lights up when the limiter is protecting the output from clipping.
- **⚙ XFADER** opens the mixer settings:
  - **Crossfader curve**: *Smooth* (both at 100 % in the center), *Long blend* (constant power, for slow transitions) or *Cut (scratch)* (the other side comes in fully as soon as you move the crossfader).
  - **Deck assignment**: send each deck to the left, the right or **thru** (fader only, ignoring the crossfader).
  - **Number of decks**: 2, 4, 6, 8 or, with **−** / **+**, up to **99**. Odd decks (A, C, 5, 7…) go on the left side and even ones (B, D, 6, 8…) on the right. Going from 4 to more decks needs an app restart (it tells you); `--decks 12` opens with them directly. With more than 4, switch each side's deck with the **drop-down list** above the deck and the mixer channel, with `Shift+←` / `Shift+→` (they step through that side's decks) or with your controller's layer buttons. The library menu has **Load into another deck**.
  - With 4 decks, the left side controls **A or C** and the right side **B or D**. Switch layers by clicking the deck letter (the small pill shows the other deck, with a green dot when it is playing), by clicking the mixer channel letter (A·c / a·C), with `Shift+←` / `Shift+→`, or with a layer button on your controller (actions *Switch left/right deck* in the "4 decks" MIDI section). All 4 decks appear in the top waveforms.
  - **External mixer** (sound cards with 4 or more outputs): each deck goes out on its own output pair (A on 1-2, B on 3-4, C on 5-6, D on 7-8) with its gain, EQ, filter and effects; your hardware mixer handles the faders, crossfader and headphones.
- **Headphones**: work with **4-output** sound cards (outputs 3-4) or with **SPLIT** on stereo cards (left = headphones, right = master in mono, with a splitter cable).

## 4. The library
- **Folder…** chooses where your music is. Jocker-MX scans it in the background and checks it again every time you open the app (it only reads new or changed files). **⟳** forces a rescan.
- It reads your files' **tags** (title, artist, album, genre, BPM and key). Files without tags use the "Artist - Title" file name.
- **Views** (left bar): *All music*, *History* (what you played, with date and time), *Most played* and *Recently added*.
- **Sort**: click a column header; click again to reverse.
- **Search**: type words from the title, artist, album or genre; accents and case don't matter. Special filters: `bpm:120-128` (tempo range), `bpm:124` and `key:8A`.
- **⚡ Analyze all** calculates the BPM, key and duration of tracks that haven't been analyzed yet, in the background (you can keep mixing; click again to stop).
- Each track's BPM, beatgrid, cue and hot cues are saved in the library (`biblioteca.sqlite` in the app's data folder).

### Playlists
- In the left bar, **PLAYLISTS** section: **+** creates a playlist. Click a playlist to open it; right-click (or **⋯**) to **Play in Automix**, **Add to queue**, **Rename** or **Delete**.
- To add tracks: **drag** them onto the playlist name, or right-click a track → **Add to playlist ▸**.
- Inside a playlist the order is yours: right-click a track → **Move up**, **Move down** or **Remove from playlist**.
- Playlists store each file's path, so they survive folder rescans.

### Advanced search and smart folders
Search filters can be combined: `bpm:120-128`, `key:8A`, `genre:house`, `artist:…`, `album:…`, `title:…`, `format:flac` (use `_` for spaces), `year:1990-1999`, `plays:5` (5 or more) / `plays:0` (never played), `rating:4`, `added:30d`, `played:7d`, `notplayed:3m` (`d`/`w`/`m`/`y`), and `-word` to exclude.

A **smart folder** is a saved search that updates itself. In the **SMART** section of the left bar, **+** saves the current search (or asks for a rule), e.g. `plays:0 added:30d`. Right-click to send it to Automix, change the rule, rename or delete it.

### Importing from Rekordbox, Traktor or Serato
**⇪ Import from Rekordbox / Traktor / Serato** brings in your tracks with tags, **beatgrid**, **cue**, **named and colored hot cues**, **saved loops**, play counts, ratings and **playlists**:
- **Rekordbox**: *File → Export Collection in xml format*, then choose that file.
- **Traktor**: `collection.nml` in *Documents/Native Instruments/Traktor x.y.z/*.
- **Serato**: the `_Serato_` folder (tracks, BPM, key and crates; Serato cues live inside each file and are not read yet).

Beatgrids and hot cues you already edited in Jocker-MX are kept, and importing again does not duplicate anything. Moved files are found by name in your library. From the command line: `jocker-mx --import path`.

### Hot cues and saved loops
Each track has **16 hot cues**; **9-16** switches the pad page. Right-click a hot cue to give it a **name** or a **color**. With a loop active, **💾** saves it; **N ▾** lists the saved loops to jump to, rename or delete.

### Fixing the beatgrid
Next to each deck's BPM: **½** and **×2** (if it was detected at half or double), **TAP** (tap along a few times), **◂ / ▸** (move the grid 10 ms) and **⌖** (place a beat exactly at the current position). Once fixed, the beatgrid is saved and not analyzed again.

### Variable tempo: Fluid BeatGrid and BPM Stabilizer
Songs with live drums, old records or tracks that speed up don't have a fixed tempo. Jocker-MX detects this during analysis and builds a **beat map** that follows every hit (*Fluid BeatGrid*); constant-tempo tracks are unchanged.
- When a track has a map, **≈** appears next to the beatgrid tools: on uses the map; off goes back to the fixed grid. If you fix the grid by hand, your correction wins.
- With the map, **SYNC**, loops, beat jumps and quantize land on the real hits, and sync lock keeps correcting the phase while the tempo moves.
- **STAB** (*BPM Stabilizer*) plays the track at its average BPM, speeding up slow stretches and slowing down fast ones, so you can mix it like a fixed-tempo track. In the touch UI: tap **≈** for the stabilizer and hold it to switch between map and fixed grid.

## 5. Sampler
Open the **🥁 Sampler** tab (bottom, next to Library). There are 8 pads with built-in sounds (horn, siren, laser, kick, claps, riser, impact and rewind; made for Jocker-MX and royalty-free).
- **Click** (or keys `Z X C V B N M ,`) to fire a pad. The bar below shows its progress.
- **Mode** button on each pad: **ONE** (plays once), **LOOP** (repeats until you hit it again) and **HOLD** (plays while held).
- **Your own sound**: right-click the pad to choose a file (WAV, MP3, FLAC or OGG) or drag it onto the pad. **↺** restores the built-in sound. It is remembered.
- Sampler **volume**, **🎧 Headphones** to hear it in cue too, and **Stop all**.
- The pads, their volume and the record button can also be mapped to your MIDI controller.

## 5.1 Automix
Automix plays and mixes the music in its **queue** by itself, using decks A and B the way a DJ would.
1. Fill the queue: the green **+** on each library row, right-click → **Add to Automix queue** / **play next**, drag tracks onto the **🔁 Automix** panel, **Add visible** (everything the library shows right now) or **▶ Play in Automix** from a playlist.
2. Click the big **AUTOMIX** button (or the **AUTO** indicator in the top bar, or `Ctrl+M`). If something is already playing it continues from there; otherwise it loads the first track.
3. While a track plays, the next one is **preloaded** on the other deck. At the mix point it:
   - skips silence at the end and start of each track;
   - starts the transition **on a bar** and the new track on its first beat;
   - if the BPMs are compatible (±8 %, or half/double time) **matches tempo and phase**, moves the crossfader and **swaps the bass** halfway so the low ends don't clash;
   - if they aren't compatible, it **fades** without syncing.
4. **Mix length**: **AUTO** (recommended) uses the structure: it starts in the outgoing track's **outro** and starts the new one at the exact point of its **intro** so its body or drop hits just as the previous one ends (up to 16 bars). You can also fix 8, 16 or 32 beats. Below the next track you'll see how the mix will go (e.g. "outro → intro · 8 bars"). **⏩ Mix now** (or `Ctrl+Enter`) mixes on the next bar; **Skip** discards the prepared track and prepares the next one.
5. **Transition style**:
   - **Auto** (recommended): *Blend* if the tempos can be synced; *Echo* otherwise (avoids two different rhythms clashing).
   - **Blend**: both play together, synced, crossing the crossfader and swapping the bass halfway.
   - **Filter**: like a blend, but the outgoing track loses its bass (high-pass) and the incoming one starts muffled (low-pass) and opens up.
   - **Echo**: the outgoing track echoes over its last bar, stops on the bar, and the new one drops in (at its body, if it has an intro); the echo tail fades in the background.
   - **Cut**: a clean switch on the bar, with no overlap.
   When done, Automix leaves the deck's EQ, filter and effect as they were.
6. Options: **Swap bass**, **Return to original tempo** (after a synced mix the track slowly returns to its tempo, ≈1 % every 10 s) and **Repeat queue**.
- In the top bar, **AUTO** shows how long until the next mix. You can play with the decks, effects and sampler while Automix works; if you pause the playing deck, Automix waits.
- **💾 Save playlist** saves the queue as a playlist. The queue is remembered when you close the app.
- Automix can also be mapped to your MIDI controller: on/off, mix now and skip.

## 5.2 Scheduled events
In the **🔁 Automix** panel, **⏰ SCHEDULE** tab, you can set actions to run by themselves at a given time:
- **Turn on / off Automix**, **Automix: mix now**.
- **Play playlist in Automix**: replaces the queue with the chosen playlist and turns on Automix; if something is playing, it mixes from there.
- **Start recording / Stop recording**.
- **Fade out and stop**: fades the master volume (10 s to 2 min), then turns off Automix and pauses the decks, and restores the volume for next time.

Each event has: an enable switch, a time (type it as `21:30`), an action, a playlist or duration if needed, **daily** or **once** (it disables itself after running), **▶** to test it now and **✕** to delete it. The next event is shown at the top; the last one that ran, at the bottom.
- The app must be open. If it was closed at the event time, it doesn't run late (only up to 90 seconds after).

## 5.3 Karaoke
**Files.** Jocker-MX uses the most common karaoke formats, which go **next to** the song with **the same name**:
- `Song.mp3` + `Song.cdg` → **CD+G** graphics (the classic karaoke disc format, "MP3+G").
- `Song.mp3` + `Song.lrc` → **synced lyrics** (including the word-timed format).
- `Song.kar` (or `.mid` with lyrics) → **MIDI karaoke**: music and lyrics in one file. Jocker-MX plays the music with its **own synthesizer** (General MIDI piano, organ, guitar, bass, strings, brass, flutes, synths and drums) and shows the lyrics syllable by syllable. It works like any song: tempo, pitch, effects, Automix and recording.

Those songs show 🎤 in the library and on the deck. If they come in a .zip, unzip it into your music folder first.

**🎤 Karaoke panel.**
- **Preview** of the singer's deck (graphics or lyrics with a gold sweep).
- **PITCH −/+**: from −6 to +6 semitones without changing speed, to suit the singer's voice. Loading another song resets it to 0.
- **📺 Audience screen**: opens a separate window for the TV or projector; drag it to that screen and **double-click** for full screen (Esc to exit). It shows the graphics or lyrics in large type, who's singing and who's next.
- **Rotation**: add singers by dragging a song onto the panel or from the library (right-click → **🎤 Add to karaoke…**) and type their name. Each turn keeps its **pitch**; you can reorder (▲▼), rename (double-click) or remove.
- **NEXT SINGER** (or `Ctrl+K`): loads their song on the free deck **from the start** with their pitch, without cutting off the current singer. With **Play when called** on, it also moves the crossfader to that deck and starts it.

**🎵 Background music between singers.** So there's never silence while the next person comes up:
1. In the library create a playlist (e.g. "Karaoke background") with calm songs.
2. In the Karaoke panel click **📃 Choose playlist…**, then **🎵 BACKGROUND** to turn it on, and set the **VOL** (40 to 100 %).
3. When no deck is playing (after a singer finishes), within 1.5 s the background music starts on the free deck, rising gently. When the next singer starts, it **fades out** over 2.5 s and stops.
- **▶ / ■** starts or stops it by hand at any time. When a background song ends, the next one in the playlist follows.

## 5.4 Video and visuals
- **Loading**: videos (MP4, M4V, MOV, MKV, WebM, AVI…) appear in the library with 🎬 and load like any track.
- **Sync**: Jocker-MX plays the sound (with EQ, effects, stems, key lock and everything else) and the picture follows it: same speed when you change the tempo, stops on pause, jumps with cue and hot cues, and shows the exact frame while scratching.
- **🎬 Video panel**: top left, the **mix** the audience sees; on the right, each deck's picture. The mix follows the **crossfader**: **Fade**, **Wipe** (deck B's picture comes in from left to right) or **Cut** (switches when the crossfader crosses the center). If only one deck has video, that one is shown even if the other is playing. **Fill screen** crops to avoid black bars; **Fit** shows the whole picture.
- **📺 Audience screen**: the same window as karaoke. It shows karaoke when there's a singer or a track with graphics/lyrics is playing; otherwise the video mix; otherwise the visuals (while music plays); otherwise the standby screen.
- **Visuals** (*Visuals* tab): generated images that move with the music: Spectrum, Waves, Particles, Tunnel and Laser. **Next ▸** switches immediately; with **Auto change** it moves on every 16 bars. The beat follows the **BPM of the loudest deck**. **Show song and DJ** puts the title at the bottom and your DJ name at the top right.
- **Effects** (*Effects* tab): applied to what the audience sees, video or visuals: Black and white, Invert, **Strobe** (flash on each beat), Mirror, Kaleidoscope and **Pulse** (zoom on the beat).
- In the touch UI: **More → 🎬 Video**.

## 5.5 Internet radio (Icecast / SHOUTcast)
You need an **Icecast 2** or **SHOUTcast** server (your own or from an internet radio provider), with its address, port and source password.
1. Open the **📡 Live** tab and choose **Icecast 2** or **SHOUTcast**.
2. Enter the **server address**, **port** and:
   - Icecast: the **mount point** (e.g. `/jocker`), the **user** (usually `source`) and the **password**.
   - SHOUTcast: the **password** (and, on SHOUTcast 2, the **stream ID**, usually `1`).
3. **Format**: **Opus** sounds better with less data (96–128 kbps is excellent); **MP3** plays on anything. SHOUTcast only accepts MP3.
4. Name, genre, description and website appear in players and, with **Public stream (directory)**, in the server's directory.
5. Click **📡 GO LIVE**. Exactly what comes out of the master is streamed (decks, effects, sampler). **LIVE** appears in the top bar.
- If the Internet or the server drops, Jocker-MX **reconnects by itself** every few seconds.
- **Send the title of what's playing**: sends "Artist - Title" of the loudest track.
- `--broadcast` on the command line goes live when the app opens.

## 5.6 DJ microphone
- **🎤 MIC** in the top bar (or `Ctrl+T`) opens and closes the microphone. In the touch UI, the 🎤 button at the top does the same; hold it for the settings (also in **More → 🎤 Microphone**).
- The first time, macOS and Android ask for permission to use the microphone.
- **Talkover**: *When I talk* (the usual) lowers the music as soon as you start talking and brings it back half a second after you stop. *Always* keeps it low while the mic is open. Choose how much: -6, -12, -18 or -24 dB.
- **Voice**: *Low cut* removes thumps and rumble (90 Hz); *Noise gate* mutes the mic when you're not talking; *Compressor* evens out the voice; *MC echo* for hyping the crowd.
- **Gain**: raise it if the *Input* bar barely moves; lower it if *Voice* hits red. **Mix volume**: how loud the voice is against the music.
- **Heard on**: *Venue speakers* and/or *Streaming and recording*. If it feeds back (squeal) because the mic is in front of the speakers, turn off *Venue speakers*: online listeners still hear you.
- **Audio input**: the system's or the one you choose (USB mic, audio interface, line input).

## 5.7 Live video (YouTube, Facebook, Twitch)
- **📹 Live video** tab (touch UI: **More → 📹 Live video**).
- **Platform**: YouTube, Facebook or Twitch fill in the server address; with *Other (RTMP or SRT)* type your server's (Kick, Restream, nginx-rtmp, Owncast…).
- **SRT** (low latency, copes better with a shaky network): type `srt://computer:port` (for example to OBS, vMix, an SRT server or a hardware decoder) and the key is sent as the *streamid* (or put it in the address: `?streamid=…`; `?latency=200` sets the latency in ms). This build sends SRT without encryption, so don't use `passphrase`.
- **Stream key**: copy it from the platform (the panel says where). It is stored on this computer.
  - YouTube: YouTube Studio → Create → Go live.
  - Facebook: Live video → Use stream key (uses `rtmps://`, encrypted).
  - Twitch: Creator dashboard → Settings → Stream.
- **Quality**: 480p, 720p (recommended) or 1080p, at 24, 30 or 60 fps. Video kbps adjust to what the platforms recommend (you can change them). AAC audio from 128 to 256 kbps.
- **What is streamed**: the same as the audience screen —karaoke, the video mix (with its effect), the visuals or the standby screen with your name— plus the final audio mix.
- **📹 STREAM VIDEO** starts it; **📹 LIVE VIDEO** appears in the top bar. *Frames/s* should be close to the chosen rate; if *Dropped* goes up, lower the quality or kbps (the audio never cuts out).
- If the Internet drops, it reconnects by itself. If the platform rejects the key, it stops and says so.
- **Also save a copy** records the same into an `.mp4` file in the recordings folder.
- **Your camera on top**: in the same panel (or *Video → Camera*), **📷 Camera on**. Choose the corner or **full screen**, size, shape (rounded rectangle or **circle**) and **Mirror**; and whether it shows on the live video and/or the **audience screen**. The camera never turns on by itself.

## 5.8 Local radio (over Wi-Fi, with a QR code)
So guests can listen to the mix on their phones **with no Internet or server**: a silent disco, another room, the parking lot, or just far from the speakers.
1. Open the **📻 Radio** tab (touch UI: **⋯ More → 📻 Local radio**).
2. Type the radio name and, if you like, change the quality (128 kbps works well) or the port (8000).
3. Click **📻 TURN ON LOCAL RADIO**. A **QR code** appears with the address (e.g. `http://192.168.1.50:8000/`).
4. Anyone **on the same Wi-Fi** scans it with their phone camera and taps **▶**. The page shows what's playing and how many people are listening.
- The page appears in each phone's language (Spanish or English).
- It also works in VLC, a smart speaker or another computer: open the address and add `stream.mp3` (or `stream.ogg` for Opus).
- If phones can't open the page: check they're on the same Wi-Fi (not mobile data) and that the computer's firewall allows the port. Some hotel or "guest Wi-Fi" networks isolate devices from each other; it won't work there.
- `--radio` on the command line turns it on when the app opens.

## 5.9 Pide-MX (guests request songs with a QR code)
Guests search **your** music from their phones and request songs; you decide what plays. No Internet, apps or accounts.
1. Open the **🙋 Pide-MX** tab (touch UI: **⋯ More → 🙋 Pide-MX**).
2. Type the title guests will see (e.g. "Ana & Luis's wedding") and, if you like, change the port (8090).
3. Click **🙋 TURN ON PIDE-MX** and show the **QR code** (on a screen, printed on the tables or on the audience screen).
4. Anyone **on the same Wi-Fi** scans it, types their name (optional), searches by title or artist and taps **Request**. They can vote ♥ for other people's requests; requesting something already on the list counts as a vote.
5. Requests appear in your list sorted by votes, with who asked and their message. For each one:
   - **NEXT**: goes into Automix as the next song. **+ QUEUE**: at the end of Automix. **A** / **B**: loads it on that deck.
   - **✕**: declines it (only the person who asked sees that).
   - Songs **not in your library** (free text, marked ✍) are **ACCEPTED** and marked **PLAYED** by hand.
   - When a request plays on a deck, it's marked **played** automatically and guests see it.
- **✋ PAUSE REQUESTS**: guests can no longer request (they can still vote); useful during the first dance or speeches.
- **✍ FREE TEXT**: allow requests for songs you don't have.
- **🔁 STRAIGHT TO AUTOMIX**: each request you do have goes to the end of Automix without you accepting it.
- **MAX.**: how many requests each person can have waiting (1, 2, 3 or 5). There's also a 30 s wait between requests, to prevent abuse.
- In the top bar, **🙋 PIDE · n** shows how many are waiting. Guests never see your file paths, only title, artist and duration.
- **Language**: the page appears in each guest's phone language (Spanish, or English for everyone else). If you keep the default title "Pide tu canción", English phones see "Request your song".
- `--requests` on the command line turns it on when the app opens.

## 5.10 Jocker Assistant (what to play next, and lyrics)
It helps you choose the next song from your own library, with no Internet.
1. Open the **🤖 Assistant** tab (touch UI: **⋯ More → 🤖 Assistant**).
2. Play a song: the **WHAT TO PLAY NEXT** list updates by itself. If Automix has a queue, it suggests for after the last queued song.
3. Each suggestion has a score (0 to 100) and its reasons: same or neighboring key on the Camelot wheel, how much pitch is needed, same genre, "one of your favorites".
4. **NEXT** sends it to Automix as the next song, **+ QUEUE** at the end, **A** / **B** loads it on a deck.
- **ENERGY DIRECTION**: **➡ KEEP**, **⬆ UP** (prefers a higher tempo and +1/+2 on the wheel) or **⬇ DOWN**.
- **♾ ENDLESS AUTOMIX**: with Automix on, when fewer than 2 songs are left in the queue the assistant adds the best suggestion. Ideal for leaving the music running during dinner.
- It avoids what already played, what's queued or on the decks, and won't play the same artist twice in a row.
- **🔎 LYRICS DECK A / B**: looks up that song's synced lyrics on **LRCLIB** (a free community database; only artist, title and duration are sent) and saves them as an **.lrc** next to the song. The deck shows them right away as karaoke.

## 5.10 bis Remote control from a phone
**📱 Remote control** tab (touch UI: **More → 📱 Remote control**). Turn it on and scan the code with a phone or tablet on the **same Wi-Fi**: a page opens with both decks (play, cue, sync, 4 hot cues, loop, beat jumps, volume and tempo), crossfader, master, Automix (on/off, mix now, skip), recording and the 8 sampler pads. Nothing to install. The code includes a 4-digit **PIN**; without it nobody can control anything (**🔄 NEW PIN** changes it; after 5 wrong PINs that address waits a minute). Port 8092.

## 5.10 ter Sandbox: rehearse without being heard
**SANDBOX** button in the top bar (or `Ctrl+B`, or a MIDI action). When you enter, the crowd keeps hearing the mix as it was: the decks keep playing with that moment's volumes, EQ, filters and crossfader. In your headphones you can move anything, jump, load another track and try the transition.
- In the headphones you hear your rehearsal (with *Cue/Master* towards master) or each channel's PFL, as usual.
- When you leave, each deck goes back to the track, position and controls the crowd is hearing, without a glitch.
- Effects don't reach the crowd's mix while you're in Sandbox; the master volume can still be moved.

## 5.10 quater Link & lights (Ableton Link, OS2L and DMX)
**💡 Link & lights** tab (touch UI: **More → 💡 Link & lights**).
- **Ableton Link**: shares tempo and bar with Ableton Live, other DJ apps, phone apps and drum machines on the same network, wirelessly.
  - *Jocker-MX leads*: the loudest deck sets the session's tempo and bar.
  - *Follow Link*: decks with **LOCK** follow the session's tempo and phase (another app sets the tempo; you can also type it).
  - The top bar shows **🔗 LINK** with the tempo and how many apps are connected.
- **OS2L**: sends every beat with its BPM and strength to your lighting software (Daslight/Sunlite, ONYX, Lightjockey…). Turn on OS2L there and copy its IP and port here.
- **DMX over Art-Net**: drives RGB lights directly through an Art-Net node (or a console that receives Art-Net). Set the node's IP (or `255.255.255.255` for the whole network), the universe, the first light's address, how many lights and whether they use 3 channels (R G B) or 4 (dimmer R G B). Modes: **pulse** (flash on every beat), **chase** (one light per beat), **colors** (changes every bar) and **static**, with master brightness and **blackout**.

## 5.11 Touch interface (phone, tablet and TV box)
On Android the **touch interface** opens directly. On a computer you can try it with the **📱 TOUCH** button in the top bar; to go back, **⋯ More → 🖥 Desktop**. The choice is remembered.
- **Bottom tabs**: **🎛 Decks**, **🎵 Music**, **🔁 Automix**, **🥁 Pads** (sampler), **🎤 Karaoke** and **⋯ More** (video, live, record, audience screen, MIDI, language and desktop).
- **Decks**: drag the waveform with your finger to **scratch**; tap the thin strip below to jump. **CUE** (hold to preview from the cue), **▶/❚❚**, **SYNC** (hold for permanent sync), hot cues **1–4** (tap to set or jump; hold to delete) and **LOOP 4**. Above the pads, choose their mode: **CUES**, **LOOP**, **FX** or **STEMS**. Below, the **tempo** with **−/+** and the percentage button: tap for **key lock**, hold to reset to 0.
- **Mixer**: highs, mids, lows and filter for each deck (drag up or down; double-tap to center), each deck's volume and the crossfader.
- **Automix**, **Pads** and **Karaoke** have their own touch versions.
- **Music**: hold a song for its actions: load on A or B, Automix (at the end or next), **🎤 Karaoke…** and add to a playlist.
- **Portrait**: deck A on top, mixer in the middle and deck B below. **Landscape**: side by side.

**With a remote (Android TV / TV box)**: the **arrows** move the white frame between buttons; **OK** presses. On a fader, the arrows in its direction move it and OK resets it. **Back** returns to the decks; on the decks, press **Back twice** to exit.

## 6. Recording your mix
Click **REC** in the top bar (or `Ctrl+R`). The red dot blinks and shows the time and how many tracks so far. When you stop, three files with the date and time are saved in **Music/Jocker-MX Grabaciones**:
- `Mezcla … .wav`: your full mix as 24-bit WAV (what comes out of the master, with effects and sampler).
- `Mezcla … .txt`: the **tracklist** with the minute each track came in.
- `Mezcla … .cue`: a CUE sheet to burn a CD or split the mix into tracks with other programs.

A 24-bit WAV takes about 17 MB per minute (around 1 GB per hour).

### Recording video of your set (MP4)
To get a video of your performance (what the audience sees, plus your camera if it's on) **without streaming anywhere**:
1. Open the **📹 Live video** tab and choose the quality.
2. Click **⏺ RECORD VIDEO ONLY (MP4, offline)**. **⏺ RECORDING VIDEO** appears in the top bar.
3. Click **STOP RECORDING** when you're done. The `Jocker-MX video <date and time>.mp4` file is in the recordings folder.
- It's a regular MP4 (H.264 + AAC) that opens on any phone, QuickTime, Windows, VLC and video editors.
- It's saved in 2-second chunks: if the power goes out or the app closes, the video is still usable up to that point.

## 7. MIDI controllers
1. Plug in your controller over USB. The **MIDI** button in the top bar turns green and shows how many devices there are; the dot blinks with each incoming message.
2. Click **MIDI** to open the settings. Next to each action click **Learn** and move the control on your device: it's assigned.
3. For the **platter**: map "Platter (jog)" by turning it and "Platter touch" by touching its top. With the platter touched you *scratch*; turning the rim nudges. If scratching is too fast or slow, adjust **Jog steps per turn**.
4. The mapping is saved automatically and remembered.
- **Templates**: when you plug in one of these controllers the app offers to load its template: Pioneer DDJ-400, DDJ-FLX4, DDJ-200, DDJ-SB2 and DDJ-SB3; Numark Mixtrack Platinum FX, Mixtrack Platinum, Mixtrack Pro FX, Mixtrack (Pro) 3, Party Mix and Mixstream Pro; Hercules DJControl Inpulse 300 and Starlight; Denon DJ MC4000, MC6000MK2 and MC7000; Reloop Mixage. They're all **beta**: they were made from Mixxx's public mappings and haven't been tested on every unit; they cover the essentials (play, cue, sync, platter, faders, EQ, filter, hot cues, loops) plus a **SHIFT layer** (with SHIFT: cue → back to start, sync → key lock, hot cue → delete it, loop ½/×2 → jump back/forward). If something doesn't respond, fix it with **Learn** and export your mapping to share it. With the pads in **SLICER** mode, the controller's hot cue buttons play the slicer slices. There's also one for **generic keyboards and pads** (notes 36-43 = sampler pads, 44-51 = hot cues A and B).
- **Import… / Export…**: save your mapping to a `.json` file to back it up or share it with other DJs, and load someone else's.
- **Platter**: if it turns the wrong way or jumps, try **Two's complement** or **Centered on 64** (depending on the brand); **Automatic** works for most.
- **Controller lights**: mapped buttons and pads light up according to the state (play, cue, sync, key lock, PFL, saved hot cues, loops, effects, stems, Automix, recording).
- **14-bit** faders and knobs (finer) are recognized automatically: just learn the control once.
- **SHIFT layer**: learn the *SHIFT* action ("Controller" section) on your device's SHIFT button. While you hold it, each button does its second function. To learn a layer function, turn on **SHIFT LAYER** next to the help text (or hold SHIFT while clicking **Learn**): the mapping shows as "SHIFT + …". A button with nothing on the SHIFT layer does the same as without SHIFT.
- **HID controllers** (non-MIDI ones, like some Traktor, Rane or Hercules units): connected ones appear under **HID DEVICES**; turn on **USE** and learn their buttons, knobs and platters just like MIDI (they show as "HID 1 · …"). Platters are recognized when you learn *Platter (jog)*. On Linux you may need a `udev` rule granting read access to `/dev/hidraw*`. Not available on Android.

### Control vinyl (DVS)
Use your turntables or CDJs with control records to move tracks in Jocker-MX.
1. Connect the turntables to a **sound card with two stereo inputs** (turntable 1 → inputs 1-2 → deck A; turntable 2 → inputs 3-4 → deck B). With a single stereo input, deck A works. Use the line input (or phono if your card has a preamp).
2. Click **MIDI** in the top bar → **💿 Control vinyl (DVS)**.
3. Choose the **audio input** and the **control record**: **Serato** (1 kHz) or **Traktor** (2 kHz).
4. Click **💿 TURN ON DVS**, load a song on the deck and drop the needle: the **signal** bar turns green and the on-screen record spins with yours.
- The record is in charge: at 33⅓ the track plays at normal speed, the turntable's pitch speeds it up or slows it down, backwards rewinds, and your hand scratches.
- When you **lift the needle**, the track stays where it was; when you drop it again, it continues from there (relative mode).
- **ABSOLUTE mode** (beta): the record's position is in charge. Drop the needle at minute 3 of the vinyl and the track jumps to minute 3. It works with **Serato CV02 (side A)** and **Traktor MK2 (side A)** records. Turn on **ABSOLUTE** in the DVS tab; **POSITION** shows "read from the record" when the needle is in charge. If the signal is poor it stays in relative mode until it reads again. It hasn't been tested with real vinyl yet: if the position looks wrong, turn it off.
- If the track plays backwards, use **Swap left/right** (the cables are crossed).
- **Controls the deck**: turn it off to use that deck with the mouse or controller while the other one uses vinyl.
- `--dvs` on the command line turns it on and `--panel dvs` opens this tab.

## Android
- Install the `.apk` file (Settings → allow installing apps from unknown sources for your browser or file manager).
- On first launch, grant the **music and audio** permission; the library uses the device's **Music** folder.
- It opens with the **touch interface** (section 5.11), on phone, tablet or TV box.

## 8. Keyboard shortcuts
Press **F1** (or `?`) to see this list in the app. With 4 decks, deck shortcuts act on the decks on screen (left = A or C, right = B or D).

| Key | Action |
|---|---|
| `Q` / `P` | Play/pause left / right deck |
| `W` / `O` | Sync |
| `1 2 3 4` / `7 8 9 0` | Hot cues 1-4 (or slicer slices) on the left / right deck |
| `A` / `L` | 4-beat loop |
| `E` / `I` | Reverse |
| `S` / `K` | Slip |
| `R` / `U` | Brake |
| `Shift+R` / `Shift+U` | Backspin |
| `Shift+S` / `Shift+K` | Pads: hot cues ↔ slicer |
| `Shift+Q` / `Shift+O` | Acapella (vocals only) |
| `Shift+W` / `Shift+P` | Instrumental (no vocals) |
| `←` / `→` | Move the crossfader |
| `Shift+←` / `Shift+→` | With 4 or more decks: step to the next deck on the left (A → C → 5…) / right (B → D → 6…) side |
| `Z X C V B N M ,` | Sampler pads 1-8 |
| `Ctrl+R` | Start / stop recording |
| `Ctrl+M` | Automix on / off |
| `Ctrl+Enter` | Automix: mix on the next bar |
| `Ctrl+K` | Karaoke: next singer |
| `Ctrl+T` | Open/close the microphone |
| `Ctrl+B` | Enter / leave Sandbox |
| `Ctrl+L` | Switch language (Spanish / English) |
| `Ctrl +` / `Ctrl −` / `Ctrl 0` | Enlarge / shrink / reset the interface (`⌘` on Mac). The interface already fits the window automatically |
| `F1` | Shortcut help |

## 9. Troubleshooting
- **"No audio device"**: the system found no sound card; the interface works but silently. Connect an audio output and choose it by clicking 🔊 in the top bar.
- **Dropouts or clicks**: click 🔊 and raise the buffer (512 or 1024). Close other heavy programs; on Windows, use the "High performance" power plan.
- **No sound in the controller's headphones**: click 🔊 and choose the controller's sound card; if it has 4 outputs, the headphones use 3-4 (🎧 appears). On stereo cards, use **SPLIT** and a splitter cable.
- **The controller doesn't respond**: check that the **MIDI** button at the top is green (if not, unplug it, plug it back in and wait a few seconds). If the beta template doesn't move some control, map it with **Learn**.
- **DVS has no signal**: check the turntable is on the right input, raise the sound card's gain and, if the track plays backwards, use **Swap left/right**.
- **A track won't load**: MP3, WAV, FLAC, OGG, AAC/M4A and AIFF are supported. Copy-protected files (DRM) can't be opened. On Android, for now, only MP3, WAV, FLAC and OGG.
- **Phones can't open Pide-MX or the radio**: they must be on the same Wi-Fi as the computer (not mobile data) and the firewall must allow the port (8090 and 8000).
- **Linux: the app doesn't open or hangs without a window** (versions 1.0 to 1.1.2): update to 1.1.3.
- **macOS says it can't open the app**: try opening it once, then go to *System Settings → Privacy & Security* and click **Open Anyway** (this happens with builds not notarized by Apple).

## 9.1 Updates and crash reports
Once a day Jocker-MX checks GitHub for a newer version (it only asks for the version number). If there is one, a notice offers **Download**, **Later** or **Skip this one**; click the version number at the top left to check now or turn notices off. If the app crashes, a report with the call stack and last messages is saved in the data folder (`fallos/`) and shown next time so you can **copy** it or **report it on GitHub**; nothing is sent unless you do. Each session is logged to `registro/jocker-mx.log`.

## 10. After 1.0
Testing the beta templates (and their SHIFT layer), HID controllers and absolute DVS on real hardware; ready-made templates for HID devices; LV2 and VST3 plugins and the plugins' own windows; saving stems to disk and automatic lyric transcription. See the [work plan](../04-PLAN-DE-TRABAJO.md) (in Spanish).
