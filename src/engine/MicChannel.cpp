// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "MicChannel.h"

#include <algorithm>
#include <cmath>

namespace jx {

static float coef(double seconds, double sr) { return float(std::exp(-1.0 / std::max(1.0, seconds * sr))); }
static float dbToLin(float db) { return std::pow(10.f, db / 20.f); }

MicChannel::MicChannel() { prepare(48000); }

void MicChannel::prepare(double sr) {
    m_sr = sr;
    m_cap = size_t(sr);                    // 1 s de margen
    m_ring.assign(m_cap, 0.f);
    m_head = 0; m_tail = 0; m_primed = false;
    m_hpf.set(Biquad::Type::HighPass, sr, 90.0, 0.707, 0);
    m_hpf.reset();
    m_echo.assign(size_t(sr * 0.32), 0.f);
    m_echoPos = 0;
    m_aGateAtt = coef(0.002, sr);  m_aGateRel = coef(0.15, sr);
    m_aCompAtt = coef(0.005, sr);  m_aCompRel = coef(0.15, sr);
    m_aEnv = coef(0.02, sr);
    m_aDuckDown = coef(0.04, sr);  m_aDuckUp = coef(0.6, sr);
}

void MicChannel::resetInput() { m_flush.store(true, std::memory_order_release); }

void MicChannel::pushInput(const float* mono, int frames) {
    const size_t head = m_head.load(std::memory_order_relaxed);
    const size_t tail = m_tail.load(std::memory_order_acquire);
    const size_t n = std::min<size_t>(size_t(frames), m_cap - (head - tail));
    for (size_t i = 0; i < n; ++i) m_ring[(head + i) % m_cap] = mono[i];
    m_head.store(head + n, std::memory_order_release);
}

void MicChannel::process(float* mic, float* duck, int n) {
    // ---- Leer la entrada con poca latencia: si se acumula (relojes distintos), se salta lo viejo
    size_t tail = m_tail.load(std::memory_order_relaxed);
    const size_t head = m_head.load(std::memory_order_acquire);
    if (m_flush.exchange(false, std::memory_order_acq_rel)) { tail = head; m_primed = false; }
    size_t avail = head - tail;
    const size_t target = size_t(std::max(256, n)) + size_t(m_sr * 0.005);
    if (!m_primed && avail >= target) m_primed = true;
    if (avail > target * 4) { tail = head - target; avail = target; }
    int got = 0;
    if (m_primed) {
        got = int(std::min<size_t>(avail, size_t(n)));
        for (int i = 0; i < got; ++i) mic[i] = m_ring[(tail + size_t(i)) % m_cap];
        tail += size_t(got);
        if (got < n) { underruns.fetch_add(1, std::memory_order_relaxed); m_primed = false; }
    }
    for (int i = got; i < n; ++i) mic[i] = 0.f;
    m_tail.store(tail, std::memory_order_release);

    const bool open = on.load(std::memory_order_relaxed);
    const float g = dbToLin(std::clamp(gainDb.load(std::memory_order_relaxed), -12.f, 24.f));
    const float vol = std::clamp(volume.load(std::memory_order_relaxed), 0.f, 1.5f);
    const bool cut = lowCut.load(std::memory_order_relaxed);
    const float gateTh = dbToLin(gateDb.load(std::memory_order_relaxed));
    const bool gateOn = gateDb.load(std::memory_order_relaxed) > -79.f;
    const bool comp = compressor.load(std::memory_order_relaxed);
    const bool eco = echo.load(std::memory_order_relaxed);
    const int mode = talkover.load(std::memory_order_relaxed);
    const float duckLin = dbToLin(std::clamp(duckDb.load(std::memory_order_relaxed), -40.f, 0.f));
    const float talkTh = dbToLin(talkThresholdDb.load(std::memory_order_relaxed));
    const float compTh = dbToLin(-20.f), ratio = 3.f, makeup = dbToLin(6.f);
    const int holdSamples = int(m_sr * 0.4);

    float pk = 0, pkIn = 0;
    const float target0 = open ? 1.f : 0.f;
    for (int i = 0; i < n; ++i) {
        float x = mic[i] * g;
        pkIn = std::max(pkIn, std::abs(mic[i]));
        if (cut) x = m_hpf.process(x, 0);
        const float ax = std::abs(x);
        // Compuerta: corta el ruido de fondo cuando no hablas (con 200 ms de espera)
        if (gateOn) {
            m_gateEnv = ax > m_gateEnv ? ax : m_gateEnv * m_aGateRel + ax * (1 - m_aGateRel);
            if (m_gateEnv > gateTh) m_gateHold = int(m_sr * 0.2);
            const float tg = m_gateHold > 0 ? 1.f : 0.f;
            if (m_gateHold > 0) --m_gateHold;
            m_gateGain = tg > m_gateGain ? tg + (m_gateGain - tg) * m_aGateAtt : tg + (m_gateGain - tg) * m_aGateRel;
            x *= m_gateGain;
        }
        // Compresor: voz pareja y presente
        if (comp) {
            const float a = std::abs(x);
            m_compEnv = a > m_compEnv ? a + (m_compEnv - a) * m_aCompAtt : a + (m_compEnv - a) * m_aCompRel;
            float gr = 1.f;
            if (m_compEnv > compTh) gr = std::pow(m_compEnv / compTh, 1.f / ratio - 1.f);
            x *= gr * makeup;
        }
        // Eco de MC: 320 ms con retroalimentación
        if (eco) {
            const float d = m_echo[m_echoPos];
            m_echo[m_echoPos] = x + d * 0.35f;
            m_echoPos = (m_echoPos + 1) % m_echo.size();
            x += d * 0.45f;
        }
        // Abrir/cerrar sin chasquidos
        m_curGain += (target0 - m_curGain) * 0.002f;
        x *= m_curGain;
        x = std::clamp(x, -1.f, 1.f);
        // Talkover: ¿hay voz?
        const float av = std::abs(x);
        m_talkEnv = av > m_talkEnv ? av : m_talkEnv * m_aEnv;
        if (open && m_talkEnv > talkTh) m_holdLeft = holdSamples;
        const bool speaking = open && m_holdLeft > 0;
        if (m_holdLeft > 0) --m_holdLeft;
        float duckTarget = 1.f;
        if (mode == TalkAlways && open) duckTarget = duckLin;
        else if (mode == TalkAuto && speaking) duckTarget = duckLin;
        m_duck = duckTarget < m_duck ? duckTarget + (m_duck - duckTarget) * m_aDuckDown : duckTarget + (m_duck - duckTarget) * m_aDuckUp;
        duck[i] = m_duck;
        mic[i] = x * vol;
        pk = std::max(pk, av);
    }
    level.store(pk, std::memory_order_relaxed);
    inputLevel.store(pkIn, std::memory_order_relaxed);
    duckNow.store(m_duck, std::memory_order_relaxed);
    talking.store(open && m_holdLeft > 0, std::memory_order_relaxed);
}

} // namespace jx
