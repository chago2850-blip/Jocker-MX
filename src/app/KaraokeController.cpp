// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "KaraokeController.h"

#include <QCoreApplication>

#include "DeckController.h"
#include "Mixer.h"
#include "analysis/Analyzer.h"
#include "karaoke/Midi.h"
#include "library/LibraryDb.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QUrl>
#include <algorithm>

namespace jx {

KaraokeController::KaraokeController(DeckController* a, DeckController* b, Mixer* mixer, QObject* parent)
    : QObject(parent), m_a(a), m_b(b), m_mixer(mixer) {
    QSettings s;
    m_autoPlay = s.value("karaoke/autoPlay", false).toBool();
    const QJsonArray arr = QJsonDocument::fromJson(s.value("karaoke/singers").toString().toUtf8()).array();
    for (const QJsonValue& v : arr) {
        const QJsonObject o = v.toObject();
        m_list << Singer{o.value("name").toString(), o.value("path").toString(), o.value("key").toInt()};
    }
    m_bgEnabled = s.value("karaoke/bgEnabled", false).toBool();
    m_bgPlaylist = s.value("karaoke/bgPlaylist", 0).toLongLong();
    m_bgVolume = std::clamp(s.value("karaoke/bgVolume", 0.6).toDouble(), 0.1, 1.0);
    m_timer.setInterval(250);
    connect(&m_timer, &QTimer::timeout, this, &KaraokeController::poll);
    m_timer.start();
}

// ------------------------------------------------------------------ música de fondo
void KaraokeController::setBgEnabled(bool on) {
    if (on == m_bgEnabled) return;
    m_bgEnabled = on;
    QSettings().setValue("karaoke/bgEnabled", on);
    m_idle.invalidate();
    if (!on) stopBackground();
    emit settingsChanged();
    emit bgChanged();
}

void KaraokeController::setBgPlaylist(qint64 id) {
    if (id == m_bgPlaylist) return;
    m_bgPlaylist = id;
    m_bgIndex = 0;
    m_bgError.clear();
    QSettings().setValue("karaoke/bgPlaylist", id);
    emit settingsChanged();
    emit bgChanged();
}

void KaraokeController::setBgVolume(double v) {
    v = std::clamp(v, 0.1, 1.0);
    if (std::abs(v - m_bgVolume) < 1e-6) return;
    m_bgVolume = v;
    QSettings().setValue("karaoke/bgVolume", v);
    if (m_bg == Bg::Playing && m_bgDeck >= 0) deck(m_bgDeck)->setVolume(v);
    emit settingsChanged();
}

QString KaraokeController::bgStatus() const {
    if (!m_bgError.isEmpty()) return m_bgError;
    switch (m_bg) {
    case Bg::Loading: return QCoreApplication::translate("jx", "cargando…");
    case Bg::FadeIn: case Bg::Playing: return QCoreApplication::translate("jx", "sonando en el deck %1").arg(m_bgDeck == 0 ? 'A' : 'B');
    case Bg::FadeOut: return QCoreApplication::translate("jx", "bajando…");
    default: break;
    }
    if (!m_bgEnabled) return QStringLiteral("apagada");
    return m_bgPlaylist ? QCoreApplication::translate("jx", "entra sola cuando nadie canta") : QCoreApplication::translate("jx", "elige una lista");
}

void KaraokeController::setBg(Bg s) {
    if (s == m_bg) return;
    m_bg = s;
    m_bgClock.restart();
    emit bgChanged();
}

void KaraokeController::startBackground() {
    if (m_bg != Bg::Off && m_bg != Bg::FadeOut) return;
    int d;
    if (m_a->playing() && m_b->playing()) return;
    if (m_a->playing()) d = 1;
    else if (m_b->playing()) d = 0;
    else d = m_deck == 0 ? 1 : 0;   // no pisar el deck del último cantante
    if (m_bg == Bg::FadeOut && m_bgDeck >= 0) d = m_bgDeck;
    else m_bgPrevVolume = deck(d)->volume();
    loadBackground(d);
}

void KaraokeController::loadBackground(int d) {
    const QStringList paths = m_bgPlaylist ? LibraryDb::playlistPaths(m_bgPlaylist) : QStringList();
    if (paths.isEmpty()) {
        m_bgError = m_bgPlaylist ? QCoreApplication::translate("jx", "la lista está vacía") : QCoreApplication::translate("jx", "elige una lista");
        setBg(Bg::Off);
        emit bgChanged();
        return;
    }
    m_bgError.clear();
    const QString path = paths.value(m_bgIndex++ % int(paths.size()));
    m_bgDeck = d;
    DeckController* dc = deck(d);
    if (m_bgPending) disconnect(m_bgPending);
    m_bgPending = connect(dc, &DeckController::trackLoaded, this, [this, dc, path, d](const QString& loaded) {
        if (loaded != path || m_bg != Bg::Loading) return;
        disconnect(m_bgPending);
        dc->seekSeconds(0.0);
        dc->setVolume(0.0);
        const DeckController* singer = m_deck >= 0 && m_deck != d ? deck(m_deck) : nullptr;
        if (!singer || !singer->playing()) m_mixer->setCrossfader(d == 0 ? -1.0 : 1.0);
        dc->play();
        QString title, artist;
        guessTitleArtist(path, &title, &artist);
        const TrackRow r = LibraryDb::trackInfo(path);
        m_bgTitle = !r.artist.isEmpty() ? r.artist + QStringLiteral(" - ") + r.title : (artist.isEmpty() ? title : artist + QStringLiteral(" - ") + title);
        setBg(Bg::FadeIn);
        emit bgChanged();
    });
    setBg(Bg::Loading);
    dc->load(path);
}

void KaraokeController::stopBackground() {
    if (m_bg == Bg::Off || m_bg == Bg::FadeOut) return;
    if (m_bg == Bg::Loading) {
        if (m_bgPending) disconnect(m_bgPending);
        m_bgDeck = -1;
        setBg(Bg::Off);
        return;
    }
    m_bgFadeFrom = deck(m_bgDeck)->volume();
    setBg(Bg::FadeOut);
}

void KaraokeController::poll() {
    DeckController* singer = m_deck >= 0 && m_deck != m_bgDeck ? deck(m_deck) : nullptr;
    const bool singing = singer && singer->playing();
    DeckController* bg = m_bgDeck >= 0 ? deck(m_bgDeck) : nullptr;
    switch (m_bg) {
    case Bg::Off:
        if (m_bgEnabled && m_bgPlaylist && !m_a->playing() && !m_b->playing()) {
            if (!m_idle.isValid()) m_idle.start();
            else if (m_idle.elapsed() >= kIdleMs) { m_idle.invalidate(); startBackground(); }
        } else {
            m_idle.invalidate();
        }
        break;
    case Bg::Loading:
        if (m_bgClock.elapsed() > 20000) { m_bgDeck = -1; setBg(Bg::Off); }   // no cargó
        break;
    case Bg::FadeIn:
    case Bg::Playing: {
        if (singing) { stopBackground(); break; }
        if (m_bg == Bg::FadeIn) {
            const double f = std::min(1.0, m_bgClock.elapsed() / double(kFadeInMs));
            bg->setVolume(m_bgVolume * f);
            if (f >= 1.0) setBg(Bg::Playing);
        }
        const bool ended = bg->loaded() && bg->duration() > 0 && bg->position() >= bg->duration() - 0.4;
        if (ended) { loadBackground(m_bgDeck); break; }       // siguiente de la lista
        if (!bg->playing() && m_bgClock.elapsed() > 1000) {    // el DJ la paró a mano
            bg->setVolume(m_bgPrevVolume);
            m_bgDeck = -1;
            setBg(Bg::Off);
        }
        break;
    }
    case Bg::FadeOut: {
        const double f = std::min(1.0, m_bgClock.elapsed() / double(kFadeOutMs));
        bg->setVolume(m_bgFadeFrom * (1.0 - f));
        if (f >= 1.0) {
            bg->pause();
            bg->setVolume(m_bgPrevVolume);
            if (m_xfPending >= 0) { m_mixer->setCrossfader(m_xfPending == 0 ? -1.0 : 1.0); m_xfPending = -1; }
            m_bgDeck = -1;
            m_idle.invalidate();
            setBg(Bg::Off);
        }
        break;
    }
    }
}

DeckController* KaraokeController::deck(int i) const { return i == 0 ? m_a : m_b; }

bool KaraokeController::hasKaraokeFiles(const QString& audioPath) {
    const QFileInfo fi(audioPath.startsWith(QLatin1String("file:")) ? QUrl(audioPath).toLocalFile() : audioPath);
    const QString base = fi.dir().filePath(fi.completeBaseName());
    for (const char* ext : {".cdg", ".CDG", ".lrc", ".LRC"})
        if (QFileInfo::exists(base + ext)) return true;
    if (QFileInfo::exists(lyricsCachePath(fi.filePath()))) return true;
    if (MidiFile::isMidiFile(fi.filePath())) {   // .kar (o .mid con letra)
        if (fi.suffix().compare(QLatin1String("kar"), Qt::CaseInsensitive) == 0) return true;
        MidiFile m;
        return m.load(fi.filePath()) && m.hasLyrics();
    }
    return false;
}

QVariantList KaraokeController::singers() const {
    QVariantList out;
    for (const Singer& s : m_list) {
        const TrackRow r = LibraryDb::trackInfo(s.path);
        QString title = r.title, artist = r.artist;
        if (artist.isEmpty()) guessTitleArtist(s.path, &title, &artist);
        out << QVariantMap{{"name", s.name}, {"path", s.path}, {"title", title}, {"artist", artist},
                           {"key", s.key}, {"karaoke", hasKaraokeFiles(s.path)}};
    }
    return out;
}

void KaraokeController::save() {
    QJsonArray arr;
    for (const Singer& s : m_list) arr.append(QJsonObject{{"name", s.name}, {"path", s.path}, {"key", s.key}});
    QSettings().setValue("karaoke/singers", QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)));
    emit singersChanged();
}

void KaraokeController::setAutoPlay(bool on) {
    if (on == m_autoPlay) return;
    m_autoPlay = on;
    QSettings().setValue("karaoke/autoPlay", on);
    emit settingsChanged();
}

void KaraokeController::addSinger(const QString& name, const QString& path, int key) {
    const QString p = path.startsWith(QLatin1String("file:")) ? QUrl(path).toLocalFile() : path;
    if (p.isEmpty()) return;
    m_list << Singer{name.trimmed().isEmpty() ? QCoreApplication::translate("jx", "Cantante %1").arg(m_sung + m_list.size() + 1) : name.trimmed(),
                     p, std::clamp(key, -6, 6)};
    save();
}

void KaraokeController::removeSinger(int i) {
    if (i < 0 || i >= m_list.size()) return;
    m_list.removeAt(i);
    save();
}

void KaraokeController::moveSinger(int from, int to) {
    if (from < 0 || from >= m_list.size()) return;
    to = std::clamp(to, 0, int(m_list.size()) - 1);
    if (from == to) return;
    m_list.move(from, to);
    save();
}

void KaraokeController::setSingerKey(int i, int key) {
    if (i < 0 || i >= m_list.size()) return;
    m_list[i].key = std::clamp(key, -6, 6);
    save();
}

void KaraokeController::setSingerName(int i, const QString& name) {
    if (i < 0 || i >= m_list.size() || name.trimmed().isEmpty()) return;
    m_list[i].name = name.trimmed();
    save();
}

void KaraokeController::clear() {
    m_list.clear();
    save();
}

bool KaraokeController::startNext() {
    if (m_list.isEmpty()) return false;
    if (m_bg == Bg::Loading) stopBackground();   // aún no suena: cancelarla y dejar libre el deck
    // Deck libre: el que no suena (si los dos están parados, el del turno anterior no; si no, A).
    int d;
    if (m_a->playing() && !m_b->playing()) d = 1;
    else if (m_b->playing() && !m_a->playing()) d = 0;
    else if (!m_a->playing() && !m_b->playing()) d = m_deck == 0 ? 1 : 0;
    else return false;   // los dos están sonando: no pisar una pista en curso

    const Singer s = m_list.takeFirst();
    save();
    m_deck = d;
    m_currentName = s.name;
    QString title, artist;
    guessTitleArtist(s.path, &title, &artist);
    const TrackRow r = LibraryDb::trackInfo(s.path);
    m_currentTitle = !r.artist.isEmpty() ? r.title : title;
    ++m_sung;
    emit currentChanged();

    DeckController* dc = deck(d);
    if (m_pending) disconnect(m_pending);
    const int key = s.key;
    const QString path = s.path;
    m_pending = connect(dc, &DeckController::trackLoaded, this, [this, dc, key, path, d](const QString& loaded) {
        if (loaded != path) return;
        disconnect(m_pending);
        dc->seekSeconds(0.0);          // el karaoke empieza desde el principio (intro de los gráficos)
        dc->setKeyShift(key);
        if (m_autoPlay) {
            if (m_bg != Bg::Off && m_bgDeck != d) {
                // La música de fondo baja sola; el crossfader pasa al cantante al terminar el fundido
                m_mixer->setCrossfader(0.0);
                m_xfPending = d;
                stopBackground();
            } else {
                m_mixer->setCrossfader(d == 0 ? -1.0 : 1.0);
            }
            dc->play();
        }
    });
    dc->load(path);
    return true;
}

} // namespace jx
