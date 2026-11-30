// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Importers.h"

#include "LibraryDb.h"
#include "analysis/KeyDetector.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QUrl>
#include <QXmlStreamReader>
#include <QtEndian>
#include <cmath>

namespace jx {

namespace {

QString hexColor(int r, int g, int b) {
    return QStringLiteral("#%1%2%3").arg(r & 255, 2, 16, QLatin1Char('0')).arg(g & 255, 2, 16, QLatin1Char('0')).arg(b & 255, 2, 16, QLatin1Char('0'));
}

QString attr(const QXmlStreamReader& x, const char* name) { return x.attributes().value(QLatin1String(name)).toString(); }
double attrD(const QXmlStreamReader& x, const char* name, double def = 0) {
    bool ok = false;
    const double v = x.attributes().value(QLatin1String(name)).toDouble(&ok);
    return ok ? v : def;
}

QByteArray readFile(const QString& path, QString* err) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) { if (err) *err = QStringLiteral("No se pudo abrir %1").arg(path); return {}; }
    return f.readAll();
}

QString utf16be(const QByteArray& b) {
    QString s;
    s.reserve(b.size() / 2);
    for (int i = 0; i + 1 < b.size(); i += 2) s.append(QChar(ushort((uchar(b[i]) << 8) | uchar(b[i + 1]))));
    return s;
}

// "05:23.45" o "323.4" → segundos
double parseLength(const QString& s) {
    const QStringList p = s.split(':');
    if (p.size() == 2) return p[0].toDouble() * 60 + p[1].toDouble();
    if (p.size() == 3) return p[0].toDouble() * 3600 + p[1].toDouble() * 60 + p[2].toDouble();
    return s.toDouble();
}
} // namespace

QString ImportStats::summary() const {
    auto t = [](const char* s) { return QCoreApplication::translate("jx", s); };
    QString s = t("%1 pistas (%2 nuevas)").arg(tracks).arg(added);
    if (grids) s += t(", %1 beatgrids").arg(grids);
    if (cues) s += t(", %1 cues").arg(cues);
    if (loops) s += t(", %1 loops").arg(loops);
    if (playlists) s += t(", %1 listas").arg(playlists);
    if (relocated) s += t(", %1 reubicadas").arg(relocated);
    if (missing) s += t(", %1 no encontradas").arg(missing);
    return s;
}

// ------------------------------------------------------------------ Rekordbox (XML)
QString rekordboxLocationToPath(const QString& location) {
    QString s = location;
    if (s.startsWith(QLatin1String("file://localhost"))) s = s.mid(16);
    else if (s.startsWith(QLatin1String("file://"))) s = s.mid(7);
    s = QUrl::fromPercentEncoding(s.toUtf8());
    static const QRegularExpression drive(QStringLiteral("^/[A-Za-z]:/"));
    if (drive.match(s).hasMatch()) s = s.mid(1);   // "/C:/Users/..." → "C:/Users/..."
    return s;
}

ImportResult importRekordboxXml(const QString& file) {
    QString err;
    const QByteArray data = readFile(file, &err);
    if (data.isEmpty()) { ImportResult r; r.source = QStringLiteral("Rekordbox"); r.error = err; return r; }
    return importRekordboxXmlData(data);
}

ImportResult importRekordboxXmlData(const QByteArray& xmlData) {
    ImportResult r;
    r.source = QStringLiteral("Rekordbox");
    QXmlStreamReader x(xmlData);
    QHash<QString, QString> byId;           // TrackID → ruta
    QHash<QString, QString> byLocation;     // Location → ruta
    ImportedTrack* cur = nullptr;
    bool sawRoot = false;
    QStringList folderStack;                // nombres de carpetas (NODE Type=0)
    QList<int> nodeKinds;                   // 0 carpeta, 1 lista (para cerrar correctamente)
    ImportedPlaylist* pl = nullptr;
    int keyType = 0;
    bool inPlaylists = false;
    while (!x.atEnd()) {
        x.readNext();
        if (x.isStartElement()) {
            const auto n = x.name();
            if (n == QLatin1String("DJ_PLAYLISTS")) sawRoot = true;
            else if (n == QLatin1String("PLAYLISTS")) inPlaylists = true;
            else if (n == QLatin1String("TRACK") && !inPlaylists) {
                ImportedTrack t;
                t.path = rekordboxLocationToPath(attr(x, "Location"));
                t.title = attr(x, "Name");
                t.artist = attr(x, "Artist");
                t.album = attr(x, "Album");
                t.genre = attr(x, "Genre");
                t.year = attr(x, "Year");
                t.key = normalizeKeyToCamelot(attr(x, "Tonality"));
                t.bpm = attrD(x, "AverageBpm");
                t.duration = attrD(x, "TotalTime");
                t.playCount = int(attrD(x, "PlayCount"));
                t.rating = std::clamp(int(std::lround(attrD(x, "Rating") / 51.0)), 0, 5);
                r.tracks << t;
                cur = &r.tracks.last();
                byId.insert(attr(x, "TrackID"), t.path);
                byLocation.insert(attr(x, "Location"), t.path);
            } else if (n == QLatin1String("TEMPO") && cur) {
                if (cur->firstBeat < 0) {
                    cur->firstBeat = attrD(x, "Inizio", -1);
                    const double b = attrD(x, "Bpm");
                    if (b > 0) cur->bpm = b;
                }
            } else if (n == QLatin1String("POSITION_MARK") && cur) {
                const int type = int(attrD(x, "Type"));
                const int num = int(attrD(x, "Num", -1));
                const double start = attrD(x, "Start");
                const QString name = attr(x, "Name");
                const QString color = x.attributes().hasAttribute(QLatin1String("Red"))
                                          ? hexColor(int(attrD(x, "Red")), int(attrD(x, "Green")), int(attrD(x, "Blue")))
                                          : QString();
                if (type == 4) {
                    const double end = attrD(x, "End");
                    if (end > start) cur->loops << ImportedLoop{start, end, name};
                }
                if (type == 0 || num >= 0) cur->cues << ImportedCue{num >= 0 && num < kHotCueCount ? num : -1, start, name, color};
            } else if (n == QLatin1String("NODE") && inPlaylists) {
                const int type = int(attrD(x, "Type"));
                const QString name = attr(x, "Name");
                if (type == 0) {
                    if (name != QLatin1String("ROOT")) folderStack << name; else folderStack << QString();
                    nodeKinds << 0;
                    pl = nullptr;
                } else {
                    QStringList parts;
                    for (const QString& f : folderStack) if (!f.isEmpty()) parts << f;
                    parts << name;
                    r.playlists << ImportedPlaylist{parts.join(QStringLiteral(" / ")), {}};
                    pl = &r.playlists.last();
                    keyType = int(attrD(x, "KeyType"));
                    nodeKinds << 1;
                }
            } else if (n == QLatin1String("TRACK") && inPlaylists && pl) {
                const QString key = attr(x, "Key");
                const QString p = keyType == 1 ? byLocation.value(key, rekordboxLocationToPath(key)) : byId.value(key);
                if (!p.isEmpty()) pl->paths << p;
            }
        } else if (x.isEndElement()) {
            const auto n = x.name();
            if (n == QLatin1String("TRACK") && !inPlaylists) cur = nullptr;
            else if (n == QLatin1String("PLAYLISTS")) inPlaylists = false;
            else if (n == QLatin1String("NODE") && !nodeKinds.isEmpty()) {
                if (nodeKinds.takeLast() == 0 && !folderStack.isEmpty()) folderStack.removeLast();
                pl = nullptr;
            }
        }
    }
    if (x.hasError()) r.error = QStringLiteral("XML no válido: %1").arg(x.errorString());
    else if (!sawRoot) r.error = QStringLiteral("No es una colección de Rekordbox (falta DJ_PLAYLISTS)");
    return r;
}

// ------------------------------------------------------------------ Traktor (NML)
QString traktorKeyName(int v) {
    static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (v < 0 || v > 23) return {};
    return QString::fromLatin1(names[v % 12]) + (v >= 12 ? QStringLiteral("m") : QString());
}

namespace {
QString traktorPath(const QString& volume, const QString& dir, const QString& file, const QString& fsRoot) {
    const QString d = QString(dir).replace(QLatin1String("/:"), QLatin1String("/"));
    static const QRegularExpression drive(QStringLiteral("^[A-Za-z]:$"));
    if (drive.match(volume).hasMatch()) return volume + d + file;
    if (!fsRoot.isEmpty()) return QDir::cleanPath(fsRoot + d + file);
    const QString onVolume = QStringLiteral("/Volumes/") + volume + d + file;   // disco externo en macOS
    if (!volume.isEmpty() && QFileInfo::exists(onVolume)) return onVolume;
    return d + file;
}
}

ImportResult importTraktorNml(const QString& file) {
    QString err;
    const QByteArray data = readFile(file, &err);
    if (data.isEmpty()) { ImportResult r; r.source = QStringLiteral("Traktor"); r.error = err; return r; }
    return importTraktorNmlData(data);
}

ImportResult importTraktorNmlData(const QByteArray& xmlData, const QString& fsRoot) {
    ImportResult r;
    r.source = QStringLiteral("Traktor");
    QXmlStreamReader x(xmlData);
    QHash<QString, QString> byKey;   // VOLUME+DIR+FILE → ruta
    ImportedTrack* cur = nullptr;
    bool sawRoot = false, inCollection = false;
    QStringList folders;
    ImportedPlaylist* pl = nullptr;
    int musicalKey = -1;
    QString textKey;
    while (!x.atEnd()) {
        x.readNext();
        if (x.isStartElement()) {
            const auto n = x.name();
            if (n == QLatin1String("NML")) sawRoot = true;
            else if (n == QLatin1String("COLLECTION")) inCollection = true;
            else if (n == QLatin1String("ENTRY") && inCollection) {
                ImportedTrack t;
                t.title = attr(x, "TITLE");
                t.artist = attr(x, "ARTIST");
                r.tracks << t;
                cur = &r.tracks.last();
                musicalKey = -1;
                textKey.clear();
            } else if (cur && inCollection) {
                if (n == QLatin1String("LOCATION")) {
                    const QString vol = attr(x, "VOLUME"), dir = attr(x, "DIR"), file = attr(x, "FILE");
                    cur->path = traktorPath(vol, dir, file, fsRoot);
                    byKey.insert(vol + dir + file, cur->path);
                } else if (n == QLatin1String("ALBUM")) cur->album = attr(x, "TITLE");
                else if (n == QLatin1String("INFO")) {
                    cur->genre = attr(x, "GENRE");
                    cur->playCount = int(attrD(x, "PLAYCOUNT"));
                    cur->rating = std::clamp(int(std::lround(attrD(x, "RANKING") / 51.0)), 0, 5);
                    cur->duration = attrD(x, "PLAYTIME_FLOAT", attrD(x, "PLAYTIME"));
                    cur->year = attr(x, "RELEASE_DATE").left(4);
                    textKey = attr(x, "KEY");
                } else if (n == QLatin1String("TEMPO")) cur->bpm = attrD(x, "BPM");
                else if (n == QLatin1String("MUSICAL_KEY")) musicalKey = int(attrD(x, "VALUE", -1));
                else if (n == QLatin1String("CUE_V2")) {
                    const int type = int(attrD(x, "TYPE"));
                    const double start = attrD(x, "START") / 1000.0;
                    const double len = attrD(x, "LEN") / 1000.0;
                    const int hot = int(attrD(x, "HOTCUE", -1));
                    const QString name = attr(x, "NAME");
                    if (type == 4) {   // marcador de rejilla
                        if (cur->firstBeat < 0) cur->firstBeat = start;
                    } else if (type == 5 && len > 0) {
                        cur->loops << ImportedLoop{start, start + len, name};
                        if (hot >= 0 && hot < kHotCueCount) cur->cues << ImportedCue{hot, start, name, {}};
                    } else if (type == 0 || type == 3) {
                        cur->cues << ImportedCue{hot >= 0 && hot < kHotCueCount ? hot : -1, start,
                                                 name == QLatin1String("n.n.") ? QString() : name, {}};
                    }
                }
            } else if (n == QLatin1String("NODE") && !inCollection) {
                const QString type = attr(x, "TYPE"), name = attr(x, "NAME");
                if (type == QLatin1String("FOLDER")) folders << (name == QLatin1String("$ROOT") ? QString() : name);
                else if (type == QLatin1String("PLAYLIST")) {
                    QStringList parts;
                    for (const QString& f : folders) if (!f.isEmpty()) parts << f;
                    parts << name;
                    r.playlists << ImportedPlaylist{parts.join(QStringLiteral(" / ")), {}};
                    pl = &r.playlists.last();
                }
            } else if (n == QLatin1String("PRIMARYKEY") && pl) {
                const QString key = attr(x, "KEY");
                const QString p = byKey.value(key);
                if (!p.isEmpty()) pl->paths << p;
            }
        } else if (x.isEndElement()) {
            const auto n = x.name();
            if (n == QLatin1String("COLLECTION")) inCollection = false;
            else if (n == QLatin1String("ENTRY") && inCollection && cur) {
                const QString k = musicalKey >= 0 ? traktorKeyName(musicalKey) : textKey;
                cur->key = normalizeKeyToCamelot(k);
                cur = nullptr;
            } else if (n == QLatin1String("NODE") && !inCollection) {
                if (pl) pl = nullptr;
                else if (!folders.isEmpty()) folders.removeLast();
            }
        }
    }
    if (x.hasError()) r.error = QStringLiteral("NML no válido: %1").arg(x.errorString());
    else if (!sawRoot) r.error = QStringLiteral("No es una colección de Traktor (falta NML)");
    return r;
}

// ------------------------------------------------------------------ Serato (_Serato_)
QList<QByteArray> seratoChunks(const QByteArray& data, QList<QByteArray>* tags) {
    QList<QByteArray> out;
    int i = 0;
    while (i + 8 <= data.size()) {
        const QByteArray tag = data.mid(i, 4);
        const quint32 len = qFromBigEndian<quint32>(reinterpret_cast<const uchar*>(data.constData() + i + 4));
        if (len > quint32(data.size() - i - 8)) break;
        if (tags) *tags << tag;
        out << data.mid(i + 8, int(len));
        i += 8 + int(len);
    }
    return out;
}

ImportResult importSeratoFolder(const QString& seratoDir, const QString& volumeRoot) {
    ImportResult r;
    r.source = QStringLiteral("Serato");
    const QDir dir(seratoDir);
    if (!dir.exists(QStringLiteral("database V2"))) {
        r.error = QStringLiteral("No se encontró «database V2» en %1").arg(seratoDir);
        return r;
    }
    // Serato guarda las rutas relativas a la raíz del disco donde está la carpeta _Serato_
    QStringList roots;
    if (!volumeRoot.isEmpty()) roots << volumeRoot;
    roots << QStorageInfo(seratoDir).rootPath() << QStringLiteral("/");
    roots.removeDuplicates();
    auto resolve = [&](QString rel) {
        rel.replace('\\', '/');
        if (QFileInfo(rel).isAbsolute() && QFileInfo::exists(rel)) return rel;
        for (const QString& root : roots) {
            const QString p = QDir::cleanPath(root + QLatin1Char('/') + rel);
            if (QFileInfo::exists(p)) return p;
        }
        return QDir::cleanPath(roots.first() + QLatin1Char('/') + rel);
    };
    QHash<QString, QString> byRel;

    QString err;
    const QByteArray db = readFile(dir.filePath(QStringLiteral("database V2")), &err);
    QList<QByteArray> tags;
    const QList<QByteArray> chunks = seratoChunks(db, &tags);
    for (int c = 0; c < chunks.size(); ++c) {
        if (tags[c] != "otrk") continue;
        QList<QByteArray> ft;
        const QList<QByteArray> fields = seratoChunks(chunks[c], &ft);
        ImportedTrack t;
        QString rel;
        for (int f = 0; f < fields.size(); ++f) {
            const QByteArray& tag = ft[f];
            if (tag == "pfil") rel = utf16be(fields[f]);
            else if (tag == "tsng") t.title = utf16be(fields[f]);
            else if (tag == "tart") t.artist = utf16be(fields[f]);
            else if (tag == "talb") t.album = utf16be(fields[f]);
            else if (tag == "tgen") t.genre = utf16be(fields[f]);
            else if (tag == "tbpm") t.bpm = utf16be(fields[f]).toDouble();
            else if (tag == "tkey") t.key = normalizeKeyToCamelot(utf16be(fields[f]));
            else if (tag == "tlen") t.duration = parseLength(utf16be(fields[f]));
            else if (tag == "ttyr") t.year = utf16be(fields[f]).left(4);
        }
        if (rel.isEmpty()) continue;
        t.path = resolve(rel);
        byRel.insert(QString(rel).replace('\\', '/'), t.path);
        r.tracks << t;
    }

    // Crates: Subcrates/Nombre%%Subnombre.crate
    QDirIterator it(dir.filePath(QStringLiteral("Subcrates")), {QStringLiteral("*.crate")}, QDir::Files);
    QList<ImportedPlaylist> crates;
    while (it.hasNext()) {
        const QString file = it.next();
        ImportedPlaylist pl;
        pl.name = QFileInfo(file).completeBaseName().replace(QLatin1String("%%"), QLatin1String(" / "));
        QList<QByteArray> ct;
        const QList<QByteArray> cc = seratoChunks(readFile(file, nullptr), &ct);
        for (int c = 0; c < cc.size(); ++c) {
            if (ct[c] != "otrk") continue;
            QList<QByteArray> ft;
            const QList<QByteArray> fields = seratoChunks(cc[c], &ft);
            for (int f = 0; f < fields.size(); ++f)
                if (ft[f] == "ptrk") {
                    const QString rel = utf16be(fields[f]).replace('\\', '/');
                    pl.paths << byRel.value(rel, resolve(rel));
                }
        }
        crates << pl;
    }
    std::sort(crates.begin(), crates.end(), [](const ImportedPlaylist& a, const ImportedPlaylist& b) { return a.name < b.name; });
    r.playlists = crates;
    if (r.tracks.isEmpty() && !err.isEmpty()) r.error = err;
    return r;
}

ImportResult importAny(const QString& pathOrUrl) {
    QString path = pathOrUrl;
    if (path.startsWith(QLatin1String("file:"))) path = QUrl(pathOrUrl).toLocalFile();
    const QFileInfo fi(path);
    if (fi.isDir()) {
        if (QDir(path).exists(QStringLiteral("database V2"))) return importSeratoFolder(path);
        if (QDir(path).exists(QStringLiteral("_Serato_"))) return importSeratoFolder(QDir(path).filePath(QStringLiteral("_Serato_")));
    }
    if (fi.suffix().compare(QLatin1String("nml"), Qt::CaseInsensitive) == 0) return importTraktorNml(path);
    if (fi.suffix().compare(QLatin1String("xml"), Qt::CaseInsensitive) == 0) return importRekordboxXml(path);
    if (fi.fileName() == QLatin1String("database V2")) return importSeratoFolder(fi.absolutePath());
    ImportResult r;
    r.error = QCoreApplication::translate("jx", "Elige un .xml de Rekordbox, un collection.nml de Traktor o la carpeta _Serato_");
    return r;
}

QStringList defaultImportSources() {
    QStringList out;
    const QString music = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
    const QString docs = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (QDir(music + "/_Serato_").exists(QStringLiteral("database V2"))) out << music + "/_Serato_";
    QDir ni(docs + "/Native Instruments");
    for (const QString& d : ni.entryList({QStringLiteral("Traktor*")}, QDir::Dirs, QDir::Name | QDir::Reversed))
        if (QFileInfo::exists(ni.filePath(d) + "/collection.nml")) { out << ni.filePath(d) + "/collection.nml"; break; }
    for (const QString& base : {docs, music, QDir::homePath() + "/Desktop"}) {
        QDir dir(base);
        for (const QString& f : dir.entryList({QStringLiteral("rekordbox*.xml")}, QDir::Files)) out << dir.filePath(f);
    }
    return out;
}

// ------------------------------------------------------------------ guardar en la biblioteca
ImportStats applyImport(const ImportResult& r, const ImportOptions& opt) {
    ImportStats st;
    QSqlDatabase d = LibraryDb::connection();
    d.transaction();
    QHash<QString, QString> finalPath;   // ruta original → ruta en este equipo
    for (const ImportedTrack& t : r.tracks) {
        QString path = t.path;
        if (path.isEmpty()) continue;
        if (!QFileInfo::exists(path) && opt.relocate) {
            const QString found = LibraryDb::fileNameMatch(QFileInfo(path).fileName());
            if (!found.isEmpty()) { path = found; ++st.relocated; }
        }
        if (!QFileInfo::exists(path)) { ++st.missing; continue; }
        finalPath.insert(t.path, path);
        ++st.tracks;

        QSqlQuery q(d);
        q.prepare("SELECT 1 FROM tracks WHERE path = ?");
        q.addBindValue(path);
        const bool known = q.exec() && q.next();
        if (!known) {
            const QFileInfo fi(path);
            ScanEntry e;
            e.path = path;
            e.size = fi.size();
            e.mtime = fi.lastModified().toSecsSinceEpoch();
            e.tags.title = t.title; e.tags.artist = t.artist; e.tags.album = t.album; e.tags.genre = t.genre;
            e.tags.key = t.key; e.tags.year = t.year; e.tags.duration = t.duration; e.tags.bpm = t.bpm;
            if (e.tags.title.isEmpty()) e.tags.title = fi.completeBaseName();
            LibraryDb::upsertScanned({e});
            ++st.added;
        } else {
            q.prepare("UPDATE tracks SET"
                      " title = CASE WHEN IFNULL(title,'') = '' THEN ? ELSE title END,"
                      " artist = CASE WHEN IFNULL(artist,'') = '' THEN ? ELSE artist END,"
                      " album = CASE WHEN IFNULL(album,'') = '' THEN ? ELSE album END,"
                      " genre = CASE WHEN IFNULL(genre,'') = '' THEN ? ELSE genre END,"
                      " musical_key = CASE WHEN IFNULL(musical_key,'') = '' THEN ? ELSE musical_key END,"
                      " year = CASE WHEN IFNULL(year,'') = '' THEN ? ELSE year END,"
                      " tag_bpm = CASE WHEN tag_bpm > 0 THEN tag_bpm ELSE ? END"
                      " WHERE path = ?");
            for (const QVariant& v : QVariantList{t.title, t.artist, t.album, t.genre, t.key, t.year, t.bpm, path}) q.addBindValue(v);
            q.exec();
        }
        q.prepare("UPDATE tracks SET play_count = MAX(play_count, ?), rating = CASE WHEN rating > 0 THEN rating ELSE ? END WHERE path = ?");
        q.addBindValue(t.playCount);
        q.addBindValue(t.rating);
        q.addBindValue(path);
        q.exec();

        TrackState s = LibraryDb::state(path);
        if (t.bpm > 0 && t.firstBeat >= 0 && (opt.overwriteGrid || !s.gridLocked)) {
            LibraryDb::saveGrid(path, t.bpm, t.firstBeat);
            ++st.grids;
        }
        bool hotChanged = false, infoChanged = false, cueSet = false;
        for (const ImportedCue& c : t.cues) {
            if (c.slot < 0) {
                if (!cueSet && (s.cue < 0 || opt.overwriteCues)) { LibraryDb::saveCue(path, c.pos); ++st.cues; }
                cueSet = true;
                continue;
            }
            if (s.hotCues[c.slot] >= 0 && !opt.overwriteCues) continue;
            s.hotCues[c.slot] = c.pos;
            s.hotNames[c.slot] = c.name;
            s.hotColors[c.slot] = c.color;
            hotChanged = infoChanged = true;
            ++st.cues;
        }
        if (hotChanged) LibraryDb::saveHotCues(path, s.hotCues);
        if (infoChanged) LibraryDb::saveHotCueInfo(path, s.hotNames, s.hotColors);
        bool loopsChanged = false;
        for (const ImportedLoop& l : t.loops) {
            const bool dup = std::any_of(s.loops.begin(), s.loops.end(),
                                         [&](const SavedLoop& o) { return std::abs(o.start - l.start) < 0.01 && std::abs(o.end - l.end) < 0.01; });
            if (dup) continue;
            s.loops << SavedLoop{l.start, l.end, l.name};
            loopsChanged = true;
            ++st.loops;
        }
        if (loopsChanged) LibraryDb::saveLoops(path, s.loops);
    }
    d.commit();

    if (opt.playlists) {
        const QString prefix = opt.playlistPrefix.isNull() || opt.playlistPrefix.isEmpty() ? r.source + QStringLiteral(": ") : opt.playlistPrefix;
        for (const ImportedPlaylist& p : r.playlists) {
            QStringList paths;
            for (const QString& orig : p.paths) {
                const QString fp = finalPath.value(orig);
                if (!fp.isEmpty()) paths << fp;
            }
            if (paths.isEmpty()) continue;
            const QString name = prefix + p.name;
            qint64 id = LibraryDb::playlistByName(name);
            if (!id) id = LibraryDb::createPlaylist(name);
            if (!id) continue;
            LibraryDb::setPlaylistPaths(id, paths);
            ++st.playlists;
        }
    }
    return st;
}

} // namespace jx
