// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "VisualController.h"

#include <QCoreApplication>

#include "DeckController.h"
#include "Mixer.h"
#include "visuals/VisualRenderer.h"

#include <QSettings>
#include <algorithm>
#include <cmath>

namespace jx {

VisualController::VisualController(AudioEngine* engine, DeckController* a, DeckController* b, Mixer* mixer, QObject* parent)
    : QObject(parent), m_engine(engine), m_a(a), m_b(b), m_mixer(mixer), m_ring(new std::atomic<float>[kRing]) {
    for (size_t i = 0; i < kRing; ++i) m_ring[i].store(0.f, std::memory_order_relaxed);
    m_window.resize(SpectrumAnalysis::kFft);
    QSettings s;
    m_style = std::clamp(s.value("visuals/style", 0).toInt(), 0, VisualRenderer::StyleCount - 1);
    m_activeStyle = m_style;
    m_autoCycle = s.value("visuals/autoCycle", true).toBool();
    m_effect = std::clamp(s.value("visuals/effect", 0).toInt(), 0, int(VideoFx::Count) - 1);
    m_mode = std::clamp(s.value("visuals/mode", 0).toInt(), 0, 2);
    m_showTitle = s.value("visuals/showTitle", true).toBool();
    m_djName = s.value("visuals/djName").toString();
    m_timer.setInterval(33);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, [this]() {
        const qint64 now = m_clock.elapsed();
        analyzeNow((now - m_lastMs) / 1000.0);
        m_lastMs = now;
    });
    m_clock.start();
}

VisualController::~VisualController() {
    if (m_engine) m_engine->setTap(kTapSlot, nullptr);
}

QStringList VisualController::styleNames() const { return VisualRenderer::styleNames(); }
QStringList VisualController::fxNames() const { return videoFxNames(); }
QStringList VisualController::modeNames() const {
    return {QCoreApplication::translate("jx", "Si no hay video"), QCoreApplication::translate("jx", "Siempre"), QCoreApplication::translate("jx", "Apagados")};
}

void VisualController::save() {
    QSettings s;
    s.setValue("visuals/style", m_style);
    s.setValue("visuals/autoCycle", m_autoCycle);
    s.setValue("visuals/effect", m_effect);
    s.setValue("visuals/mode", m_mode);
    s.setValue("visuals/showTitle", m_showTitle);
    s.setValue("visuals/djName", m_djName);
    emit settingsChanged();
}

void VisualController::setStyle(int st) {
    st = std::clamp(st, 0, VisualRenderer::StyleCount - 1);
    m_style = st;
    m_beatsInStyle = 0;
    if (m_activeStyle != st) { m_activeStyle = st; emit activeStyleChanged(); }
    save();
}
void VisualController::setAutoCycle(bool on) { if (on != m_autoCycle) { m_autoCycle = on; m_beatsInStyle = 0; save(); } }
void VisualController::setEffect(int fx) { fx = std::clamp(fx, 0, int(VideoFx::Count) - 1); if (fx != m_effect) { m_effect = fx; save(); } }
void VisualController::setMode(int m) { m = std::clamp(m, 0, 2); if (m != m_mode) { m_mode = m; save(); } }
void VisualController::setShowTitle(bool on) { if (on != m_showTitle) { m_showTitle = on; save(); } }
void VisualController::setDjName(const QString& n) { if (n.trimmed() != m_djName) { m_djName = n.trimmed(); save(); } }

void VisualController::nextStyle() {
    m_activeStyle = (m_activeStyle + 1) % VisualRenderer::StyleCount;
    m_beatsInStyle = 0;
    emit activeStyleChanged();
}

void VisualController::addViewer() {
    if (m_viewers++ == 0) {
        m_an.reset();
        m_rate = m_engine ? m_engine->sampleRate() : 48000;
        if (m_engine) m_engine->setTap(kTapSlot, this);
        m_lastMs = m_clock.elapsed();
        m_timer.start();
        emit activeChanged();
    }
}

void VisualController::removeViewer() {
    if (m_viewers <= 0) return;
    if (--m_viewers == 0) {
        m_timer.stop();
        if (m_engine) m_engine->setTap(kTapSlot, nullptr);
        emit activeChanged();
    }
}

void VisualController::push(const float* stereo, int frames) {
    size_t h = m_head.load(std::memory_order_relaxed);
    for (int i = 0; i < frames; ++i) {
        m_ring[h % kRing].store(0.5f * (stereo[2 * i] + stereo[2 * i + 1]), std::memory_order_relaxed);
        ++h;
    }
    m_head.store(h, std::memory_order_release);
}

void VisualController::onBeat() {
    VisualFrame& f = m_an.frame();
    ++f.beatCount;
    m_sinceBeat = 0;
    if (m_autoCycle && ++m_beatsInStyle >= 64) {   // 16 compases de 4/4
        m_beatsInStyle = 0;
        m_activeStyle = (m_activeStyle + 1) % VisualRenderer::StyleCount;
        emit activeStyleChanged();
    }
}

void VisualController::analyzeNow(double dt) {
    const size_t h = m_head.load(std::memory_order_acquire);
    const int n = SpectrumAnalysis::kFft;
    for (int i = 0; i < n; ++i) m_window[i] = m_ring[(h + kRing - n + i) % kRing].load(std::memory_order_relaxed);
    m_an.process(m_window.data(), n, m_rate, dt);

    // Deck que manda: el que suena, y si suenan los dos, el que el crossfader deja más alto.
    DeckController* lead = nullptr;
    double best = 0;
    const double xf = m_mixer ? m_mixer->crossfader() : 0;
    for (DeckController* d : {m_a.data(), m_b.data()}) {
        if (!d || !d->playing()) continue;
        const double w = (d->index() == 0 ? std::min(1.0, 1.0 - xf) : std::min(1.0, 1.0 + xf)) * std::max(0.05, d->volume());
        if (w > best) { best = w; lead = d; }
    }
    QString title;
    if (lead) title = lead->artist().isEmpty() ? lead->title() : lead->artist() + QStringLiteral(" · ") + lead->title();
    m_title = title;

    VisualFrame& f = m_an.frame();
    m_sinceBeat += std::clamp(dt, 0.0, 0.5);
    if (lead && lead->bpm() > 0) {
        // Con BPM: el golpe cae exacto en la cuadrícula del deck
        m_bpm = lead->bpm();
        const int bi = lead->beatIndex();
        if (bi != m_lastDeckBeat) { if (bi > m_lastDeckBeat || bi < m_lastDeckBeat - 1) onBeat(); m_lastDeckBeat = bi; }
        f.beat = float(std::exp(-std::clamp(lead->beatPhase(), 0.0, 1.0) * 5.0));
    } else {
        // Sin BPM: los golpes del bajo
        m_bpm = m_an.estimatedBpm();
        m_lastDeckBeat = -1000000;
        if (m_an.onsetNow()) onBeat();
        f.beat = float(std::exp(-m_sinceBeat * 7.0));
    }
    if (f.level < 0.02) f.beat *= 0.2f;   // en silencio no hay golpe
    emit frameUpdated();
}

} // namespace jx
