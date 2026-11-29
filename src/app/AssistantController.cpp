// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "AssistantController.h"

#include "AutomixController.h"
#include "DeckController.h"
#include "LibraryModel.h"
#include "library/LibraryDb.h"

#include <QFileInfo>
#include <QSettings>
#include <QVariantMap>
#include <algorithm>

namespace jx {

AssistantController::AssistantController(LibraryModel* library, AutomixController* automix, DeckController* a,
                                         DeckController* b, QObject* parent)
    : QObject(parent), m_library(library), m_automix(automix), m_a(a), m_b(b) {
    QSettings s;
    m_mode = std::clamp(s.value("assistant/mode", 0).toInt(), 0, 2);
    m_autoFill = s.value("assistant/autoFill", false).toBool();
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(400);
    connect(&m_debounce, &QTimer::timeout, this, [this] {
        if (m_autoFill) fillAutomix();
        refresh();
    });
    for (DeckController* d : {m_a, m_b}) {
        if (!d) continue;
        connect(d, &DeckController::trackChanged, this, &AssistantController::scheduleRefresh);
        connect(d, &DeckController::playingChanged, this, &AssistantController::scheduleRefresh);
    }
    if (m_automix) {
        connect(m_automix, &AutomixController::queueChanged, this, &AssistantController::scheduleRefresh);
        connect(m_automix, &AutomixController::stateChanged, this, [this] {
            if (m_autoFill && m_automix->enabled()) scheduleRefresh();
        });
    }
    if (m_library) {
        auto stale = [this] { if (!m_fixedLib) { m_libLoaded = false; scheduleRefresh(); } };
        connect(m_library, &LibraryModel::folderChanged, this, stale);
        connect(m_library, &LibraryModel::analysisChanged, this, stale);
        connect(m_library, &LibraryModel::scanningChanged, this, stale);
    }
    connect(&m_finder, &LyricsFinder::finished, this, [this](const QString& path, bool ok, const QString& msg) {
        m_lyricsStatus = msg;
        if (ok)
            for (DeckController* d : {m_a, m_b})
                if (d && d->filePath() == path) d->reloadKaraoke();
        emit lyricsChanged();
    });
}

void AssistantController::setMode(int m) {
    m = std::clamp(m, 0, 2);
    if (m == m_mode) return;
    m_mode = m;
    QSettings().setValue("assistant/mode", m);
    emit settingsChanged();
    refresh();
}

void AssistantController::setAutoFill(bool v) {
    if (v == m_autoFill) return;
    m_autoFill = v;
    QSettings().setValue("assistant/autoFill", v);
    emit settingsChanged();
    if (v) scheduleRefresh();
}

void AssistantController::setLibrary(const QVector<SuggestTrack>& tracks) {
    m_tracks = tracks;
    m_libLoaded = m_fixedLib = true;
}

void AssistantController::loadLibrary() {
    if (m_libLoaded) return;
    m_libLoaded = true;
    m_tracks.clear();
    const QString folder = m_library ? m_library->folder() : QString();
    if (folder.isEmpty()) return;
    const QList<TrackRow> rows = LibraryDb::query(LibraryDb::View::All, folder + '/', QString(), QString(), true, 20000);
    m_tracks.reserve(rows.size());
    for (const TrackRow& r : rows) {
        SuggestTrack t;
        t.path = r.path;
        t.title = r.title.isEmpty() ? QFileInfo(r.path).completeBaseName() : r.title;
        t.artist = r.artist;
        t.genre = r.genre;
        t.key = r.key;
        t.bpm = r.bpm;
        t.playCount = r.playCount;
        m_tracks << t;
    }
}

DeckController* AssistantController::reference() const {
    // La que suena (si suenan las dos, la de más volumen); si ninguna suena, la que tenga pista
    DeckController* best = nullptr;
    for (DeckController* d : {m_a, m_b}) {
        if (!d || !d->loaded() || !d->playing()) continue;
        if (!best || d->volume() > best->volume()) best = d;
    }
    if (best) return best;
    for (DeckController* d : {m_a, m_b})
        if (d && d->loaded()) return d;
    return nullptr;
}

void AssistantController::refresh() {
    loadLibrary();
    DeckController* ref = reference();
    SuggestTrack cur;
    QSet<QString> exclude;
    // Si el Automix tiene cola, sugerimos para después de la última pista de la cola
    const QStringList queue = m_automix ? m_automix->queuePaths() : QStringList();
    for (const QString& p : queue) exclude.insert(p);
    for (DeckController* d : {m_a, m_b})
        if (d && d->loaded()) exclude.insert(d->filePath());
    if (!m_fixedLib) {
        const QString folder = m_library ? m_library->folder() : QString();
        for (const TrackRow& r : LibraryDb::query(LibraryDb::View::History, folder.isEmpty() ? QString() : folder + '/',
                                                  QString(), QString(), false, 60))
            exclude.insert(r.path);
    }
    QString after = queue.isEmpty() ? QString() : queue.last();
    if (!after.isEmpty()) {
        auto it = std::find_if(m_tracks.begin(), m_tracks.end(), [&](const SuggestTrack& t) { return t.path == after; });
        if (it != m_tracks.end()) cur = *it;
        else { cur.path = after; cur.title = QFileInfo(after).completeBaseName(); }
    } else if (ref) {
        cur.path = ref->filePath();
        cur.title = ref->title();
        cur.artist = ref->artist();
        cur.key = ref->musicalKey();
        cur.bpm = ref->trackBpm();
        auto it = std::find_if(m_tracks.begin(), m_tracks.end(), [&](const SuggestTrack& t) { return t.path == cur.path; });
        if (it != m_tracks.end()) cur.genre = it->genre;
    }
    if (cur.path.isEmpty()) {
        m_sugs.clear();
        m_basedOn.clear();
    } else {
        m_sugs = Suggester::suggest(cur, m_tracks, exclude, Suggester::Mode(m_mode), 12);
        const QString name = cur.artist.isEmpty() ? cur.title : cur.artist + QStringLiteral(" - ") + cur.title;
        m_basedOn = (after.isEmpty() ? tr("Después de: %1") : tr("Después de la cola: %1")).arg(name);
    }
    emit suggestionsChanged();
}

QVariantList AssistantController::suggestions() const {
    QVariantList out;
    for (const Suggestion& s : m_sugs) {
        QVariantMap m;
        m["path"] = s.track.path;
        m["title"] = s.track.title;
        m["artist"] = s.track.artist;
        m["key"] = s.track.key;
        m["bpm"] = s.track.bpm;
        m["genre"] = s.track.genre;
        m["score"] = int(std::lround(s.score));
        m["reasons"] = s.reasons.join(QStringLiteral(" · "));
        out << m;
    }
    return out;
}

void AssistantController::addNext(int row) {
    if (row < 0 || row >= m_sugs.size() || !m_automix) return;
    m_automix->addNext({m_sugs[row].track.path});
}

void AssistantController::add(int row) {
    if (row < 0 || row >= m_sugs.size() || !m_automix) return;
    m_automix->add({m_sugs[row].track.path});
}

void AssistantController::loadTo(int row, int deck) {
    if (row < 0 || row >= m_sugs.size()) return;
    DeckController* d = deck == 1 ? m_b : m_a;
    if (d) d->load(m_sugs[row].track.path);
}

int AssistantController::fillAutomix() {
    if (!m_automix || !m_automix->enabled()) return 0;
    int added = 0;
    while (m_automix->queuePaths().size() < 2 && added < 4) {
        refresh();
        if (m_sugs.isEmpty()) break;
        m_automix->add({m_sugs.first().track.path});
        ++added;
    }
    return added;
}

void AssistantController::findLyrics(int deck) {
    DeckController* d = deck == 1 ? m_b : m_a;
    if (!d || !d->loaded()) {
        m_lyricsStatus = tr("Carga una canción en el deck %1").arg(deck == 1 ? 'B' : 'A');
        emit lyricsChanged();
        return;
    }
    if (m_finder.busy()) return;
    QString title = d->title(), artist = d->artist();
    if (artist.isEmpty()) {   // «Artista - Título» en el nombre del archivo
        const QString base = QFileInfo(d->filePath()).completeBaseName();
        const int dash = base.indexOf(QStringLiteral(" - "));
        if (dash > 0) { artist = base.left(dash).trimmed(); title = base.mid(dash + 3).trimmed(); }
    }
    m_lyricsStatus = tr("Buscando la letra de «%1»…").arg(title);
    m_finder.find(d->filePath(), artist, title, d->duration());
    emit lyricsChanged();
}

} // namespace jx
