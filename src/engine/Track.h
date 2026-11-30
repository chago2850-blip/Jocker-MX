// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <vector>

namespace jx {

struct StemData;   // stems/StemSeparator.h

// Pista decodificada y analizada. Inmutable una vez cargada (se comparte entre hilos).
struct Track {
    QString path;
    QString title;
    QString artist;
    QString album;
    QString genre;
    QString musicalKey;

    double sampleRate = 48000.0;      // igual a la frecuencia del motor
    int64_t frames = 0;               // cuadros estéreo
    std::vector<float> pcm;           // estéreo intercalado L,R,L,R...

    double bpm = 0.0;                 // 0 = desconocido
    double firstBeat = 0.0;           // en cuadros
    double beatLength() const { return bpm > 0 ? sampleRate * 60.0 / bpm : 0.0; }

    // Fluid BeatGrid: posición de cada beat (cuadros) en pistas de tempo variable (batería en vivo, discos viejos).
    // Vacío = tempo constante (se usa bpm/firstBeat). Se calcula al cargar y no cambia; si el usuario edita
    // la rejilla, fluidGrid se apaga y vuelve la rejilla fija.
    std::vector<double> beats;
    std::atomic<bool> fluidGrid{false};
    bool hasFluidGrid() const { return fluidGrid.load(std::memory_order_relaxed) && beats.size() >= 4; }
    // Número de beat (fraccionario) en un cuadro: 0 en firstBeat (o en el primer beat del mapa)
    double beatAt(double frame) const {
        if (!hasFluidGrid()) { const double bl = beatLength(); return bl > 0 ? (frame - firstBeat) / bl : 0.0; }
        const size_t n = beats.size();
        if (frame <= beats[0]) return (frame - beats[0]) / (beats[1] - beats[0]);
        if (frame >= beats[n - 1]) return double(n - 1) + (frame - beats[n - 1]) / (beats[n - 1] - beats[n - 2]);
        size_t lo = 0, hi = n - 1;
        while (hi - lo > 1) { const size_t m = (lo + hi) / 2; (beats[m] <= frame ? lo : hi) = m; }
        return double(lo) + (frame - beats[lo]) / (beats[hi] - beats[lo]);
    }
    // Cuadro de un número de beat (inverso de beatAt)
    double frameOfBeat(double b) const {
        if (!hasFluidGrid()) return firstBeat + b * beatLength();
        const size_t n = beats.size();
        if (b <= 0) return beats[0] + b * (beats[1] - beats[0]);
        if (b >= double(n - 1)) return beats[n - 1] + (b - double(n - 1)) * (beats[n - 1] - beats[n - 2]);
        const size_t i = size_t(b);
        return beats[i] + (b - double(i)) * (beats[i + 1] - beats[i]);
    }
    // Duración del beat que suena en ese cuadro
    double localBeatLength(double frame) const {
        if (!hasFluidGrid()) return beatLength();
        const double b = beatAt(frame);
        const size_t n = beats.size();
        const size_t i = size_t(std::clamp(b, 0.0, double(n - 2)));
        return beats[i + 1] - beats[i];
    }

    // Forma de onda por bandas (0..255) cada wfBinFrames cuadros
    int wfBinFrames = 256;
    std::vector<uint8_t> wfLow, wfMid, wfHigh;

    double durationSec() const { return frames / sampleRate; }

    // Stems (voz, batería, bajo) calculados en segundo plano; nullptr hasta que estén listos.
    // El dueño (DeckController) mantiene viva la memoria mientras la pista exista.
    std::atomic<const StemData*> stems{nullptr};
};

} // namespace jx
