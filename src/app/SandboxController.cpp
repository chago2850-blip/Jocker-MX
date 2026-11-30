// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "SandboxController.h"

#include "Mixer.h"

#include <QCoreApplication>
#include <QThread>

namespace jx {

namespace {
// En este orden: el rango antes que el pitch; el sync bloqueado al final (mover el pitch lo suelta)
const char* const kDeckProps[] = {"pitchRange", "pitch", "keyLock", "keyShift", "fluidGrid", "stabilizer", "reverse",
                                  "gain", "eqHigh", "eqMid", "eqLow", "filter", "volume", "xfAssign", "syncLock"};
const char* const kMixerProps[] = {"crossfaderCurve", "crossfader"};
}

SandboxController::SandboxController(AudioEngine* engine, QList<DeckController*> decks, Mixer* mixer, QObject* parent)
    : QObject(parent), m_engine(engine), m_decks(std::move(decks)), m_mixer(mixer) {
    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &SandboxController::tick);
}

void SandboxController::enter() {
    if (m_active) return;
    m_snap.assign(size_t(m_decks.size()), {});
    std::vector<const Track*> tracks(size_t(m_engine->numDecks()), nullptr);
    for (int i = 0; i < m_decks.size(); ++i) {
        DeckController* d = m_decks[i];
        Snap& s = m_snap[size_t(i)];
        s.track = d->trackPtr();
        s.stems = d->stemsPtr();
        for (const char* p : kDeckProps) s.props.insert(QString::fromLatin1(p), d->property(p));
        s.stemOn = d->stemOn();
        if (i < int(tracks.size())) tracks[size_t(i)] = s.track.get();
    }
    m_mixerProps.clear();
    if (m_mixer) for (const char* p : kMixerProps) m_mixerProps.insert(QString::fromLatin1(p), m_mixer->property(p));
    m_engine->enterSandbox(tracks);
    m_active = true;
    m_clock.start();
    m_timer.start();
    emit activeChanged();
    emit tick();
}

void SandboxController::exit() {
    if (!m_active) return;
    // 1) La pista que oye el público vuelve a cada deck (si la cambiaste) con sus controles
    for (int i = 0; i < m_decks.size() && i < int(m_snap.size()); ++i) {
        DeckController* d = m_decks[i];
        const Snap& s = m_snap[size_t(i)];
        d->setProperty("syncLock", false);
        if (s.track && d->trackPtr() != s.track) d->installTrack(s.track, s.stems);
        for (const char* p : kDeckProps) {
            const QVariant v = s.props.value(QString::fromLatin1(p));
            if (v.isValid()) d->setProperty(p, v);
        }
        for (int k = 0; k < s.stemOn.size(); ++k) d->setStem(k, s.stemOn[k].toBool());
    }
    if (m_mixer)
        for (const char* p : kMixerProps) {
            const QVariant v = m_mixerProps.value(QString::fromLatin1(p));
            if (v.isValid()) m_mixer->setProperty(p, v);
        }
    // 2) El motor pasa la reproducción de los fantasmas a los decks reales en el siguiente bloque
    m_engine->exitSandbox();
    m_active = false;
    m_timer.stop();
    // Las pistas del público siguen vivas un momento (el hilo de audio podría estar leyéndolas)
    auto keep = std::make_shared<std::vector<Snap>>(std::move(m_snap));
    m_snap.clear();
    QTimer::singleShot(2000, this, [keep]() {});
    for (DeckController* d : m_decks) emit d->loopChanged();
    emit activeChanged();
    emit tick();
}

} // namespace jx
