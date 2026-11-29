// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Spectrum.h"

#include <algorithm>
#include <cmath>

namespace jx {

void fftInPlace(std::vector<std::complex<float>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * M_PI / double(len);
        const std::complex<float> wl(float(std::cos(ang)), float(std::sin(ang)));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> w(1.f, 0.f);
            for (size_t k = 0; k < len / 2; ++k) {
                const std::complex<float> u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

void SpectrumAnalysis::reset() {
    m_f = VisualFrame{};
    m_bassAvg = 0;
    m_sinceOnset = 10;
    m_clock = 0;
    m_lastOnset = -1;
    m_intervals.clear();
    m_onsetNow = false;
}

double SpectrumAnalysis::onsetInterval() const {
    if (m_intervals.size() < 3) return 0;
    std::vector<double> v = m_intervals;
    std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end());
    return v[v.size() / 2];
}

void SpectrumAnalysis::process(const float* mono, int n, double sr, double dt) {
    if (m_window.size() != size_t(kFft)) {
        m_window.resize(kFft);
        for (int i = 0; i < kFft; ++i) m_window[i] = float(0.5 - 0.5 * std::cos(2 * M_PI * i / (kFft - 1)));
        m_buf.resize(kFft);
    }
    dt = std::clamp(dt, 0.0, 0.5);
    m_clock += dt;
    m_f.time = m_clock;
    n = std::min(n, kFft);
    const int off = kFft - n;
    double sq = 0;
    for (int i = 0; i < kFft; ++i) {
        const float s = i >= off ? mono[i - off] : 0.f;
        sq += double(s) * s;
        m_buf[i] = {s * m_window[i], 0.f};
    }
    for (int i = 0; i < int(m_f.wave.size()); ++i) {   // forma de onda: las últimas ~1000 muestras
        const int idx = kFft - 1024 + i * 8;
        m_f.wave[i] = idx >= off ? std::clamp(mono[idx - off], -1.f, 1.f) : 0.f;
    }
    fftInPlace(m_buf);

    // Magnitud en dB relativa a una senoidal a escala completa (amplitud N/4 con ventana de Hann).
    const double ref = kFft / 4.0;
    const double binHz = sr / kFft;
    auto bandValue = [&](double f0, double f1) {
        int b0 = std::max(1, int(f0 / binHz)), b1 = std::min(kFft / 2 - 1, std::max(b0, int(f1 / binHz)));
        double m = 0;
        for (int b = b0; b <= b1; ++b) m = std::max(m, double(std::abs(m_buf[b])));
        const double db = 20.0 * std::log10(m / ref + 1e-9);
        return std::clamp((db + 60.0) / 60.0, 0.0, 1.0);    // -60..0 dB → 0..1
    };
    const double lo = 40, hi = 16000;
    const double fall = std::exp(-dt * 6.0);                // caída suave de las barras
    for (int k = 0; k < VisualFrame::kBands; ++k) {
        const double f0 = lo * std::pow(hi / lo, double(k) / VisualFrame::kBands);
        const double f1 = lo * std::pow(hi / lo, double(k + 1) / VisualFrame::kBands);
        const float v = float(bandValue(f0, f1));
        m_f.bands[k] = std::max(v, float(m_f.bands[k] * fall));
    }
    auto zone = [&](double f0, double f1) {   // amplitud equivalente de toda la zona (energía sumada)
        int b0 = std::max(1, int(f0 / binHz)), b1 = std::min(kFft / 2 - 1, int(f1 / binHz));
        double e = 0;
        for (int b = b0; b <= b1; ++b) e += std::norm(m_buf[b]);
        return std::sqrt(e / 1.5) / ref;          // 1,5: energía de la ventana de Hann repartida en ~3 bins
    };
    const double bassLin = zone(30, 150);
    auto toUnit = [](double lin) { return float(std::clamp((20.0 * std::log10(lin + 1e-9) + 54.0) / 54.0, 0.0, 1.0)); };
    const float smooth = float(std::exp(-dt * 10.0));
    m_f.bass = std::max(toUnit(bassLin), m_f.bass * smooth);
    m_f.mid = std::max(toUnit(zone(150, 2500)), m_f.mid * smooth);
    m_f.high = std::max(toUnit(zone(2500, 14000)), m_f.high * smooth);
    m_f.level = std::max(toUnit(std::sqrt(sq / kFft) * 2.0), m_f.level * smooth);

    // Golpe de bajo: energía muy por encima de su media reciente.
    m_onsetNow = false;
    m_sinceOnset += dt;
    if (bassLin > m_bassAvg * 1.6 && bassLin > 0.004 && m_sinceOnset > 0.25) {
        m_onsetNow = true;
        if (m_lastOnset >= 0) {
            double iv = m_clock - m_lastOnset;
            while (iv > 1.0) iv /= 2;                       // golpes saltados: se lleva a 60..240 BPM
            if (iv >= 0.25) {
                m_intervals.push_back(iv);
                if (m_intervals.size() > 16) m_intervals.erase(m_intervals.begin());
            }
        }
        m_lastOnset = m_clock;
        m_sinceOnset = 0;
    }
    const double a = 1.0 - std::exp(-dt / 0.35);           // media de ~1/3 s
    m_bassAvg += (bassLin - m_bassAvg) * a;
}

} // namespace jx
