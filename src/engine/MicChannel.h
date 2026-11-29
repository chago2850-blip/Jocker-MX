// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Biquad.h"

#include <atomic>
#include <memory>
#include <vector>

namespace jx {

// Micrófono del DJ, procesado en el hilo de audio:
//   ganancia → filtro de graves (90 Hz) → compuerta de ruido → compresor → eco opcional
// y «talkover»: mientras hablas, la música baja sola (y vuelve suave al callar).
// La captura (otro hilo / otro dispositivo) entra por pushInput() a un anillo sin bloqueos.
class MicChannel {
public:
    enum Talkover { TalkOff = 0, TalkAuto, TalkAlways };

    MicChannel();
    void prepare(double sampleRate);

    // Hilo de captura: muestras mono.
    void pushInput(const float* mono, int frames);
    void resetInput();

    // Hilo de audio: llena mic[] (mono, ya procesado; ceros si está apagado) y duck[] (ganancia 0..1 para la música).
    void process(float* mic, float* duck, int frames);

    // Parámetros (cualquier hilo)
    std::atomic<bool> on{false};               // micrófono abierto
    std::atomic<float> gainDb{0.f};            // -12..+24
    std::atomic<float> volume{1.f};            // nivel en la mezcla (0..1.5)
    std::atomic<bool> lowCut{true};
    std::atomic<float> gateDb{-50.f};          // -80 = sin compuerta
    std::atomic<bool> compressor{true};
    std::atomic<bool> echo{false};
    std::atomic<int> talkover{TalkAuto};
    std::atomic<float> duckDb{-12.f};          // cuánto baja la música (-3..-30)
    std::atomic<float> talkThresholdDb{-38.f}; // a partir de cuánto se considera que hablas
    std::atomic<bool> toSpeakers{true};        // se oye en las bocinas del lugar
    std::atomic<bool> toStream{true};          // va a la transmisión, radio y grabación

    // Lecturas para la interfaz
    std::atomic<float> level{0.f};             // pico de la voz procesada (0..1)
    std::atomic<float> inputLevel{0.f};        // pico de la entrada cruda
    std::atomic<float> duckNow{1.f};           // ganancia actual de la música
    std::atomic<bool> talking{false};
    std::atomic<int> underruns{0};

private:
    double m_sr = 48000;
    // anillo SPSC
    std::vector<float> m_ring;
    size_t m_cap = 0;
    std::atomic<size_t> m_head{0}, m_tail{0};
    std::atomic<bool> m_flush{false};
    bool m_primed = false;
    // DSP
    Biquad m_hpf;
    float m_gateEnv = 0, m_gateGain = 0, m_compEnv = 0, m_talkEnv = 0, m_duck = 1, m_curGain = 1;
    int m_holdLeft = 0, m_gateHold = 0;
    std::vector<float> m_echo;
    size_t m_echoPos = 0;
    float m_aGateAtt = 0, m_aGateRel = 0, m_aCompAtt = 0, m_aCompRel = 0, m_aEnv = 0, m_aDuckDown = 0, m_aDuckUp = 0;
};

} // namespace jx
