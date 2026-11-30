// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Timecode.h"

#include <QString>
#include <atomic>
#include <memory>

namespace jx {

// Entrada de audio para DVS: una tarjeta con 2 entradas estéreo (1-2 → deck A, 3-4 → deck B),
// o una sola entrada estéreo para el deck A. Decodifica el timecode en el hilo de captura.
class DvsInput {
public:
    struct DeckState {
        std::atomic<double> speed{0.0};
        std::atomic<double> level{0.0};
        std::atomic<bool> signal{false};
        std::atomic<bool> positionValid{false};   // modo absoluto
        std::atomic<double> position{0.0};        // segundos desde el inicio del disco
    };

    DvsInput();
    ~DvsInput();
    bool start(int deviceIndex, double sampleRate, double carrierHz, bool swapA, bool swapB, QString* error);   // -1 = la predeterminada
    void stop();
    bool running() const;
    int channels() const { return m_channels; }   // 2 o 4
    QString deviceName() const { return m_name; }
    const DeckState& deck(int i) const { return m_state[i & 1]; }

    // Usado por el hilo de captura (y por las pruebas, sin tarjeta de audio)
    void feed(const float* interleaved, int frames, int channels);
    void configure(double sampleRate, double carrierHz, bool swapA, bool swapB);
    void setLookup(std::shared_ptr<const TimecodeLookup> l) { m_lut = std::move(l); }   // antes de start()/configure()

    struct Impl;
private:
    std::unique_ptr<Impl> d;
    TimecodeDecoder m_dec[2];
    DeckState m_state[2];
    int m_channels = 0;
    std::shared_ptr<const TimecodeLookup> m_lut;
    QString m_name;
};

} // namespace jx
