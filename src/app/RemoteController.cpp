// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "RemoteController.h"

#include "AutomixController.h"
#include "DeckController.h"
#include "Mixer.h"
#include "RecordingController.h"
#include "SamplerController.h"
#include "broadcast/LocalRadio.h"

#include <QJsonArray>
#include <QSettings>
#include <QTimer>

namespace jx {

RemoteController::RemoteController(QList<DeckController*> decks, Mixer* mixer, AutomixController* automix,
                                   SamplerController* sampler, RecordingController* recorder, QObject* parent)
    : QObject(parent), m_decks(std::move(decks)), m_mixer(mixer), m_automix(automix), m_sampler(sampler), m_recorder(recorder) {
    QSettings s;
    m_port = s.value("remote/port", 8092).toInt();
    m_autoStart = s.value("remote/auto", false).toBool();
    const QString saved = s.value("remote/pin").toString();
    if (saved.size() == 4) m_server.setPin(saved);
    else s.setValue("remote/pin", m_server.pin());
    m_server.setState([this]() { return state(); });
    m_server.setCommand([this](const QJsonObject& c) { return command(c); });
    connect(&m_server, &RemoteServer::clientsChanged, this, &RemoteController::clientsChanged);
    connect(&m_server, &RemoteServer::commandReceived, this, [this](const QString& c) { m_last = c; emit clientsChanged(); });
    auto* t = new QTimer(this);   // los controles que dejan de preguntar desaparecen de la cuenta
    t->setInterval(5000);
    connect(t, &QTimer::timeout, this, &RemoteController::clientsChanged);
    t->start();
}

void RemoteController::setPort(int p) {
    p = std::clamp(p, 1024, 65535);
    if (p == m_port) return;
    m_port = p;
    QSettings().setValue("remote/port", p);
    if (running()) { stop(); start(); }
    emit statusChanged();
}

void RemoteController::setAutoStart(bool on) {
    if (on == m_autoStart) return;
    m_autoStart = on;
    QSettings().setValue("remote/auto", on);
    emit statusChanged();
}

QStringList RemoteController::urls() const {
    QStringList out;
    if (!running()) return out;
    for (const QString& ip : LocalRadio::lanAddresses()) out << QStringLiteral("http://%1:%2/").arg(ip).arg(m_server.port());
    if (out.isEmpty()) out << QStringLiteral("http://localhost:%1/").arg(m_server.port());
    return out;
}

QString RemoteController::url() const {
    const QStringList u = urls();
    return u.isEmpty() ? QString() : u.first() + QStringLiteral("?pin=") + pin();
}

bool RemoteController::start() {
    m_error.clear();
    const bool ok = m_server.start(m_port, &m_error);
    emit statusChanged();
    return ok;
}

void RemoteController::stop() {
    m_server.stop();
    emit statusChanged();
    emit clientsChanged();
}

void RemoteController::newPin() {
    m_server.setPin(RemoteServer::randomPin());
    QSettings().setValue("remote/pin", m_server.pin());
    emit statusChanged();
}

QJsonObject RemoteController::state() const {
    QJsonArray decks;
    for (DeckController* d : m_decks) {
        QJsonArray hot, names;
        const QVariantList h = d->hotCues();
        const QStringList n = d->hotCueNames();
        for (int i = 0; i < 4; ++i) {   // la página muestra 4 por deck
            hot.append(h.value(i, -1.0).toDouble());
            names.append(n.value(i));
        }
        decks.append(QJsonObject{{"title", d->loaded() ? d->title() : QString()}, {"artist", d->artist()}, {"bpm", d->bpm()},
                                 {"key", d->musicalKey()}, {"position", d->position()}, {"duration", d->duration()},
                                 {"playing", d->playing()}, {"syncLock", d->syncLock()}, {"loop", d->loopActive()},
                                 {"volume", d->volume()}, {"pitch", d->pitch()}, {"pitchPercent", d->pitchPercent()},
                                 {"hotCues", hot}, {"hotNames", names}});
    }
    QJsonArray pads;
    if (m_sampler) {
        const QStringList names = m_sampler->names();
        const QVariantList playing = m_sampler->playing();
        for (int i = 0; i < 8; ++i) pads.append(QJsonObject{{"name", names.value(i)}, {"playing", playing.value(i).toBool()}});
    }
    return QJsonObject{{"decks", decks}, {"crossfader", m_mixer ? m_mixer->crossfader() : 0.0},
                       {"master", m_mixer ? m_mixer->masterVolume() : 1.0},
                       {"automix", m_automix && m_automix->enabled()}, {"next", m_automix ? m_automix->nextTitle() : QString()},
                       {"recording", m_recorder && m_recorder->recording()}, {"sampler", pads}};
}

QString RemoteController::command(const QJsonObject& c) {
    const QString cmd = c.value("cmd").toString();
    const double v = c.value("value").toDouble();
    const int deck = c.value("deck").toInt(-1);
    DeckController* d = deck >= 0 && deck < m_decks.size() ? m_decks[deck] : nullptr;
    static const QStringList deckCmds = {"play", "cuedown", "cueup", "sync", "synclock", "hotcue", "loop", "loopexit",
                                         "jump", "volume", "pitch", "eqhigh", "eqmid", "eqlow", "filter"};
    if (deckCmds.contains(cmd) && !d) return tr("Falta el deck");
    if (cmd == "play") d->playPause();
    else if (cmd == "cuedown") d->cueDown();
    else if (cmd == "cueup") d->cueUp();
    else if (cmd == "sync") d->sync();
    else if (cmd == "synclock") d->setSyncLock(!d->syncLock());
    else if (cmd == "hotcue") d->hotCue(int(v));
    else if (cmd == "loop") d->autoLoop(v > 0 ? v : 4);
    else if (cmd == "loopexit") d->loopExit();
    else if (cmd == "jump") d->beatJump(v);
    else if (cmd == "volume") d->setVolume(std::clamp(v, 0.0, 1.0));
    else if (cmd == "pitch") { d->setSyncLock(false); d->setPitch(std::clamp(v, -1.0, 1.0)); }
    else if (cmd == "eqhigh") d->setEqHigh(std::clamp(v, -1.0, 1.0));
    else if (cmd == "eqmid") d->setEqMid(std::clamp(v, -1.0, 1.0));
    else if (cmd == "eqlow") d->setEqLow(std::clamp(v, -1.0, 1.0));
    else if (cmd == "filter") d->setFilter(std::clamp(v, -1.0, 1.0));
    else if (cmd == "crossfader" && m_mixer) m_mixer->setCrossfader(std::clamp(v, -1.0, 1.0));
    else if (cmd == "master" && m_mixer) m_mixer->setMasterVolume(std::clamp(v, 0.0, 1.0));
    else if (cmd == "automix" && m_automix) m_automix->toggle();
    else if (cmd == "mixnow" && m_automix) m_automix->mixNow();
    else if (cmd == "skip" && m_automix) m_automix->skipNext();
    else if (cmd == "rec" && m_recorder) m_recorder->toggle();
    else if (cmd == "samplerdown" && m_sampler && v >= 0 && v < 8) m_sampler->press(int(v));
    else if (cmd == "samplerup" && m_sampler && v >= 0 && v < 8) m_sampler->release(int(v));
    else return tr("Orden desconocida: %1").arg(cmd);
    return {};
}

} // namespace jx
