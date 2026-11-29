// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Lrc.h"

#include <QByteArray>
#include <QString>
#include <QVector>
#include <cstdint>
#include <vector>

namespace jx {

// Archivos MIDI estándar (.mid) y karaoke MIDI (.kar): lectura, letra sincronizada y un sintetizador propio
// (General MIDI sencillo: piano, órgano, guitarra, bajo, cuerdas, metales, sintetizadores y batería)
// para que suenen en los decks como cualquier pista, sin bancos de sonido externos.
struct MidiEvent {
    double time = 0;          // segundos
    uint8_t status = 0;       // 0x80..0xEF (con canal) o 0xFF (meta)
    uint8_t a = 0, b = 0;     // datos (nota/velocidad, controlador/valor…)
    uint8_t meta = 0;         // tipo de meta (si status == 0xFF)
    int track = 0;
    QByteArray data;          // texto de los metas
    int channel() const { return status & 0x0F; }
    int kind() const { return status & 0xF0; }
};

class MidiFile {
public:
    bool load(const QString& path, QString* error = nullptr);
    bool parse(const QByteArray& bytes, QString* error = nullptr);
    const std::vector<MidiEvent>& events() const { return m_events; }   // ordenados por tiempo
    double duration() const { return m_duration; }                    // hasta el último evento
    int noteCount() const { return m_notes; }

    // Letra: del texto del karaoke (.kar: '/' nueva línea, '\' nuevo párrafo, '@' etiquetas) o de los metas «lyric».
    QVector<LrcLine> lyrics() const;
    bool hasLyrics() const { return !lyrics().isEmpty(); }
    QString title() const { return m_title; }     // @T (primera)
    QString artist() const { return m_artist; }   // @T (segunda)

    // Sintetiza el archivo a estéreo intercalado (float) a la frecuencia pedida.
    std::vector<float> render(double sampleRate, double maxSeconds = 1200.0) const;

    static bool isMidiFile(const QString& path);   // por extensión: .mid, .midi, .kar

private:
    std::vector<MidiEvent> m_events;
    double m_duration = 0;
    int m_notes = 0;
    QString m_title, m_artist;
};

} // namespace jx
