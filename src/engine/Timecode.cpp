// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Timecode.h"

#include <algorithm>
#include <cmath>

namespace jx {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kOnLevel = 0.02;    // −34 dBFS: hay aguja
constexpr double kOffLevel = 0.01;   // −40 dBFS: la aguja se levantó
}

void TimecodeDecoder::setup(double sampleRate, double carrierHz) {
    m_sr = sampleRate > 0 ? sampleRate : 48000;
    m_carrier = carrierHz > 0 ? carrierHz : 1000;
    m_omega = 2 * kPi * m_carrier / m_sr;   // avance de fase por muestra a velocidad 1
    reset();
}

void TimecodeDecoder::reset() {
    m_dcL = m_dcR = m_prevPhase = 0;
    m_havePhase = false;
    m_env = m_level = m_speed = m_fast = 0;
    m_signal = false;
    m_quiet = 0;
}

void TimecodeDecoder::process(const float* in, int frames, int ch, int offset) {
    if (!in || frames <= 0 || ch < offset + 2) return;
    // Constantes de tiempo: quitar DC (~5 Hz), envolvente (~20 ms), velocidad (~8 ms y ~40 ms)
    const double dcK = 1.0 - std::exp(-2 * kPi * 5.0 / m_sr);
    const double envK = 1.0 - std::exp(-1.0 / (0.020 * m_sr));
    double sum = 0;
    int counted = 0;
    for (int i = 0; i < frames; ++i) {
        double l = in[i * ch + offset], r = in[i * ch + offset + 1];
        if (m_swap) std::swap(l, r);
        m_dcL += (l - m_dcL) * dcK;
        m_dcR += (r - m_dcR) * dcK;
        l -= m_dcL;
        r -= m_dcR;
        const double amp = std::sqrt(l * l + r * r);
        m_env += (amp - m_env) * envK;
        if (amp < kOffLevel * 0.5) { m_havePhase = false; continue; }   // ruido: la fase no significa nada
        const double phase = std::atan2(r, l);
        if (m_havePhase) {
            double d = phase - m_prevPhase;
            if (d > kPi) d -= 2 * kPi;
            else if (d < -kPi) d += 2 * kPi;
            sum += d;
            ++counted;
        }
        m_prevPhase = phase;
        m_havePhase = true;
    }
    m_level = std::min(1.0, m_env);
    // Con histéresis para no parpadear cuando la señal está justo en el límite
    if (m_level >= kOnLevel) { m_signal = true; m_quiet = 0; }
    else if (m_level < kOffLevel && ++m_quiet * frames > m_sr * 0.03) m_signal = false;

    if (!m_signal) { m_speed = m_fast = 0; return; }
    if (counted == 0) return;
    const double inst = sum / (counted * m_omega);
    // Dos filtros: rápido para el scratch, lento cuando el plato gira parejo (sin vibrato en el tono)
    const double dt = double(frames) / m_sr;
    const double kFast = 1.0 - std::exp(-dt / 0.008);
    const double kSlow = 1.0 - std::exp(-dt / 0.040);
    m_fast += (inst - m_fast) * kFast;
    const bool steady = std::abs(m_fast - m_speed) < 0.03 * std::max(1.0, std::abs(m_speed));
    m_speed += (m_fast - m_speed) * (steady ? kSlow : kFast);
    if (std::abs(m_speed) < 0.01) m_speed = 0;
}

} // namespace jx
