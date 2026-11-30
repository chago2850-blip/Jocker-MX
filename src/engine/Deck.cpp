// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Deck.h"

#include <rubberband/RubberBandStretcher.h>
#include "stems/StemSeparator.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace jx {

namespace {
// Interpolación Hermite de 4 puntos
inline float hermite(float xm1, float x0, float x1, float x2, float t) {
    const float c = (x1 - xm1) * 0.5f;
    const float v = x0 - x1;
    const float w = c + v;
    const float a = w + v + (x2 - x0) * 0.5f;
    const float b = w + a;
    return ((((a * t) - b) * t + c) * t + x0);
}

} // namespace

// Muestra i del canal ch con la mezcla de stems aplicada (otros = mezcla − voz − batería − bajo)
inline float Deck::at(const Track* t, int64_t i, int ch) const {
    if (i < 0 || i >= t->frames) return 0.0f;
    const size_t k = static_cast<size_t>(i) * 2 + ch;
    const float mix = t->pcm[k];
    if (!m_stemMix) return mix;
    const float v = m_sd->stem[0][k] * StemData::kScale;
    const float d = m_sd->stem[1][k] * StemData::kScale;
    const float b = m_sd->stem[2][k] * StemData::kScale;
    const float kk = m_hasKick ? m_sd->stem[3][k] * StemData::kScale : 0.f;   // bombo (parte de la batería)
    return m_g[0] * v + m_g[1] * (d - kk) + m_g[4] * kk + m_g[2] * b + m_g[3] * (mix - v - d - b);
}

inline void Deck::stepStemGains() {
    for (int s = 0; s < 5; ++s) m_g[s] += (m_tg[s] - m_g[s]) * 0.0025f;   // ~8 ms, sin chasquidos
}

Deck::Deck(int index) : m_index(index) {}
Deck::~Deck() = default;

void Deck::prepare(double sampleRate, int maxBlock) {
    m_sr = sampleRate;
    m_maxBlock = std::max(maxBlock, 4096);
    using RB = RubberBand::RubberBandStretcher;
    m_rb = std::make_unique<RB>(static_cast<size_t>(sampleRate), 2,
                                RB::OptionProcessRealTime | RB::OptionEngineFaster |
                                    RB::OptionTransientsCrisp | RB::OptionPitchHighConsistency,
                                1.0, 1.0);
    m_rb->setMaxProcessSize(m_maxBlock);
    m_inL.assign(m_maxBlock, 0.f); m_inR.assign(m_maxBlock, 0.f);
    m_outL.assign(m_maxBlock, 0.f); m_outR.assign(m_maxBlock, 0.f);
}

void Deck::setTrack(const Track* t) {
    playing.store(false);
    loopActive.store(false);
    reachedEnd.store(false);
    m_track.store(t, std::memory_order_release);
}

void Deck::adoptState(const Deck& o) {
    playing.store(o.playing.load(std::memory_order_relaxed), std::memory_order_relaxed);
    pitch.store(o.pitch.load(std::memory_order_relaxed), std::memory_order_relaxed);
    keyLock.store(o.keyLock.load(std::memory_order_relaxed), std::memory_order_relaxed);
    keyShift.store(o.keyShift.load(std::memory_order_relaxed), std::memory_order_relaxed);
    stabilize.store(o.stabilize.load(std::memory_order_relaxed), std::memory_order_relaxed);
    reverse.store(o.reverse.load(std::memory_order_relaxed), std::memory_order_relaxed);
    loopActive.store(o.loopActive.load(std::memory_order_relaxed), std::memory_order_relaxed);
    loopStart.store(o.loopStart.load(std::memory_order_relaxed), std::memory_order_relaxed);
    loopEnd.store(o.loopEnd.load(std::memory_order_relaxed), std::memory_order_relaxed);
    brakeSeconds.store(o.brakeSeconds.load(std::memory_order_relaxed), std::memory_order_relaxed);
    for (int s = 0; s < 5; ++s) stemGain[s].store(o.stemGain[s].load(std::memory_order_relaxed), std::memory_order_relaxed);
    nudge.store(0.0, std::memory_order_relaxed);
    scratchActive.store(false, std::memory_order_relaxed);
    spin.store(0, std::memory_order_relaxed);
    m_spinState = 0;
    m_slipActive = false;
    const Track* mine = m_track.load(std::memory_order_acquire);
    if (mine != o.m_cur) {   // el dueño todavía no cambió la pista: no tocar la posición
        m_cur = mine;
        return;
    }
    m_cur = o.m_cur;
    m_pos = o.m_pos;
    m_rate = o.m_rate;
    m_seekRequest.store(-1.0, std::memory_order_relaxed);
    for (int s = 0; s < 5; ++s) { m_g[s] = o.m_g[s]; m_tg[s] = o.m_tg[s]; }
    m_wasStretching = false;   // el estirador empieza limpio
    reachedEnd.store(o.reachedEnd.load(std::memory_order_relaxed), std::memory_order_relaxed);
    position.store(m_pos, std::memory_order_relaxed);
}

void Deck::process(float* out, int n) {
    const Track* t = m_track.load(std::memory_order_acquire);
    if (t != m_cur) {
        m_cur = t;
        m_pos = 0.0;
        m_rate = 0.0;
        if (m_rb) m_rb->reset();
        position.store(0.0, std::memory_order_relaxed);
    }
    const double seek = m_seekRequest.exchange(-1.0, std::memory_order_acq_rel);
    if (!t || t->frames == 0) {
        if (seek >= 0.0) m_pos = seek;
        std::memset(out, 0, sizeof(float) * n * 2);
        return;
    }

    // Estado de stems para este bloque
    m_sd = t->stems.load(std::memory_order_acquire);
    bool anyOff = false;
    for (int s = 0; s < 5; ++s) {
        m_tg[s] = stemGain[s].load(std::memory_order_relaxed);
        anyOff = anyOff || std::abs(m_tg[s] - 1.f) > 1e-4f || std::abs(m_g[s] - 1.f) > 1e-4f;
    }
    m_stemMix = m_sd && anyOff && m_sd->frames == t->frames;
    m_hasKick = m_stemMix && m_sd->stem[3].size() == m_sd->stem[1].size();
    if (m_stemMix && !m_hasKick) m_tg[4] = m_tg[1];   // sin bombo separado: va con la batería
    if (!m_stemMix) for (float& g : m_g) g = m_sd ? g : 1.f;

    const bool scratch = scratchActive.load(std::memory_order_relaxed);
    const bool isPlaying = playing.load(std::memory_order_relaxed);
    const bool rev = reverse.load(std::memory_order_relaxed);
    double normal = baseRate() * (1.0 + nudge.load(std::memory_order_relaxed));
    // BPM Stabilizer: acelera o frena cada beat de una pista de tempo variable para que suene a su BPM promedio
    if (stabilize.load(std::memory_order_relaxed) && t->hasFluidGrid()) {
        const double local = t->localBeatLength(m_pos);
        if (local > 0) normal *= std::clamp(local / t->beatLength(), 0.8, 1.25);   // beat largo (lento) → más rápido
    }

    // Slip: mientras se hace scratch, loop o reversa, una posición "fantasma" sigue a tempo; al soltar se vuelve a ella.
    const bool diverted = scratch || rev || loopActive.load(std::memory_order_relaxed);
    if (slip.load(std::memory_order_relaxed) && isPlaying) {
        if (diverted && !m_slipActive) { m_slipActive = true; m_slipPos = m_pos; }
    } else if (m_slipActive && !diverted) {
        m_slipActive = false;   // slip apagado o deck en pausa: se queda donde está
    }
    if (seek >= 0.0) {
        m_pos = seek;
        if (!diverted) m_slipActive = false;   // un salto normal (hot cue, beat jump) cancela el slip; el slicer no
        if (m_rb) m_rb->reset();
    }
    if (m_slipActive && !diverted) {
        m_slipActive = false;
        m_pos = std::clamp(m_slipPos, 0.0, static_cast<double>(t->frames));
        if (m_rb) m_rb->reset();
    }

    // Freno y backspin: la velocidad baja sola hasta parar y el deck queda en pausa
    const int sp = spin.load(std::memory_order_relaxed);
    if (sp != m_spinState) {
        m_spinState = sp;
        const double secs = std::max(0.05f, brakeSeconds.load(std::memory_order_relaxed)) * (sp == 2 ? 1.5 : 1.0);
        if (sp == 1) m_spinStep = std::max(std::abs(m_rate), 0.1) / (secs * m_sr);
        if (sp == 2) { m_rate = -3.0 * baseRate(); m_spinStep = 3.0 * baseRate() / (secs * m_sr); }
    }

    double target = 0.0;
    if (scratch) target = scratchRate.load(std::memory_order_relaxed);
    else if (isPlaying) target = rev ? -normal : normal;

    const int shift = keyShift.load(std::memory_order_relaxed);
    const bool lock = keyLock.load(std::memory_order_relaxed);
    const bool stretch = !scratch && m_spinState == 0 && (lock || shift != 0) && target > 0.2 && m_rb && n <= m_maxBlock;
    if (stretch) {
        // Cambio de tono: con key lock sólo los semitonos; sin él, también sube/baja con el tempo (como un vinilo).
        const double scale = std::pow(2.0, shift / 12.0) * (lock ? 1.0 : target);
        if (std::abs(scale - m_lastPitchScale) > 1e-6) { m_rb->setPitchScale(scale); m_lastPitchScale = scale; }
    }
    if (stretch) {
        if (!m_wasStretching) m_rb->reset();
        m_wasStretching = true;
        m_rate = target;
        processStretch(t, out, n, target);
    } else {
        m_wasStretching = false;
        processResample(t, out, n, target);
    }
    if (m_slipActive && isPlaying) m_slipPos = std::min(m_slipPos + normal * n, static_cast<double>(t->frames));
    slipping.store(m_slipActive, std::memory_order_relaxed);
    slipPosition.store(m_slipActive ? m_slipPos : m_pos, std::memory_order_relaxed);
    position.store(m_pos, std::memory_order_relaxed);
}

void Deck::processResample(const Track* t, float* out, int n, double targetRate) {
    // Suavizado de velocidad: arranque/frenado naturales y scratch sin chasquidos.
    const double coef = scratchActive.load(std::memory_order_relaxed) ? 0.004 : 0.02;
    const bool loop = loopActive.load(std::memory_order_relaxed);
    const double ls = loopStart.load(std::memory_order_relaxed);
    const double le = loopEnd.load(std::memory_order_relaxed);
    for (int i = 0; i < n; ++i) {
        if (m_stemMix) stepStemGains();
        if (m_spinState != 0) {
            m_rate = m_rate > 0 ? std::max(0.0, m_rate - m_spinStep) : std::min(0.0, m_rate + m_spinStep);
            if (m_rate == 0.0) {
                m_spinState = 0;
                spin.store(0, std::memory_order_relaxed);
                playing.store(false, std::memory_order_relaxed);
                targetRate = 0.0;
            }
        } else {
            m_rate += (targetRate - m_rate) * coef;
        }
        if (std::abs(m_rate) < 1e-5 && targetRate == 0.0) {
            m_rate = 0.0;
            out[2 * i] = out[2 * i + 1] = 0.f;
            continue;
        }
        const int64_t i0 = static_cast<int64_t>(std::floor(m_pos));
        const float frac = static_cast<float>(m_pos - static_cast<double>(i0));
        for (int ch = 0; ch < 2; ++ch) {
            out[2 * i + ch] = hermite(at(t, i0 - 1, ch), at(t, i0, ch),
                                      at(t, i0 + 1, ch), at(t, i0 + 2, ch), frac);
        }
        m_pos += m_rate;
        if (loop && m_rate > 0 && le > ls && m_pos >= le) m_pos -= (le - ls);
        if (loop && m_rate < 0 && le > ls && m_pos < ls && m_pos > ls - (le - ls)) m_pos += (le - ls);
        if (m_pos < 0) m_pos = 0;
        if (m_pos >= static_cast<double>(t->frames)) {
            m_pos = static_cast<double>(t->frames);
            if (playing.load(std::memory_order_relaxed)) {
                playing.store(false);
                reachedEnd.store(true);
            }
        }
    }
}

void Deck::processStretch(const Track* t, float* out, int n, double rate) {
    m_rb->setTimeRatio(1.0 / rate);
    const bool loop = loopActive.load(std::memory_order_relaxed);
    const double ls = loopStart.load(std::memory_order_relaxed);
    const double le = loopEnd.load(std::memory_order_relaxed);
    int guard = 0;
    while (static_cast<int>(m_rb->available()) < n && guard++ < 64) {
        size_t req = std::min<size_t>(m_rb->getSamplesRequired(), static_cast<size_t>(m_maxBlock));
        if (req == 0) req = 256;
        for (size_t k = 0; k < req; ++k) {
            if (m_stemMix) stepStemGains();
            const int64_t idx = static_cast<int64_t>(m_pos);
            m_inL[k] = at(t, idx, 0);
            m_inR[k] = at(t, idx, 1);
            m_pos += 1.0;
            if (loop && le > ls && m_pos >= le) m_pos -= (le - ls);
        }
        const float* in[2] = {m_inL.data(), m_inR.data()};
        m_rb->process(in, req, false);
    }
    float* outs[2] = {m_outL.data(), m_outR.data()};
    const size_t got = m_rb->retrieve(outs, static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        out[2 * i] = i < static_cast<int>(got) ? m_outL[i] : 0.f;
        out[2 * i + 1] = i < static_cast<int>(got) ? m_outR[i] : 0.f;
    }
    if (m_pos >= static_cast<double>(t->frames)) {
        m_pos = static_cast<double>(t->frames);
        playing.store(false);
        reachedEnd.store(true);
    }
}

} // namespace jx
