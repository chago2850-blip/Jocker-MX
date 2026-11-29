// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

namespace jx {

// Asistente Jocker: sugiere qué tocar después, sin internet, a partir de tu biblioteca.
// Puntúa cada pista por armonía (rueda Camelot), tempo (también medio/doble), género, artista,
// lo que ya sonó y lo que más tocas, según el rumbo de la pista: mantener, subir o bajar la energía.
struct SuggestTrack {
    QString path, title, artist, genre, key;   // key en Camelot («8A»)
    double bpm = 0;
    int playCount = 0;
};

struct Suggestion {
    SuggestTrack track;
    double score = 0;        // 0..100
    QStringList reasons;     // «misma tonalidad 8A», «126 BPM (+1 %)»…
};

class Suggester {
public:
    enum Mode { Keep = 0, Up = 1, Down = 2 };
    // Compatibilidad armónica 0..1 (1 = misma; 0,85 = ±1 o relativa; 0,55 = +2 «subidón»; 0,1 = choca)
    static double harmonic(const QString& from, const QString& to, int* kind = nullptr);
    // Cercanía de tempo 0..1 contemplando medio/doble tiempo; ratio: cambio de pitch necesario
    static double tempo(double fromBpm, double toBpm, double* ratio = nullptr);

    static QVector<Suggestion> suggest(const SuggestTrack& current, const QVector<SuggestTrack>& library,
                                       const QSet<QString>& exclude, Mode mode = Keep, int count = 10);
};

} // namespace jx
