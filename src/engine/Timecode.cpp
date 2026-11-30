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

// Formatos públicos de los discos de control (los mismos parámetros que documentan xwax y Mixxx)
namespace {
const TimecodeFormat kFormats[] = {
    {"serato_2a", 20, 0x59017, 0x361e4, 712000, 1000.0},
    {"traktor_a", 23, 0x134503, 0x041040, 1500000, 2000.0},
};
int parity(uint32_t v) { v ^= v >> 16; v ^= v >> 8; v ^= v >> 4; v ^= v >> 2; v ^= v >> 1; return int(v & 1); }
} // namespace

const TimecodeFormat* TimecodeFormat::find(int carrier) { return carrier == 1 ? &kFormats[1] : &kFormats[0]; }

uint32_t TimecodeFormat::next(uint32_t code) const {
    const uint32_t b = uint32_t(parity(code & (taps | 1u)));
    return (code >> 1) | (b << (bits - 1));
}

TimecodeLookup::TimecodeLookup(const TimecodeFormat& f) : m_f(f) {
    m_table.reserve(size_t(f.length));
    uint32_t c = f.seed;
    for (int i = 0; i < f.length; ++i) {
        m_table.emplace_back(c, i);
        c = f.next(c);
    }
    std::sort(m_table.begin(), m_table.end());
}

int TimecodeLookup::find(uint32_t code) const {
    const auto it = std::lower_bound(m_table.begin(), m_table.end(), std::make_pair(code, int32_t(-1)));
    return it != m_table.end() && it->first == code ? it->second : -1;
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
    m_prevR = m_ref = 0;
    m_bits = m_code = 0;
    m_index = m_valid = m_read = 0;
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
        if (m_lut) {
            // Un bit por ciclo: cuando el canal secundario cruza el cero, se mira la amplitud del principal
            const TimecodeFormat& f = m_lut->format();
            if (m_prevR < 0 && r >= 0 && l > 0) {          // hacia adelante
                const double a = std::abs(l);
                m_ref += (a - m_ref) * (m_read < 8 ? 0.5 : 1.0 / 32);   // nivel medio entre los bits 0 y 1
                const uint32_t bit = a > m_ref ? 1u : 0u;
                const uint32_t mask = f.bits >= 32 ? 0xFFFFFFFFu : ((1u << f.bits) - 1);
                m_bits = ((m_bits >> 1) | (bit << (f.bits - 1))) & mask;
                ++m_read;
                if (m_valid > 0 && f.next(m_code) == m_bits) { m_code = m_bits; ++m_index; ++m_valid; }
                else if (m_read >= f.bits) {
                    const int idx = m_lut->find(m_bits);
                    m_valid = idx >= 0 ? 1 : 0;
                    if (idx >= 0) { m_code = m_bits; m_index = idx; }
                }
            } else if (m_prevR > 0 && r <= 0 && l > 0) {   // hacia atrás: se cuenta sin leer bits
                if (m_valid > 0) --m_index;
                m_read = 0;
                m_valid = std::min(m_valid, kValidBits);
            }
            m_prevR = r;
        }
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

    if (!m_signal) { m_speed = m_fast = 0; m_valid = 0; m_read = 0; return; }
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
