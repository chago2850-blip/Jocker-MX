// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "DeckController.h"
#include "engine/ClapPlugin.h"
#include "karaoke/Midi.h"
#include <QDir>
#include <QFileInfo>

#include "analysis/Analyzer.h"
#include "analysis/KeyDetector.h"
#include "library/LibraryDb.h"

#include <QFutureWatcher>
#include <QRegularExpression>
#include <QSettings>
#include <QElapsedTimer>
#include <QCoreApplication>
#include <QTimer>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>
#include <cmath>

namespace jx {

DeckController::DeckController(AudioEngine* engine, int index, QObject* parent)
    : QObject(parent), m_engine(engine), m_index(index), m_deck(engine->deck(index)),
      m_ch(engine->channel(index)), m_fx(engine->effects(index)) {
    connect(&m_video, &DeckVideo::hasVideoChanged, this, &DeckController::videoChanged);
    for (double& h : m_hot) h = -1;
    setVolume(m_volume);
    m_deck.stabilize.store(QSettings().value(QStringLiteral("deck/stabilizer"), false).toBool());
    // El efecto CLAP que tenía este deck la última vez
    const QStringList plug = QSettings().value(QStringLiteral("plugins/deck%1").arg(index)).toStringList();
    if (plug.size() == 2) QTimer::singleShot(0, this, [this, plug]() { if (!m_plugin) loadPlugin(plug[0], plug[1]); });
}

DeckController* DeckController::syncTarget() const {
    // Con 4 decks se sincroniza con el que suena (el de más volumen); si ninguno suena, con su pareja (A↔B, C↔D)
    DeckController* best = nullptr;
    for (DeckController* d : m_peers) {
        if (d == this || !d->m_track || d->m_track->bpm <= 0 || !d->playing()) continue;
        if (!best || d->volume() > best->volume()) best = d;
    }
    return best ? best : m_partner;
}

int DeckController::xfAssign() const {
    const int s = m_ch.xfSide.load();
    return s < 0 ? (m_index % 2 == 0 ? 0 : 2) : s;
}

void DeckController::setXfAssign(int side) {
    side = std::clamp(side, 0, 2);
    if (side == xfAssign()) return;
    m_ch.xfSide.store(side);
    emit mixerChanged();
}

QString DeckController::title() const { return m_track ? m_track->title : QString(); }
QString DeckController::artist() const { return m_track ? m_track->artist : QString(); }
QString DeckController::musicalKey() const { return m_track ? m_track->musicalKey : QString(); }
QString DeckController::keyName() const { return m_track ? keyFromCamelot(m_track->musicalKey).name() : QString(); }
bool DeckController::keyCompatibleWith(const QString& camelot) const {
    return m_track && keysCompatible(m_track->musicalKey, normalizeKeyToCamelot(camelot));
}
QString DeckController::filePath() const { return m_track ? m_track->path : QString(); }
double DeckController::duration() const { return m_track ? m_track->durationSec() : 0.0; }
double DeckController::trackBpm() const { return m_track ? m_track->bpm : 0.0; }
double DeckController::bpm() const { return m_track ? m_track->bpm * m_deck.baseRate() : 0.0; }

double DeckController::position() const {
    return m_track ? m_deck.position.load() / m_track->sampleRate : 0.0;
}
double DeckController::progress() const {
    return (m_track && m_track->frames > 0) ? m_deck.position.load() / static_cast<double>(m_track->frames) : 0.0;
}
double DeckController::beatPhase() const {
    if (!m_track || m_track->bpm <= 0) return 0.0;
    double ph = std::fmod(m_track->beatAt(m_deck.position.load()), 1.0);
    if (ph < 0) ph += 1.0;
    return ph;
}

int DeckController::beatIndex() const {
    if (!m_track || m_track->bpm <= 0) return 0;
    return static_cast<int>(std::floor(m_track->beatAt(m_deck.position.load())));
}

QVariantList DeckController::hotCues() const {
    QVariantList l;
    const double sr = m_track ? m_track->sampleRate : 48000.0;
    for (double h : m_hot) l << (h < 0 ? -1.0 : h / sr);
    return l;
}

double DeckController::loopStart() const { return m_track ? m_deck.loopStart.load() / m_track->sampleRate : 0; }
double DeckController::loopEnd() const { return m_track ? m_deck.loopEnd.load() / m_track->sampleRate : 0; }

// ------------------------------------------------------------------ carga
void DeckController::load(const QString& pathOrUrl) {
    QString path = pathOrUrl;
    if (path.startsWith(QLatin1String("file:"))) path = QUrl(pathOrUrl).toLocalFile();
    if (path.isEmpty()) return;

    const int serial = ++m_loadSerial;
    m_loading = true;
    emit loadingChanged();
    if (!m_error.isEmpty()) { m_error.clear(); emit errorChanged(); }

    const double sr = m_engine->sampleRate();
    auto* watcher = new QFutureWatcher<std::shared_ptr<Track>>(this);
    auto errPtr = std::make_shared<QString>();
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, serial, errPtr]() {
        watcher->deleteLater();
        if (serial != m_loadSerial) return;
        m_loading = false;
        emit loadingChanged();
        std::shared_ptr<Track> t = watcher->result();
        if (!t) {
            m_error = *errPtr;
            emit errorChanged();
            return;
        }
        installTrack(t);
    });
    watcher->setFuture(QtConcurrent::run([path, sr, errPtr]() -> std::shared_ptr<Track> {
        QString err;
        auto t = loadAndAnalyze(path, sr, &err);
        if (!t) { *errPtr = err; return nullptr; }
        return std::shared_ptr<Track>(t.release());
    }));
}

void DeckController::installTrack(std::shared_ptr<Track> t, std::shared_ptr<StemData> stems) {
    // Mantener viva la pista anterior (y sus stems) un momento: el hilo de audio podría estar leyéndola.
    if (t == m_track) return;
    if (m_autoNudge) { m_deck.nudge.store(0.0); m_autoNudge = false; }
    std::shared_ptr<Track> old = m_track;
    std::shared_ptr<StemData> oldStems = m_stems;
    if (m_stemJob) m_stemJob->cancel = true;
    m_stemJob.reset();
    m_stems = stems;   // Sandbox: al volver, la pista trae sus stems ya separados
    m_stemsState = stems ? 2 : 0;
    m_stemsProgress = stems ? 1 : 0;
    m_stemsError.clear();
    m_track = t;
    m_deck.setTrack(m_track.get());
    if (old || oldStems) QTimer::singleShot(2000, this, [old, oldStems]() {});

    // Restaurar estado guardado en la biblioteca (beatgrid editado, cues, hot cues)
    // (la biblioteca guarda posiciones en segundos; el motor trabaja en cuadros)
    const double sr = m_track->sampleRate;
    const TrackState st = LibraryDb::state(m_track->path);
    if (st.gridLocked && st.bpm > 0) {
        m_track->fluidGrid.store(false);   // la rejilla que editaste (o importaste) manda
        m_track->bpm = st.bpm;
        m_track->firstBeat = std::max(0.0, st.firstBeat) * sr;
    } else {
        TrackTags tg;
        tg.title = m_track->title;
        tg.artist = m_track->artist;
        LibraryDb::saveAnalysis(m_track->path, m_track->bpm, m_track->firstBeat / sr, m_track->durationSec(), tg,
                                m_track->musicalKey);
    }
    m_cue = st.cue >= 0 ? st.cue * sr : m_track->firstBeat;
    for (int i = 0; i < kHotCueCount; ++i) {
        const double h = st.hotCues.value(i, -1.0);
        m_hot[i] = h >= 0 ? h * sr : -1.0;
    }
    m_hotNames = st.hotNames;
    m_hotColors = st.hotColors;
    m_savedLoops = st.loops;
    m_historyLogged = false;
    m_deck.requestSeek(m_cue);
    m_loopBeats = 4;
    emit trackChanged();
    emit cuesChanged();
    emit loopChanged();
    emit tempoChanged();
    if (m_deck.keyShift.load() != 0) { m_deck.keyShift.store(0); emit keyLockChanged(); }   // cada pista empieza en su tono
    loadKaraoke(m_track->path);
    m_video.open(m_track->path);
    emit trackLoaded(m_track->path, m_track->bpm, m_track->musicalKey);
    updateSections();
    emit stemsChanged();
    if (!stems && stemsAvailable() && QSettings().value("stems/auto", true).toBool()) prepareStems();
}

void DeckController::eject() {
    if (playing()) return;
    std::shared_ptr<Track> old = m_track;
    std::shared_ptr<StemData> oldStems = m_stems;
    if (m_stemJob) m_stemJob->cancel = true;
    m_stemJob.reset();
    m_stems.reset();
    m_stemsState = 0;
    m_deck.setTrack(nullptr);
    m_track.reset();
    if (old || oldStems) QTimer::singleShot(2000, this, [old, oldStems]() {});
    updateSections();
    loadKaraoke(QString());
    m_video.close();
    emit stemsChanged();
    emit trackChanged();
}

// ------------------------------------------------------------------ transporte
void DeckController::playPause() {
    if (!m_track) return;
    m_cuePreview = false;
    if (m_deck.spin.load() != 0) {   // play durante el freno o el backspin: sigue tocando
        m_deck.spin.store(0);
        m_deck.playing.store(true);
        emit playingChanged();
        return;
    }
    if (m_deck.reachedEnd.load()) { m_deck.reachedEnd.store(false); m_deck.requestSeek(m_cue); }
    m_deck.playing.store(!m_deck.playing.load());
    if (m_deck.playing.load() && !m_historyLogged) {
        m_historyLogged = true;
        LibraryDb::addHistory(m_track->path, m_index);
        emit played(m_track->path);
    }
    emit playingChanged();
}

void DeckController::saveHotCues() {
    if (!m_track) return;
    QVector<double> h(kHotCueCount);
    for (int i = 0; i < kHotCueCount; ++i) h[i] = m_hot[i] >= 0 ? m_hot[i] / m_track->sampleRate : -1.0;
    LibraryDb::saveHotCues(m_track->path, h);
}

// ------------------------------------------------------------------ beatgrid
void DeckController::setGrid(double bpm, double firstBeat) {
    if (!m_track || bpm <= 0) return;
    // La pista es inmutable para el hilo de audio salvo bpm/firstBeat, que sólo lee la UI.
    m_track->fluidGrid.store(false);   // editar la rejilla vuelve al tempo fijo
    m_track->bpm = bpm;
    m_track->firstBeat = std::max(0.0, firstBeat);
    LibraryDb::saveGrid(m_track->path, m_track->bpm, m_track->firstBeat / m_track->sampleRate);
    emit tempoChanged();
    emit trackChanged();
    emit trackLoaded(m_track->path, m_track->bpm, m_track->musicalKey);
    updateSections();
}
void DeckController::bpmDouble() { if (m_track && m_track->bpm > 0) setGrid(m_track->bpm * 2, m_track->firstBeat); }
void DeckController::bpmHalve() { if (m_track && m_track->bpm > 0) setGrid(m_track->bpm / 2, m_track->firstBeat); }
void DeckController::gridShift(double ms) {
    if (!m_track || m_track->bpm <= 0) return;
    double fb = m_track->firstBeat + ms / 1000.0 * m_track->sampleRate;
    const double bl = m_track->beatLength();
    while (fb < 0) fb += bl;
    setGrid(m_track->bpm, fb);
}
void DeckController::gridSetBeatHere() {
    if (!m_track || m_track->bpm <= 0) return;
    const double bl = m_track->beatLength();
    setGrid(m_track->bpm, std::fmod(m_deck.position.load(), bl));
}
void DeckController::tapBpm() {
    const qint64 t = m_tapTimer.isValid() ? m_tapTimer.restart() : (m_tapTimer.start(), 0);
    if (t <= 0 || t > 2000) { m_taps.clear(); return; }
    m_taps.append(t);
    if (m_taps.size() > 8) m_taps.removeFirst();
    if (m_taps.size() >= 3 && m_track) {
        double avg = 0;
        for (qint64 v : m_taps) avg += static_cast<double>(v);
        avg /= m_taps.size();
        const double bpmNative = 60000.0 / avg / m_deck.baseRate();
        setGrid(std::round(bpmNative * 100) / 100, m_track->firstBeat);
    }
}

void DeckController::stop() {
    m_deck.playing.store(false);
    m_deck.requestSeek(m_cue);
    emit playingChanged();
}

double DeckController::quantized(double frame) const {
    if (!m_quantize || !m_track || m_track->bpm <= 0) return frame;
    return std::max(0.0, m_track->frameOfBeat(std::round(m_track->beatAt(frame))));
}

void DeckController::cueDown() {
    if (!m_track) return;
    m_cueHeld = true;
    if (m_deck.playing.load()) {
        m_deck.playing.store(false);
        m_deck.requestSeek(m_cue);
    } else {
        const double pos = m_deck.position.load();
        if (std::abs(pos - m_cue) < m_track->sampleRate * 0.02) {
            m_cuePreview = true;                       // vista previa mientras se mantiene
            m_deck.playing.store(true);
        } else {
            m_cue = quantized(pos);
            m_deck.requestSeek(m_cue);
            LibraryDb::saveCue(m_track->path, m_cue / m_track->sampleRate);
            emit cuesChanged();
        }
    }
    emit playingChanged();
}

void DeckController::cueUp() {
    m_cueHeld = false;
    if (m_cuePreview) {
        m_cuePreview = false;
        m_deck.playing.store(false);
        m_deck.requestSeek(m_cue);
        emit playingChanged();
    }
}

void DeckController::seekFraction(double f) {
    if (!m_track) return;
    m_deck.reachedEnd.store(false);
    m_deck.requestSeek(std::clamp(f, 0.0, 1.0) * static_cast<double>(m_track->frames));
}

void DeckController::seekSeconds(double sec) {
    if (!m_track) return;
    m_deck.reachedEnd.store(false);
    m_deck.requestSeek(std::clamp(sec * m_track->sampleRate, 0.0, static_cast<double>(m_track->frames)));
}

// Busca «cancion.cdg» / «cancion.lrc» junto a «cancion.mp3» (sin importar mayúsculas en la extensión).
void DeckController::loadKaraoke(const QString& audioPath) {
    m_cdg = std::make_unique<CdgPlayer>();
    m_lyrics = Lyrics();
    m_lyricsLines.clear();
    if (!audioPath.isEmpty()) {
        const QFileInfo fi(audioPath);
        const QString base = fi.dir().filePath(fi.completeBaseName());
        for (const char* ext : {".cdg", ".CDG", ".Cdg"})
            if (QFileInfo::exists(base + ext)) { m_cdg->load(base + ext); break; }
        for (const char* ext : {".lrc", ".LRC", ".Lrc"})
            if (QFileInfo::exists(base + ext)) { m_lyrics.load(base + ext); break; }
        if (m_lyrics.isEmpty() && QFileInfo::exists(lyricsCachePath(audioPath))) m_lyrics.load(lyricsCachePath(audioPath));
        if (m_lyrics.isEmpty() && MidiFile::isMidiFile(audioPath)) {   // .kar: la letra viene dentro del MIDI
            MidiFile midi;
            if (midi.load(audioPath)) m_lyrics.setLines(midi.lyrics(), midi.title(), midi.artist());
        }
        for (const LrcLine& l : m_lyrics.lines()) m_lyricsLines << l.text;
    }
    m_lyricLine = -1;
    m_lyricProgress = 0;
    emit karaokeChanged();
    emit lyricChanged();
}

const QImage& DeckController::cdgFrame() {
    static const QImage empty;
    if (!m_cdg->isLoaded() || !m_track) return empty;
    return m_cdg->frameAt(m_deck.position.load() / m_track->sampleRate);
}

void DeckController::updateLyric(double s) {
    if (m_lyrics.isEmpty()) return;
    const int line = m_lyrics.lineAt(s);
    const double prog = m_lyrics.progressAt(s, line);
    if (line != m_lyricLine || std::abs(prog - m_lyricProgress) > 0.004) {
        m_lyricLine = line;
        m_lyricProgress = prog;
        emit lyricChanged();
    }
}

void DeckController::updateSections() {
    m_sections = m_track ? analyzeStructure(*m_track) : std::vector<Section>{};
    m_sectionsVar.clear();
    for (const Section& s : m_sections)
        m_sectionsVar << QVariantMap{{"start", s.start}, {"end", s.end}, {"kind", int(s.kind)},
                                     {"name", Section::name(s.kind)}, {"bars", s.bars}};
    m_sectionIndex = -1;
    emit sectionsChanged();
    emit sectionIndexChanged();
}

void DeckController::jumpToSection(int i) {
    if (!m_track || i < 0 || i >= int(m_sections.size())) return;
    double target = m_sections[i].start * m_track->sampleRate;
    if (playing() && m_quantize && m_track->bpm > 0) {
        // Mantener la posición dentro del compás para no perder el ritmo.
        const double bar = 4 * m_track->beatLength();
        double ph = std::fmod(m_deck.position.load() - m_track->firstBeat, bar);
        if (ph < 0) ph += bar;
        double t0 = std::fmod(target - m_track->firstBeat, bar);
        if (t0 < 0) t0 += bar;
        target = target - t0 + ph;
    }
    m_deck.reachedEnd.store(false);
    m_deck.requestSeek(std::clamp(target, 0.0, static_cast<double>(m_track->frames)));
}

void DeckController::play() {
    if (m_track && !m_deck.playing.load()) playPause();
}

void DeckController::pause() {
    if (!m_deck.playing.load()) return;
    m_deck.playing.store(false);
    emit playingChanged();
}

void DeckController::setFluidGrid(bool on) {
    if (!hasFluidGrid() || on == fluidGrid()) return;
    m_track->fluidGrid.store(on);
    emit trackChanged();
    updateSections();
}

void DeckController::setStabilizer(bool on) {
    if (on == m_deck.stabilize.load()) return;
    m_deck.stabilize.store(on);
    QSettings().setValue("deck/stabilizer", on);
    emit tempoChanged();
}

double DeckController::localBpm() const {
    if (!m_track || m_track->bpm <= 0) return 0.0;
    if (!m_track->hasFluidGrid() || m_deck.stabilize.load()) return bpm();
    const double bl = m_track->localBeatLength(m_deck.position.load());
    return bl > 0 ? m_track->sampleRate * 60.0 / bl * m_deck.baseRate() : bpm();
}

void DeckController::matchTempo() {
    DeckController* const p = syncTarget();
    if (!m_track || !p || !p->m_track || m_track->bpm <= 0 || p->m_track->bpm <= 0)
        return;
    double ratio = p->localBpm() / (localBpm() / m_deck.baseRate());
    while (ratio > 1.5) ratio /= 2.0;
    while (ratio < 0.67) ratio *= 2.0;
    const double absPitch = ratio - 1.0;
    static const double ranges[] = {0.08, 0.16, 0.25, 0.5, 1.0};
    if (std::abs(absPitch) > m_range) {
        for (double r : ranges) if (r >= std::abs(absPitch)) { m_range = r; break; }
    }
    m_pitch = std::clamp(absPitch / m_range, -1.0, 1.0);
    applyPitch();
}

void DeckController::hotCue(int i) {
    if (!m_track || i < 0 || i >= kHotCueCount) return;
    if (m_hot[i] < 0) {
        m_hot[i] = quantized(m_deck.position.load());
        saveHotCues();
        emit cuesChanged();
    } else {
        m_deck.reachedEnd.store(false);
        m_deck.requestSeek(m_hot[i]);
        if (!m_deck.playing.load()) {
            m_deck.playing.store(true);
            emit playingChanged();
        }
    }
}

void DeckController::clearHotCue(int i) {
    if (!m_track || i < 0 || i >= kHotCueCount) return;
    m_hot[i] = -1;
    saveHotCues();
    if (!m_hotNames[i].isEmpty() || !m_hotColors[i].isEmpty()) {
        m_hotNames[i].clear();
        m_hotColors[i].clear();
        LibraryDb::saveHotCueInfo(m_track->path, m_hotNames, m_hotColors);
    }
    emit cuesChanged();
}

// ------------------------------------------------------------------ POI: nombres, colores y loops guardados
void DeckController::setHotCueName(int i, const QString& name) {
    if (!m_track || i < 0 || i >= kHotCueCount) return;
    m_hotNames[i] = name.simplified().left(40);
    LibraryDb::saveHotCueInfo(m_track->path, m_hotNames, m_hotColors);
    emit cuesChanged();
}

void DeckController::setHotCueColor(int i, const QString& color) {
    if (!m_track || i < 0 || i >= kHotCueCount) return;
    static const QRegularExpression re(QStringLiteral("^#[0-9A-Fa-f]{6}$"));
    m_hotColors[i] = re.match(color).hasMatch() ? color.toLower() : QString();
    LibraryDb::saveHotCueInfo(m_track->path, m_hotNames, m_hotColors);
    emit cuesChanged();
}

void DeckController::setHotCuePage(int p) {
    p = std::clamp(p, 0, kHotCueCount / 8 - 1);
    if (p == m_hotPage) return;
    m_hotPage = p;
    emit cuesChanged();
}

QVariantList DeckController::savedLoops() const {
    QVariantList out;
    const double bl = (m_track && m_track->bpm > 0) ? 60.0 / m_track->bpm : 0;
    for (const SavedLoop& l : m_savedLoops)
        out << QVariantMap{{"name", l.name}, {"start", l.start}, {"end", l.end},
                           {"beats", bl > 0 ? std::round((l.end - l.start) / bl * 100) / 100 : 0.0}};
    return out;
}

int DeckController::saveCurrentLoop(const QString& name) {
    if (!m_track || !m_deck.loopActive.load()) return -1;
    const double sr = m_track->sampleRate;
    SavedLoop l{m_deck.loopStart.load() / sr, m_deck.loopEnd.load() / sr, name.simplified().left(40)};
    if (l.end <= l.start) return -1;
    if (l.name.isEmpty()) l.name = tr("Loop %1").arg(m_savedLoops.size() + 1);
    m_savedLoops << l;
    LibraryDb::saveLoops(m_track->path, m_savedLoops);
    emit cuesChanged();
    return int(m_savedLoops.size()) - 1;
}

void DeckController::recallLoop(int i) {
    if (!m_track || i < 0 || i >= m_savedLoops.size()) return;
    const SavedLoop& l = m_savedLoops[i];
    const double sr = m_track->sampleRate;
    const double bl = m_track->bpm > 0 ? m_track->beatLength() : sr * 0.5;
    m_loopBeats = (l.end - l.start) * sr / bl;
    m_deck.loopStart.store(l.start * sr);
    m_deck.loopEnd.store(l.end * sr);
    m_deck.loopActive.store(true);
    m_deck.reachedEnd.store(false);
    m_deck.requestSeek(l.start * sr);
    emit loopChanged();
}

void DeckController::renameLoop(int i, const QString& name) {
    if (!m_track || i < 0 || i >= m_savedLoops.size()) return;
    m_savedLoops[i].name = name.simplified().left(40);
    LibraryDb::saveLoops(m_track->path, m_savedLoops);
    emit cuesChanged();
}

void DeckController::deleteLoop(int i) {
    if (!m_track || i < 0 || i >= m_savedLoops.size()) return;
    m_savedLoops.removeAt(i);
    LibraryDb::saveLoops(m_track->path, m_savedLoops);
    emit cuesChanged();
}

// ------------------------------------------------------------------ tempo y sync
void DeckController::applyPitch() {
    m_deck.pitch.store(m_pitch * m_range);
    emit tempoChanged();
}

void DeckController::setPitch(double p) {
    p = std::clamp(p, -1.0, 1.0);
    if (p == m_pitch) return;
    m_pitch = p;
    applyPitch();
}

void DeckController::setPitchRange(double r) {
    if (r <= 0 || r == m_range) return;
    const double abs = m_pitch * m_range;          // conservar el tempo real
    m_range = r;
    m_pitch = std::clamp(abs / m_range, -1.0, 1.0);
    applyPitch();
}

void DeckController::setKeyShift(int s) {
    s = std::clamp(s, -6, 6);
    if (s == m_deck.keyShift.load()) return;
    m_deck.keyShift.store(s);
    emit keyLockChanged();
}

void DeckController::setKeyLock(bool on) {
    if (on == m_deck.keyLock.load()) return;
    m_deck.keyLock.store(on);
    emit keyLockChanged();
}

void DeckController::setSyncLock(bool on) {
    if (on == m_syncLock) return;
    m_syncLock = on;
    if (!on && m_autoNudge) { m_deck.nudge.store(0.0); m_autoNudge = false; }
    if (on) sync();
    emit syncLockChanged();
}

void DeckController::sync() {
    DeckController* const p = syncTarget();
    if (!m_track || !p || !p->m_track || m_track->bpm <= 0 || p->m_track->bpm <= 0)
        return;
    matchTempo();

    // Alinear fase si el otro deck suena
    if (p->playing()) {
        double d = p->beatPhase() - beatPhase();
        if (d > 0.5) d -= 1.0;
        if (d < -0.5) d += 1.0;
        const double newPos = m_deck.position.load() + d * m_track->localBeatLength(m_deck.position.load());
        if (newPos >= 0) m_deck.requestSeek(newPos);
    }
}

void DeckController::nudge(double amount) { m_deck.nudge.store(amount); }

void DeckController::scratchBegin() {
    m_deck.scratchRate.store(0.0);
    m_deck.scratchActive.store(true);
}
void DeckController::scratchMove(double rate) { m_deck.scratchRate.store(std::clamp(rate, -8.0, 8.0)); }
void DeckController::scratchEnd() { m_deck.scratchActive.store(false); }

// ------------------------------------------------------------------ loops
void DeckController::setLoop(double start, double beats) {
    if (!m_track) return;
    const double bl = m_track->bpm > 0 ? m_track->beatLength() : m_track->sampleRate * 0.5;
    m_loopBeats = beats;
    m_deck.loopStart.store(start);
    m_deck.loopEnd.store(m_track->hasFluidGrid() ? m_track->frameOfBeat(m_track->beatAt(start) + beats) : start + beats * bl);
    m_deck.loopActive.store(true);
    emit loopChanged();
}

void DeckController::autoLoop(double beats) {
    if (!m_track) return;
    if (m_deck.loopActive.load() && std::abs(m_loopBeats - beats) < 1e-6) { loopExit(); return; }
    double start = m_deck.position.load();
    if (m_quantize && m_track->bpm > 0) {
        start = m_track->frameOfBeat(std::floor(m_track->beatAt(start) + 0.02));
        if (start < 0) start = 0;
    }
    setLoop(start, beats);
}

void DeckController::loopHalve() {
    if (!m_deck.loopActive.load() || m_loopBeats <= 1.0 / 32) return;
    setLoop(m_deck.loopStart.load(), m_loopBeats / 2);
    const double pos = m_deck.position.load();
    if (pos >= m_deck.loopEnd.load())
        m_deck.requestSeek(m_deck.loopStart.load() + std::fmod(pos - m_deck.loopStart.load(),
                                                              m_deck.loopEnd.load() - m_deck.loopStart.load()));
}

void DeckController::loopDouble() {
    if (!m_deck.loopActive.load() || m_loopBeats >= 64) return;
    setLoop(m_deck.loopStart.load(), m_loopBeats * 2);
}

void DeckController::loopExit() {
    m_deck.loopActive.store(false);
    emit loopChanged();
}

// ------------------------------------------------------------------ interpretación
void DeckController::applySlip() { m_deck.slip.store(m_slipUser || m_slipHold > 0 || m_slipRelease); }
void DeckController::holdSlip() { ++m_slipHold; m_slipRelease = false; applySlip(); }
void DeckController::releaseSlip() {
    if (m_slipHold > 0) --m_slipHold;
    // El motor regresa a la posición de slip en el siguiente bloque; hasta entonces el slip sigue encendido
    if (m_slipHold == 0 && !m_slipUser) m_slipRelease = true;
    applySlip();
}

void DeckController::setReverse(bool on) {
    if (on == m_deck.reverse.load()) return;
    m_deck.reverse.store(on);
    emit performChanged();
}

void DeckController::setSlip(bool on) {
    if (on == m_slipUser) return;
    m_slipUser = on;
    applySlip();
    emit performChanged();
}

void DeckController::setPadMode(int m) {
    m = std::clamp(m, 0, 1);
    if (m == m_padMode) return;
    if (m_activeSlice >= 0) sliceRelease();
    m_padMode = m;
    emit performChanged();
}

void DeckController::setBrakeSeconds(double s) {
    m_deck.brakeSeconds.store(static_cast<float>(std::clamp(s, 0.1, 5.0)));
    emit performChanged();
}

void DeckController::brake() {
    if (!m_track || !m_deck.playing.load()) return;
    m_deck.spin.store(1);
}

void DeckController::backspin() {
    if (!m_track) return;
    m_deck.spin.store(2);
}

void DeckController::censor(bool down) {
    if (!m_track) return;
    if (down) { holdSlip(); setReverse(true); }
    else { setReverse(false); releaseSlip(); }
}

int DeckController::currentSlice() const {
    if (!m_track || m_track->bpm <= 0) return -1;
    const double bl = m_track->beatLength();
    const double beats = (m_deck.slipPosition.load() - m_track->firstBeat) / bl;
    if (beats < 0) return -1;
    return static_cast<int>(std::floor(beats)) % 8;
}

void DeckController::slicePress(int i) {
    if (!m_track || i < 0 || i > 7) return;
    const double bl = m_track->bpm > 0 ? m_track->beatLength() : m_track->sampleRate * 0.5;
    const double fb = m_track->bpm > 0 ? m_track->firstBeat : 0.0;
    // Ventana de 8 beats alrededor de donde va la pista (la posición de slip, si está repitiendo un tramo)
    const double ref = m_deck.slipPosition.load();
    const double window = fb + std::floor((ref - fb) / bl / 8.0) * 8.0 * bl;
    const double start = std::max(0.0, window + i * bl);
    if (!m_deck.playing.load()) { m_deck.requestSeek(start); return; }
    if (m_activeSlice < 0) holdSlip();
    m_activeSlice = i;
    setLoop(start, 1.0);          // primero el loop (así el slip guarda la posición actual) y luego el salto
    m_deck.requestSeek(start);
    emit performChanged();
}

void DeckController::sliceRelease() {
    if (m_activeSlice < 0) return;
    m_activeSlice = -1;
    loopExit();
    releaseSlip();
    emit performChanged();
}

void DeckController::beatJump(double beats) {
    if (!m_track) return;
    const double bl = m_track->bpm > 0 ? m_track->beatLength() : m_track->sampleRate * 0.5;
    const double pos = m_deck.position.load();
    const double np = m_track->hasFluidGrid() ? m_track->frameOfBeat(m_track->beatAt(pos) + beats) : pos + beats * bl;
    m_deck.requestSeek(std::clamp(np, 0.0, static_cast<double>(m_track->frames)));
}

// ------------------------------------------------------------------ mezclador
float DeckController::knobToEqDb(double v) {
    if (v <= -0.97) return -60.f;                         // kill
    if (v < 0) return static_cast<float>(-26.0 * std::pow(-v, 1.3));
    return static_cast<float>(6.0 * v);
}

void DeckController::setGain(double v) {
    m_gain = std::clamp(v, -1.0, 1.0);
    m_ch.gainDb.store(static_cast<float>(12.0 * m_gain));
    emit mixerChanged();
}
void DeckController::setEqHigh(double v) {
    m_eqHigh = std::clamp(v, -1.0, 1.0);
    m_ch.eqHighDb.store(knobToEqDb(m_eqHigh));
    emit mixerChanged();
}
void DeckController::setEqMid(double v) {
    m_eqMid = std::clamp(v, -1.0, 1.0);
    m_ch.eqMidDb.store(knobToEqDb(m_eqMid));
    emit mixerChanged();
}
void DeckController::setEqLow(double v) {
    m_eqLow = std::clamp(v, -1.0, 1.0);
    m_ch.eqLowDb.store(knobToEqDb(m_eqLow));
    emit mixerChanged();
}
void DeckController::setFilter(double v) {
    m_filter = std::clamp(v, -1.0, 1.0);
    m_ch.filter.store(static_cast<float>(m_filter));
    emit mixerChanged();
}
void DeckController::setVolume(double v) {
    m_volume = std::clamp(v, 0.0, 1.0);
    m_ch.fader.store(static_cast<float>(m_volume));
    emit mixerChanged();
}
void DeckController::setPfl(bool on) {
    m_ch.pfl.store(on);
    emit mixerChanged();
}

// ------------------------------------------------------------------ efectos
void DeckController::setFxType(int t) {
    t = std::clamp(t, 0, static_cast<int>(EffectUnit::Count) - 1);
    if (t == m_fx.type.load()) return;
    m_fx.type.store(t);
    emit fxChanged();
}
void DeckController::setFxWet(double w) {
    m_fx.wet.store(static_cast<float>(std::clamp(w, 0.0, 1.0)));
    emit fxChanged();
}
void DeckController::setFxBeats(double b) {
    m_fx.beats.store(static_cast<float>(std::clamp(b, 0.0625, 8.0)));
    emit fxChanged();
}
QStringList DeckController::fxNames() const {
    QStringList l;
    for (int i = 0; i < EffectUnit::Count; ++i) l << QCoreApplication::translate("jx", EffectUnit::name(i));
    return l;
}

// ------------------------------------------------------------------ efecto CLAP
DeckController::~DeckController() {
    if (m_plugin) m_engine->setPlugin(m_index, nullptr);
}

QString DeckController::pluginName() const { return m_plugin ? m_plugin->name() : QString(); }
bool DeckController::pluginBypass() const { return m_plugin && m_plugin->bypass.load(); }

void DeckController::setPluginBypass(bool b) {
    if (!m_plugin || b == pluginBypass()) return;
    m_plugin->bypass.store(b);
    emit pluginChanged();
}

QVariantList DeckController::pluginParams() const {
    QVariantList out;
    if (!m_plugin) return out;
    for (const ClapPlugin::Param& p : m_plugin->params())
        out << QVariantMap{{"id", int(p.id)}, {"name", p.name}, {"min", p.min}, {"max", p.max}, {"def", p.def}, {"value", p.value}};
    return out;
}

bool DeckController::loadPlugin(const QString& path, const QString& id) {
    QString err;
    std::unique_ptr<ClapPlugin> p = ClapPlugin::load(path, id, m_engine->sampleRate(), AudioEngine::kMaxBlockFrames, &err);
    if (!p) { m_pluginError = err; emit pluginChanged(); return false; }
    m_engine->setPlugin(m_index, p.get());   // devuelve cuando el anterior ya no se usa
    m_plugin = std::move(p);
    m_pluginError.clear();
    QSettings().setValue(QStringLiteral("plugins/deck%1").arg(m_index), QStringList{path, id});
    emit pluginChanged();
    return true;
}

void DeckController::unloadPlugin() {
    if (!m_plugin) return;
    m_engine->setPlugin(m_index, nullptr);
    m_plugin.reset();
    QSettings().remove(QStringLiteral("plugins/deck%1").arg(m_index));
    emit pluginChanged();
}

void DeckController::setPluginParam(int id, double value) {
    if (!m_plugin) return;
    m_plugin->setParam(uint32_t(id), value);
    emit pluginChanged();
}

// ------------------------------------------------------------------ stems
QVariantList DeckController::stemOn() const {
    return {m_stemOn[0], m_stemOn[1], m_stemOn[2], m_stemOn[3], m_stemOn[4]};
}

void DeckController::applyStemGains() {
    for (int i = 0; i < 5; ++i) m_deck.stemGain[i].store(m_stemOn[i] ? 1.f : 0.f);
    emit stemsChanged();
}

void DeckController::setStem(int i, bool on) {
    if (i < 0 || i > 4) return;
    m_stemOn[i] = on;
    applyStemGains();
    if (m_stemsState == 0 && m_track) prepareStems();
}

void DeckController::toggleStem(int i) { if (i >= 0 && i < 5) setStem(i, !m_stemOn[i]); }

void DeckController::acapella() {
    const bool only = m_stemOn[0] && !m_stemOn[1] && !m_stemOn[2] && !m_stemOn[3] && !m_stemOn[4];
    for (int i = 0; i < 5; ++i) m_stemOn[i] = only ? true : (i == 0);
    applyStemGains();
    if (m_stemsState == 0 && m_track) prepareStems();
}

void DeckController::instrumental() {
    const bool inst = !m_stemOn[0] && m_stemOn[1] && m_stemOn[2] && m_stemOn[3] && m_stemOn[4];
    for (int i = 0; i < 5; ++i) m_stemOn[i] = inst ? true : (i != 0);
    applyStemGains();
    if (m_stemsState == 0 && m_track) prepareStems();
}

void DeckController::prepareStems() {
    if (!m_track || m_stemsState == 1 || m_stemsState == 2) return;
    if (!stemsAvailable()) {
        m_stemsState = 3;
        m_stemsError = QCoreApplication::translate("jx", "Modelo de stems no instalado");
        emit stemsChanged();
        return;
    }
    m_stemsState = 1;
    m_stemsProgress = 0;
    m_stemsError.clear();
    emit stemsChanged();
    std::shared_ptr<Track> track = m_track;
    m_stemJob = StemsService::instance().separate(track, this, [this, track](std::shared_ptr<StemData> sd, QString err) {
        if (track != m_track) return;                 // la pista cambió mientras se separaba
        m_stemJob.reset();
        if (!sd) {
            m_stemsState = 3;
            m_stemsError = err.isEmpty() ? QCoreApplication::translate("jx", "No se pudieron separar los stems") : err;
        } else {
            m_stems = sd;
            m_track->stems.store(m_stems.get(), std::memory_order_release);
            m_stemsState = 2;
            m_stemsProgress = 1;
        }
        emit stemsChanged();
        emit stemsProgressChanged();
    });
}

bool DeckController::waitForStems(int ms) {
    QElapsedTimer t;
    t.start();
    while (m_stemsState == 1 && t.elapsed() < ms) QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    return m_stemsState == 2;
}

// ------------------------------------------------------------------ refresco
void DeckController::tick() {
    if (m_track && DeckVideo::isVideoFile(m_track->path)) {
        const bool scratching = m_deck.scratchActive.load();
        m_video.sync(m_deck.position.load() / m_track->sampleRate, playing() && !scratching,
                     m_deck.baseRate() * (1.0 + m_deck.nudge.load()));
    }
    if (m_stemJob && m_stemsState == 1) {
        const double p = m_stemJob->progress.load();
        if (std::abs(p - m_stemsProgress) > 0.005) { m_stemsProgress = p; emit stemsProgressChanged(); }
    }
    const double pos = m_deck.position.load();
    if (pos != m_lastPos) {
        m_lastPos = pos;
        emit positionChanged();
        if (m_track) updateLyric(pos / m_track->sampleRate);
        if (m_track && !m_sections.empty()) {
            const double s = pos / m_track->sampleRate;
            int idx = -1;
            for (int i = 0; i < int(m_sections.size()); ++i)
                if (s >= m_sections[i].start && s < m_sections[i].end) { idx = i; break; }
            if (idx != m_sectionIndex) { m_sectionIndex = idx; emit sectionIndexChanged(); }
        }
    }
    const bool pl = m_deck.playing.load();
    if (pl != m_lastPlaying) { m_lastPlaying = pl; emit playingChanged(); }
    if (m_slipRelease && !m_deck.slipping.load()) { m_slipRelease = false; applySlip(); }
    if (m_deck.reverse.load() != m_lastReverse || (m_deck.spin.load() != 0) != m_lastSpin) {
        m_lastReverse = m_deck.reverse.load(); m_lastSpin = m_deck.spin.load() != 0; emit performChanged();
    }

    const double pk = m_ch.peak.load();
    const double nl = std::max(pk, m_level * 0.86);
    if (std::abs(nl - m_level) > 1e-4) { m_level = nl; emit levelChanged(); }

    DeckController* const p = m_syncLock && !m_externalClock ? syncTarget() : nullptr;
    if (m_syncLock && p && p->m_track && m_track && m_track->bpm > 0 &&
        (!p->m_syncLock || m_index > p->m_index)) {
        double ratio = p->localBpm() / (localBpm() / m_deck.baseRate());
        while (ratio > 1.5) ratio /= 2.0;
        while (ratio < 0.67) ratio *= 2.0;
        const double want = std::clamp((ratio - 1.0) / m_range, -1.0, 1.0);
        if (std::abs(want - m_pitch) > 1e-9) { m_pitch = want; applyPitch(); }
        // Con tempo variable (Fluid BeatGrid) la fase se va corriendo: corregirla con empujones suaves
        if ((fluidGrid() || p->fluidGrid()) && playing() && p->playing() && !m_deck.scratchActive.load()) {
            double d = p->beatPhase() - beatPhase();
            if (d > 0.5) d -= 1.0;
            if (d < -0.5) d += 1.0;
            const double nudgeWant = std::abs(d) > 0.01 ? std::clamp(d * 0.6, -0.03, 0.03) : 0.0;
            m_deck.nudge.store(nudgeWant);
            m_autoNudge = nudgeWant != 0.0;
        } else if (m_autoNudge) { m_deck.nudge.store(0.0); m_autoNudge = false; }
    }
}

void DeckController::setExternalClock(bool on) {
    if (on == m_externalClock) return;
    m_externalClock = on;
    if (!on && m_autoNudge) { m_deck.nudge.store(0.0); m_autoNudge = false; }
}

void DeckController::followClock(double bpm, double phase) {
    if (!m_externalClock || !m_syncLock || !m_track || m_track->bpm <= 0 || bpm <= 0) return;
    double ratio = bpm / (localBpm() / m_deck.baseRate());
    while (ratio > 1.5) ratio /= 2.0;
    while (ratio < 0.67) ratio *= 2.0;
    const double want = std::clamp((ratio - 1.0) / m_range, -1.0, 1.0);
    if (std::abs(want - m_pitch) > 1e-9) { m_pitch = want; applyPitch(); }
    if (!playing() || m_deck.scratchActive.load() || phase < 0) {
        if (m_autoNudge) { m_deck.nudge.store(0.0); m_autoNudge = false; }
        return;
    }
    double d = phase - beatPhase();
    if (d > 0.5) d -= 1.0;
    if (d < -0.5) d += 1.0;
    if (std::abs(d) > 0.12 && (!m_clockJump.isValid() || m_clockJump.elapsed() > 1500)) {
        // Muy fuera de fase (acabas de activar el sync): saltar, como el botón SYNC
        const double pos = m_deck.position.load();
        const double np = pos + d * m_track->localBeatLength(pos);
        if (np >= 0) m_deck.requestSeek(np);
        m_clockJump.start();
        return;
    }
    const double nudgeWant = std::abs(d) > 0.005 ? std::clamp(d * 0.6, -0.03, 0.03) : 0.0;
    m_deck.nudge.store(nudgeWant);
    m_autoNudge = nudgeWant != 0.0;
}

} // namespace jx
