// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <array>
#include <complex>
#include <vector>

namespace jx {

// FFT compleja de base 2, en su lugar (n potencia de 2).
void fftInPlace(std::vector<std::complex<float>>& a);

// Lo que necesitan los visuales en cada cuadro: todo normalizado a 0..1.
struct VisualFrame {
    static constexpr int kBands = 32;
    std::array<float, kBands> bands{};   // espectro en bandas logarítmicas de 40 Hz a 16 kHz
    std::array<float, 128> wave{};       // forma de onda reciente (-1..1)
    float bass = 0, mid = 0, high = 0;   // energía por zona
    float level = 0;                     // volumen general
    float beat = 0;                      // pulso: 1 justo en el golpe y cae a 0
    double time = 0;                     // segundos desde el inicio (para animar)
    int beatCount = 0;                   // golpes contados
};

// Análisis del audio para los visuales: espectro, energía y golpes de bajo.
// No es tiempo real estricto: se llama desde la interfaz unas 30–60 veces por segundo.
class SpectrumAnalysis {
public:
    static constexpr int kFft = 2048;

    // mono: las últimas kFft muestras; dt: segundos desde la llamada anterior.
    void process(const float* mono, int n, double sampleRate, double dt);
    const VisualFrame& frame() const { return m_f; }
    VisualFrame& frame() { return m_f; }

    // Golpes detectados por el bajo (si no hay BPM de un deck): tiempo medio entre golpes, 0 si aún no se sabe.
    double onsetInterval() const;
    double estimatedBpm() const { const double i = onsetInterval(); return i > 0 ? 60.0 / i : 0.0; }
    bool onsetNow() const { return m_onsetNow; }
    void reset();

private:
    VisualFrame m_f;
    std::vector<std::complex<float>> m_buf;
    std::vector<float> m_window;
    double m_bassAvg = 0;
    double m_sinceOnset = 10;
    double m_clock = 0;
    bool m_onsetNow = false;
    double m_lastOnset = -1;
    std::vector<double> m_intervals;
};

} // namespace jx
