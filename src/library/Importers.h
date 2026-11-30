// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

namespace jx {

// Importar la biblioteca de otros programas DJ: pistas con sus datos, beatgrid, cues, hot cues
// (con nombre y color), loops guardados y listas de reproducción.
//   Rekordbox: archivo XML exportado (Archivo → Exportar colección en formato xml)
//   Traktor:   collection.nml (Documentos/Native Instruments/Traktor x.y.z/)
//   Serato:    carpeta _Serato_ (database V2 + Subcrates/*.crate)
// Los formatos se leen tal como están documentados por la comunidad; no se usa código de esos programas.

struct ImportedCue {
    int slot = -1;        // 0..15 hot cue; -1 cue de memoria
    double pos = 0;       // segundos
    QString name, color;  // color "#rrggbb" o vacío
};

struct ImportedLoop {
    double start = 0, end = 0;   // segundos
    QString name;
};

struct ImportedTrack {
    QString path, title, artist, album, genre, key, year;
    double bpm = 0, firstBeat = -1, duration = 0;   // firstBeat en segundos (-1 = desconocido)
    int playCount = 0, rating = 0;                  // rating 0..5
    QList<ImportedCue> cues;
    QList<ImportedLoop> loops;
};

struct ImportedPlaylist {
    QString name;          // las listas anidadas usan «Carpeta / Lista»
    QStringList paths;
};

struct ImportResult {
    QString source;        // "Rekordbox", "Traktor", "Serato"
    QList<ImportedTrack> tracks;
    QList<ImportedPlaylist> playlists;
    QString error;         // vacío si se pudo leer
};

struct ImportOptions {
    bool overwriteGrid = false;   // reemplazar beatgrids que ya editaste en Jocker-MX
    bool overwriteCues = false;   // reemplazar hot cues que ya tienes
    bool playlists = true;
    bool relocate = true;         // si el archivo no está en esa ruta, buscarlo por nombre en tu biblioteca
    QString playlistPrefix;       // p. ej. "Rekordbox: " (vacío = el nombre del programa y dos puntos)
};

struct ImportStats {
    int tracks = 0, added = 0, missing = 0, relocated = 0, cues = 0, loops = 0, grids = 0, playlists = 0;
    QString summary() const;
};

ImportResult importRekordboxXml(const QString& file);
ImportResult importRekordboxXmlData(const QByteArray& xml);
ImportResult importTraktorNml(const QString& file);
ImportResult importTraktorNmlData(const QByteArray& xml, const QString& fsRoot = QString());
ImportResult importSeratoFolder(const QString& seratoDir, const QString& volumeRoot = QString());
ImportResult importAny(const QString& path);   // decide por la extensión o la carpeta

// Ubicaciones habituales en este equipo (las que existen)
QStringList defaultImportSources();

// Guarda lo importado en la biblioteca de Jocker-MX
ImportStats applyImport(const ImportResult& r, const ImportOptions& opt = {});

// Utilidades (también para pruebas)
QString rekordboxLocationToPath(const QString& location);
QString traktorKeyName(int value);                  // 0..23 → "C", "Am"…
QList<QByteArray> seratoChunks(const QByteArray& data, QList<QByteArray>* tags = nullptr);

} // namespace jx
