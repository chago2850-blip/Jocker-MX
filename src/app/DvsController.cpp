// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "DvsController.h"

#include "DeckController.h"
#include "engine/AudioEngine.h"
#include "engine/DvsInput.h"
#include "engine/MicInput.h"

#include <QSettings>
#include <algorithm>
#include <cmath>
#include <vector>

namespace jx {

DvsController::DvsController(AudioEngine* engine, DeckController* a, DeckController* b, QObject* parent)
    : QObject(parent), m_engine(engine), m_decks{a, b}, m_input(std::make_unique<DvsInput>()) {
    QSettings s;
    m_device = s.value("dvs/device", -1).toInt();
    m_carrier = std::clamp(s.value("dvs/carrier", 0).toInt(), 0, 1);
    m_use[0] = s.value("dvs/deckA", true).toBool();
    m_use[1] = s.value("dvs/deckB", true).toBool();
    m_swap[0] = s.value("dvs/swapA", false).toBool();
    m_swap[1] = s.value("dvs/swapB", false).toBool();
    m_absolute = s.value("dvs/absolute", false).toBool();
    applyLookup();
    m_timer.setInterval(5);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &DvsController::tick);
    if (qEnvironmentVariableIntValue("JX_FAKE_DVS")) {
        // Tocadiscos de prueba: A gira normal (+2 %), B hace scratch adelante y atrás
        m_testFeed = true;
        m_fake.setInterval(10);
        connect(&m_fake, &QTimer::timeout, this, [this] {
            const double sr = m_engine ? m_engine->sampleRate() : 48000.0;
            const int n = int(sr / 100);
            std::vector<float> buf(size_t(n) * 4);
            const double w = 2 * M_PI * carrierHz(m_carrier) / sr;
            for (int i = 0; i < n; ++i) {
                const double t = m_fakeT + double(i) / sr;
                m_fakePh[0] += w * 1.02;
                m_fakePh[1] += w * 1.6 * std::sin(2 * M_PI * 0.7 * t);
                for (int k = 0; k < 2; ++k) {
                    buf[size_t(i) * 4 + k * 2] = float(0.4 * std::cos(m_fakePh[k]));
                    buf[size_t(i) * 4 + k * 2 + 1] = float(0.4 * std::sin(m_fakePh[k]));
                }
            }
            m_fakeT += double(n) / sr;
            m_input->feed(buf.data(), n, 4);
        });
    }
}

DvsController::~DvsController() {
    m_timer.stop();
    m_input->stop();
}

QStringList DvsController::carrierNames() const {
    return {QStringLiteral("Serato (1 kHz)"), QStringLiteral("Traktor (2 kHz)")};
}

void DvsController::save() {
    QSettings s;
    s.setValue("dvs/device", m_device);
    s.setValue("dvs/carrier", m_carrier);
    s.setValue("dvs/deckA", m_use[0]);
    s.setValue("dvs/deckB", m_use[1]);
    s.setValue("dvs/swapA", m_swap[0]);
    s.setValue("dvs/swapB", m_swap[1]);
    s.setValue("dvs/absolute", m_absolute);
    emit settingsChanged();
}

void DvsController::refreshDevices() {
    const QStringList d = MicInput::devices();
    if (d != m_devices) { m_devices = d; emit devicesChanged(); }
}

void DvsController::setDevice(int i) {
    if (i == m_device) return;
    m_device = i;
    save();
    if (m_on) restart();
}

void DvsController::applyLookup() {
    m_input->setLookup(m_absolute ? std::make_shared<const TimecodeLookup>(*TimecodeFormat::find(m_carrier)) : nullptr);
}

void DvsController::setAbsolute(bool v) {
    if (v == m_absolute) return;
    m_absolute = v;
    applyLookup();
    save();
    if (m_on) restart();
}

void DvsController::setCarrier(int c) {
    c = std::clamp(c, 0, 1);
    if (c == m_carrier) return;
    m_carrier = c;
    applyLookup();
    save();
    if (m_on) restart();
}

void DvsController::setUse(int i, bool v) {
    if (m_use[i] == v) return;
    m_use[i] = v;
    if (!v) release(i);
    save();
}

void DvsController::setSwap(int i, bool v) {
    if (m_swap[i] == v) return;
    m_swap[i] = v;
    save();
    if (m_on) restart();
}

bool DvsController::running() const { return m_testFeed ? m_on : m_input->running(); }
QString DvsController::deviceName() const { return m_input->deviceName(); }
int DvsController::channels() const { return m_testFeed && m_on ? 4 : m_input->channels(); }

bool DvsController::restart() {
    m_error.clear();
    const double sr = m_engine ? m_engine->sampleRate() : 48000.0;
    bool ok = true;
    if (m_testFeed) m_input->configure(sr, carrierHz(m_carrier), m_swap[0], m_swap[1]);
    else ok = m_input->start(m_device, sr, carrierHz(m_carrier), m_swap[0], m_swap[1], &m_error);
    emit stateChanged();
    return ok;
}

void DvsController::setOn(bool v) {
    if (v == m_on) return;
    m_on = v;
    if (v) {
        refreshDevices();
        if (!restart()) { m_on = false; emit stateChanged(); return; }
        m_timer.start();
        if (m_testFeed && qEnvironmentVariableIntValue("JX_FAKE_DVS")) m_fake.start();
    } else {
        m_fake.stop();
        m_timer.stop();
        m_input->stop();
        for (int i = 0; i < 2; ++i) { release(i); m_level[i] = m_speed[i] = 0; m_signal[i] = false; }
        emit meter();
        emit stateChanged();
    }
}

void DvsController::release(int i) {
    if (!m_taken[i]) return;
    m_taken[i] = false;
    if (m_decks[i]) m_decks[i]->scratchEnd();
}

void DvsController::tick() {
    if (!m_on) return;
    const int ch = channels();
    for (int i = 0; i < 2; ++i) {
        const DvsInput::DeckState& st = m_input->deck(i);
        const bool present = ch >= (i + 1) * 2;
        m_level[i] = present ? st.level.load(std::memory_order_relaxed) : 0;
        m_signal[i] = present && st.signal.load(std::memory_order_relaxed);
        m_speed[i] = m_signal[i] ? st.speed.load(std::memory_order_relaxed) : 0;
        m_locked[i] = m_absolute && m_signal[i] && st.positionValid.load(std::memory_order_relaxed);
        DeckController* d = m_decks[i];
        if (!d || !m_use[i] || !present || !d->loaded()) { release(i); continue; }
        // El plato manda desde que se detecta el disco: con aguja, la velocidad del disco; al levantarla, la pista se queda quieta.
        // Un tocadiscos sin conectar no bloquea su deck: sólo toma el control cuando llega señal.
        if (!m_taken[i]) {
            if (!m_signal[i]) continue;
            d->scratchBegin();
            m_taken[i] = true;
        }
        d->scratchMove(m_speed[i]);
        // Modo absoluto: si la aguja cayó en otro lugar del disco (o la pista se desvió), la pista salta ahí
        if (m_locked[i]) {
            const double want = st.position.load(std::memory_order_relaxed);
            const double sr = m_engine ? m_engine->sampleRate() : 48000.0;
            const double have = d->positionFrames() / sr;
            if (std::abs(want - have) > 0.08 && want < d->duration()) d->seekSeconds(want);
        }
    }
    if (++m_meterDiv >= 12) { m_meterDiv = 0; emit meter(); }   // ~15 veces por segundo para la interfaz
}

} // namespace jx
