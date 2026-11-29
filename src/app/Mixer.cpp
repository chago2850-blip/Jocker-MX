// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Mixer.h"

#include <QCoreApplication>
#include <QSettings>
#include <algorithm>

namespace jx {

Mixer::Mixer(AudioEngine* engine, QList<DeckController*> decks, QObject* parent)
    : QObject(parent), m_engine(engine), m_decks(std::move(decks)) {
    m_timer.setInterval(16);     // ~60 Hz
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Mixer::tick);
    m_timer.start();
    QSettings st;
    m_engine->xfCurve.store(std::clamp(st.value("mixer/xfCurve", 0).toInt(), 0, 2));
    m_deckCount = st.value("mixer/decks", 2).toInt() == 4 && m_decks.size() >= 4 ? 4 : 2;
    m_engine->externalMixer.store(st.value("mixer/external", false).toBool() && m_engine->outputChannels() >= 4);
}

int Mixer::audioPeriod() const { return m_engine->blockSize(); }

void Mixer::refreshAudioDevices() {
    m_audioDevices = AudioEngine::playbackDevices();
    emit audioChanged();
}

bool Mixer::setAudioOutput(const QString& device, int period) {
    const bool ok = m_engine->restart(device, period);
    QSettings st;
    st.setValue("audio/device", device);
    st.setValue("audio/period", period);
    if (m_engine->outputChannels() < 4) m_engine->externalMixer.store(false);
    m_audioDevices = AudioEngine::playbackDevices();
    emit audioChanged();
    emit changed();
    return ok && m_engine->deviceName() == (device.isEmpty() ? m_engine->deviceName() : device);
}

void Mixer::setCrossfaderCurve(int c) {
    c = std::clamp(c, 0, 2);
    if (c == crossfaderCurve()) return;
    m_engine->xfCurve.store(c);
    QSettings().setValue("mixer/xfCurve", c);
    emit changed();
}

QStringList Mixer::curveNames() const {
    return {QCoreApplication::translate("jx", "Suave"), QCoreApplication::translate("jx", "Mezcla larga"),
            QCoreApplication::translate("jx", "Corte (scratch)")};
}

void Mixer::setDeckCount(int n) {
    n = n >= 4 && m_decks.size() >= 4 ? 4 : 2;
    if (n == m_deckCount) return;
    m_deckCount = n;
    QSettings().setValue("mixer/decks", n);
    emit changed();
    emit layersChanged();
}

void Mixer::setExternalMixer(bool v) {
    v = v && externalMixerAvailable();
    if (v == externalMixer()) return;
    m_engine->externalMixer.store(v);
    QSettings().setValue("mixer/external", v);
    emit changed();
}

void Mixer::tick() {
    for (auto* d : m_decks) d->tick();
    const double l = std::max<double>(m_engine->masterPeakL.load(), m_l * 0.86);
    const double r = std::max<double>(m_engine->masterPeakR.load(), m_r * 0.86);
    const bool lim = m_engine->limiterGainReduction.load() > 0.01f;
    if (std::abs(l - m_l) > 1e-4 || std::abs(r - m_r) > 1e-4 || lim != m_limiting) {
        m_l = l; m_r = r; m_limiting = lim;
        emit levelsChanged();
    }
}

} // namespace jx
