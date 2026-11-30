// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "LightsController.h"

#include "DeckController.h"

#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTcpSocket>
#include <QUdpSocket>
#include <cmath>

namespace jx {

QByteArray os2l::beatMessage(bool change, qint64 pos, double bpm, double strength) {
    QJsonObject o{{"evt", "beat"}, {"change", change}, {"pos", pos}, {"bpm", std::round(bpm * 100) / 100},
                  {"strength", std::round(std::clamp(strength, 0.0, 1.0) * 100) / 100}};
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

QByteArray os2l::buttonMessage(const QString& name, bool on) {
    QJsonObject o{{"evt", "btn"}, {"name", name}, {"state", on ? "on" : "off"}};
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

QByteArray artnet::dmxPacket(int universe, quint8 sequence, const QByteArray& channels) {
    int len = std::clamp(int(channels.size()), 2, 512);
    len += len & 1;                                   // longitud par
    QByteArray p("Art-Net\0", 8);
    p.append(char(0x00)); p.append(char(0x50));       // OpDmx (little endian)
    p.append(char(0)); p.append(char(14));            // versión del protocolo 14
    p.append(char(sequence));
    p.append(char(0));                                // físico
    p.append(char(universe & 0xFF));                  // SubUni (subred + universo)
    p.append(char((universe >> 8) & 0x7F));           // Net
    p.append(char(len >> 8)); p.append(char(len & 0xFF));
    QByteArray data = channels.left(len);
    data.append(QByteArray(len - data.size(), '\0'));
    return p + data;
}

QByteArray LightShow::frame(qint64 beatNo, double phase, double level) const {
    QByteArray out(512, '\0');
    if (blackout || fixtures <= 0) return out;
    // Paleta de colores vivos (cambia cada compás)
    static const int pal[][3] = {{255, 0, 60}, {0, 120, 255}, {255, 140, 0}, {0, 255, 120}, {170, 0, 255}, {255, 255, 255}};
    const int npal = int(sizeof(pal) / sizeof(pal[0]));
    const qint64 bar = beatNo >= 0 ? beatNo / 4 : 0;
    const double pulse = std::exp(-phase * 4.0);                       // destello al inicio de cada beat
    const double lvl = std::clamp(0.35 + level * 0.9, 0.0, 1.0);
    for (int f = 0; f < fixtures; ++f) {
        const int base = start - 1 + f * channelsPer;
        if (base < 0 || base + channelsPer > 512) break;
        int ci = int(bar % npal);
        double k = 1.0;
        switch (mode) {
        case 0: k = 0.15 + 0.85 * pulse; break;                        // pulso
        case 1: k = (beatNo >= 0 && f == int(((beatNo % fixtures) + fixtures) % fixtures)) ? 1.0 : 0.08; break;   // persecución
        case 2: ci = int((bar + f) % npal); k = 0.6 + 0.4 * pulse; break;   // color por compás (alternado)
        default: k = 1.0; break;                                         // fijo
        }
        k *= brightness * lvl;
        int o = base;
        if (channelsPer >= 4) out[o++] = char(255 * std::clamp(brightness, 0.0, 1.0));   // dimmer
        for (int c = 0; c < 3; ++c) out[o + c] = char(std::clamp(int(std::lround(pal[ci][c] * k)), 0, 255));
    }
    return out;
}

LightsController::LightsController(QList<DeckController*> decks, QObject* parent) : QObject(parent), m_decks(std::move(decks)) {
    QSettings s;
    m_host = s.value("lights/os2lHost", m_host).toString();
    m_port = s.value("lights/os2lPort", m_port).toInt();
    m_target = s.value("lights/dmxTarget", m_target).toString();
    m_universe = s.value("lights/dmxUniverse", 0).toInt();
    m_show.start = s.value("lights/dmxStart", 1).toInt();
    m_show.fixtures = s.value("lights/dmxFixtures", 4).toInt();
    m_show.channelsPer = s.value("lights/dmxChannels", 3).toInt();
    m_show.mode = s.value("lights/dmxMode", 0).toInt();
    m_show.brightness = s.value("lights/brightness", 1.0).toDouble();
    m_timer.setInterval(25);
    connect(&m_timer, &QTimer::timeout, this, &LightsController::tick);
    m_retry.setInterval(3000);
    connect(&m_retry, &QTimer::timeout, this, &LightsController::reconnect);
    if (s.value("lights/os2l", false).toBool()) setOs2lEnabled(true);
    if (s.value("lights/dmx", false).toBool()) setDmxEnabled(true);
}

LightsController::~LightsController() {
    if (m_udp && m_dmx) {   // dejar las luces apagadas al salir
        const QByteArray off(512, '\0');
        m_udp->writeDatagram(artnet::dmxPacket(m_universe, ++m_seq, off), QHostAddress(m_target), artnet::kPort);
    }
}

void LightsController::save() {
    QSettings s;
    s.setValue("lights/os2l", m_os2l);
    s.setValue("lights/os2lHost", m_host);
    s.setValue("lights/os2lPort", m_port);
    s.setValue("lights/dmx", m_dmx);
    s.setValue("lights/dmxTarget", m_target);
    s.setValue("lights/dmxUniverse", m_universe);
    s.setValue("lights/dmxStart", m_show.start);
    s.setValue("lights/dmxFixtures", m_show.fixtures);
    s.setValue("lights/dmxChannels", m_show.channelsPer);
    s.setValue("lights/dmxMode", m_show.mode);
    s.setValue("lights/brightness", m_show.brightness);
    emit changed();
}

bool LightsController::os2lConnected() const { return m_tcp && m_tcp->state() == QAbstractSocket::ConnectedState; }

void LightsController::reconnect() {
    if (!m_os2l) return;
    if (!m_tcp) {
        m_tcp = new QTcpSocket(this);
        connect(m_tcp, &QTcpSocket::stateChanged, this, [this]() { emit changed(); });
        connect(m_tcp, &QTcpSocket::readyRead, this, [this]() { m_tcp->readAll(); });   // avisos del programa de luces: no se usan
    }
    if (m_tcp->state() == QAbstractSocket::UnconnectedState) {
        m_tcp->connectToHost(m_host, quint16(m_port));
        m_tcp->setSocketOption(QAbstractSocket::LowDelayOption, 1);
    }
}

void LightsController::updateTimer() {
    if (m_os2l || m_dmx) m_timer.start(); else m_timer.stop();
}

void LightsController::setOs2lEnabled(bool on) {
    if (on == m_os2l) return;
    m_os2l = on;
    if (on) { reconnect(); m_retry.start(); }
    else { m_retry.stop(); if (m_tcp) m_tcp->abort(); }
    updateTimer();
    save();
}

void LightsController::setOs2lHost(const QString& h) {
    if (h.trimmed().isEmpty() || h.trimmed() == m_host) return;
    m_host = h.trimmed();
    if (m_tcp) m_tcp->abort();
    reconnect();
    save();
}

void LightsController::setOs2lPort(int p) {
    if (p <= 0 || p > 65535 || p == m_port) return;
    m_port = p;
    if (m_tcp) m_tcp->abort();
    reconnect();
    save();
}

void LightsController::setDmxEnabled(bool on) {
    if (on == m_dmx) return;
    if (!on && m_udp) {   // apagar las luces al desactivar
        m_udp->writeDatagram(artnet::dmxPacket(m_universe, ++m_seq, QByteArray(512, '\0')), QHostAddress(m_target), artnet::kPort);
    }
    m_dmx = on;
    if (on && !m_udp) m_udp = new QUdpSocket(this);
    m_dmxClock.start();
    updateTimer();
    save();
}

void LightsController::setDmxTarget(const QString& t) {
    if (QHostAddress(t.trimmed()).isNull() || t.trimmed() == m_target) return;
    m_target = t.trimmed();
    save();
}
void LightsController::setDmxUniverse(int u) { u = std::clamp(u, 0, 32767); if (u != m_universe) { m_universe = u; save(); } }
void LightsController::setDmxStart(int s) { s = std::clamp(s, 1, 512); if (s != m_show.start) { m_show.start = s; save(); } }
void LightsController::setDmxFixtures(int n) { n = std::clamp(n, 1, 128); if (n != m_show.fixtures) { m_show.fixtures = n; save(); } }
void LightsController::setDmxChannels(int c) { c = c >= 4 ? 4 : 3; if (c != m_show.channelsPer) { m_show.channelsPer = c; save(); } }
void LightsController::setDmxMode(int m) { m = std::clamp(m, 0, 3); if (m != m_show.mode) { m_show.mode = m; save(); } }
void LightsController::setBrightness(double b) { b = std::clamp(b, 0.0, 1.0); if (std::abs(b - m_show.brightness) > 1e-4) { m_show.brightness = b; save(); } }
void LightsController::setBlackout(bool b) { if (b != m_show.blackout) { m_show.blackout = b; emit changed(); tick(); } }

QString LightsController::status() const {
    QStringList parts;
    if (m_os2l) parts << (os2lConnected() ? QCoreApplication::translate("jx", "OS2L conectado a %1").arg(m_host)
                                          : QCoreApplication::translate("jx", "OS2L: buscando %1:%2…").arg(m_host).arg(m_port));
    if (m_dmx) parts << QCoreApplication::translate("jx", "Art-Net al universo %1 (%2)").arg(m_universe).arg(m_target);
    return parts.join(QStringLiteral(" · "));
}

void LightsController::sendButton(const QString& name, bool on) {
    if (os2lConnected()) m_tcp->write(os2l::buttonMessage(name, on));
}

DeckController* LightsController::leader() const {
    DeckController* best = nullptr;
    for (DeckController* d : m_decks) {
        if (!d->loaded() || !d->playing() || d->trackBpm() <= 0) continue;
        if (!best || d->volume() > best->volume()) best = d;
    }
    return best;
}

void LightsController::tick() {
    DeckController* L = leader();
    const qint64 b = L ? L->beatIndex() : -1;
    const double phase = L ? L->beatPhase() : 0.0;
    const double level = L ? L->level() : 0.0;
    if (L && (b != m_lastBeat || L != m_lastLeader)) {
        const bool change = L != m_lastLeader;
        if (m_os2l && os2lConnected()) m_tcp->write(os2l::beatMessage(change, b, L->localBpm(), std::clamp(level * 1.4, 0.0, 1.0)));
        m_lastBeat = b;
        m_lastLeader = L;
        ++m_beats;
        emit beat();
    }
    if (!L) m_lastLeader = nullptr;
    if (m_dmx && m_udp) {
        const QByteArray frame = L ? m_show.frame(b, phase, level) : m_show.frame(-1, 0.5, 0.0);
        m_udp->writeDatagram(artnet::dmxPacket(m_universe, ++m_seq ? m_seq : ++m_seq, frame), QHostAddress(m_target), artnet::kPort);
    }
}

} // namespace jx
