// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "LinkController.h"

#include "DeckController.h"
#include "engine/AudioEngine.h"

#include <QSettings>
#include <cmath>

#ifdef JX_HAVE_LINK
#include <ableton/Link.hpp>
#endif

namespace jx {

namespace {
constexpr double kQuantum = 4.0;   // un compás de 4 beats
double wrapHalf(double x) {
    x -= std::floor(x);
    return x > 0.5 ? x - 1.0 : x;
}
}

struct LinkController::Impl {
#ifdef JX_HAVE_LINK
    ableton::Link link{120.0};
#endif
};

bool LinkController::available() {
#ifdef JX_HAVE_LINK
    return true;
#else
    return false;
#endif
}

LinkController::LinkController(AudioEngine* engine, QList<DeckController*> decks, QObject* parent)
    : QObject(parent), d(std::make_unique<Impl>()), m_engine(engine), m_decks(std::move(decks)) {
    m_mode = std::clamp(QSettings().value("link/mode", 0).toInt(), 0, 1);
    m_timer.setInterval(20);
    connect(&m_timer, &QTimer::timeout, this, &LinkController::tick);
    if (QSettings().value("link/enabled", false).toBool()) setEnabled(true);
}

LinkController::~LinkController() {
    for (DeckController* dc : m_decks) dc->setExternalClock(false);
#ifdef JX_HAVE_LINK
    d->link.enable(false);
#endif
}

std::chrono::microseconds LinkController::now() const {
    if (m_clock) return m_clock();
#ifdef JX_HAVE_LINK
    // Lo que se oye ahora sale del motor un poco después: compensar el búfer de salida
    const double lat = m_engine ? 2.0 * m_engine->blockSize() / std::max(1.0, m_engine->sampleRate()) : 0.0;
    return d->link.clock().micros() + std::chrono::microseconds(llround(lat * 1e6));
#else
    return std::chrono::microseconds(0);
#endif
}

void LinkController::setEnabled(bool on) {
    if (!available()) on = false;
    if (on == m_enabled) return;
    m_enabled = on;
    QSettings().setValue("link/enabled", on);
#ifdef JX_HAVE_LINK
    d->link.enable(on);
#endif
    for (DeckController* dc : m_decks) dc->setExternalClock(on && m_mode == 1);
    m_lastLeader = nullptr;
    if (on) m_timer.start(); else m_timer.stop();
    emit changed();
    if (on) tick();
}

void LinkController::setMode(int m) {
    m = std::clamp(m, 0, 1);
    if (m == m_mode) return;
    m_mode = m;
    QSettings().setValue("link/mode", m);
    for (DeckController* dc : m_decks) dc->setExternalClock(m_enabled && m_mode == 1);
    m_lastLeader = nullptr;
    emit changed();
}

void LinkController::setSessionTempo(double bpm) {
#ifdef JX_HAVE_LINK
    if (bpm < 20 || bpm > 999) return;
    auto st = d->link.captureAppSessionState();
    st.setTempo(bpm, now());
    d->link.commitAppSessionState(st);
    m_tempo = bpm;
    emit tempoChanged();
#else
    Q_UNUSED(bpm);
#endif
}

DeckController* LinkController::leader() const {
    DeckController* best = nullptr;
    for (DeckController* dc : m_decks) {
        if (!dc->loaded() || !dc->playing() || dc->trackBpm() <= 0) continue;
        if (!best || dc->volume() > best->volume()) best = dc;
    }
    return best;
}

void LinkController::tick() {
#ifdef JX_HAVE_LINK
    if (!m_enabled) return;
    const int peers = int(d->link.numPeers());
    if (peers != m_peers) { m_peers = peers; emit changed(); }
    const auto t = now();
    auto st = d->link.captureAppSessionState();

    if (m_mode == 0) {
        // Jocker-MX manda: tempo del deck que más suena y su compás
        DeckController* L = leader();
        if (L) {
            const double bpm = L->localBpm();
            const double beat = L->beatIndex() + L->beatPhase();
            bool commit = false;
            if (bpm > 0 && std::abs(st.tempo() - bpm) > 0.005) { st.setTempo(bpm, t); commit = true; }
            const double drift = wrapHalf(st.beatAtTime(t, kQuantum) - beat);
            const bool newLeader = L != m_lastLeader;
            if (newLeader || (std::abs(drift) > 0.03 && t - m_lastForce > std::chrono::seconds(2))) {
                // Alinear la sesión con el beat (y el compás) del deck: sólo al cambiar de deck o si se fue de fase
                st.forceBeatAtTime(beat, t, kQuantum);
                m_lastForce = t;
                commit = true;
            }
            m_lastLeader = L;
            if (commit) d->link.commitAppSessionState(st);
        } else {
            m_lastLeader = nullptr;
        }
    } else {
        // Seguir a Link: los decks con SYNC bloqueado van al tempo y la fase de la sesión
        const double phase = st.phaseAtTime(t, 1.0);
        for (DeckController* dc : m_decks) dc->followClock(st.tempo(), phase);
    }

    const double tempo = st.tempo(), ph = st.phaseAtTime(t, kQuantum);
    if (std::abs(tempo - m_tempo) > 1e-3 || std::abs(ph - m_phase) > 0.02) {
        m_tempo = tempo;
        m_phase = ph;
        emit tempoChanged();
    }
#endif
}

} // namespace jx
