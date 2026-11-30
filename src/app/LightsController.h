// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QList>
#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

class QTcpSocket;
class QUdpSocket;

namespace jx {

class DeckController;

namespace os2l {
// Mensaje OS2L de beat: {"evt":"beat","change":…,"pos":…,"bpm":…,"strength":…}
QByteArray beatMessage(bool change, qint64 pos, double bpm, double strength);
QByteArray buttonMessage(const QString& name, bool on);
}

namespace artnet {
constexpr int kPort = 6454;
// Paquete ArtDmx (Art-Net 4): universo de 15 bits (red/subred/universo) y 2..512 canales
QByteArray dmxPacket(int universe, quint8 sequence, const QByteArray& channels);
}

// Show de luces sencillo para focos RGB baratos: cada foco ocupa 3 canales (R G B) o 4 (dimmer R G B).
struct LightShow {
    int fixtures = 4, channelsPer = 3, start = 1;    // dirección DMX del primer foco (1..512)
    int mode = 0;                                     // 0 pulso con el beat, 1 persecución, 2 color por compás, 3 fijo
    double brightness = 1.0;
    bool blackout = false;
    QByteArray frame(qint64 beat, double phase, double level) const;   // 512 canales
};

// Luces al ritmo de la música, desde el deck que más suena:
//  · OS2L: le pasa beats y BPM a programas de iluminación (Daslight/Sunlite, ONYX, Lightjockey…) por la red.
//  · DMX por Art-Net: maneja directamente focos RGB con un nodo Art-Net (o una consola que lo reciba).
class LightsController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(bool os2lEnabled READ os2lEnabled WRITE setOs2lEnabled NOTIFY changed)
    Q_PROPERTY(QString os2lHost READ os2lHost WRITE setOs2lHost NOTIFY changed)
    Q_PROPERTY(int os2lPort READ os2lPort WRITE setOs2lPort NOTIFY changed)
    Q_PROPERTY(bool os2lConnected READ os2lConnected NOTIFY changed)
    Q_PROPERTY(bool dmxEnabled READ dmxEnabled WRITE setDmxEnabled NOTIFY changed)
    Q_PROPERTY(QString dmxTarget READ dmxTarget WRITE setDmxTarget NOTIFY changed)   // IP del nodo o difusión
    Q_PROPERTY(int dmxUniverse READ dmxUniverse WRITE setDmxUniverse NOTIFY changed)
    Q_PROPERTY(int dmxStart READ dmxStart WRITE setDmxStart NOTIFY changed)
    Q_PROPERTY(int dmxFixtures READ dmxFixtures WRITE setDmxFixtures NOTIFY changed)
    Q_PROPERTY(int dmxChannels READ dmxChannels WRITE setDmxChannels NOTIFY changed)
    Q_PROPERTY(int dmxMode READ dmxMode WRITE setDmxMode NOTIFY changed)
    Q_PROPERTY(double brightness READ brightness WRITE setBrightness NOTIFY changed)
    Q_PROPERTY(bool blackout READ blackout WRITE setBlackout NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(int beatsSent READ beatsSent NOTIFY beat)
public:
    LightsController(QList<DeckController*> decks, QObject* parent = nullptr);
    ~LightsController() override;

    bool os2lEnabled() const { return m_os2l; }
    void setOs2lEnabled(bool on);
    QString os2lHost() const { return m_host; }
    void setOs2lHost(const QString& h);
    int os2lPort() const { return m_port; }
    void setOs2lPort(int p);
    bool os2lConnected() const;
    bool dmxEnabled() const { return m_dmx; }
    void setDmxEnabled(bool on);
    QString dmxTarget() const { return m_target; }
    void setDmxTarget(const QString& t);
    int dmxUniverse() const { return m_universe; }
    void setDmxUniverse(int u);
    int dmxStart() const { return m_show.start; }
    void setDmxStart(int s);
    int dmxFixtures() const { return m_show.fixtures; }
    void setDmxFixtures(int n);
    int dmxChannels() const { return m_show.channelsPer; }
    void setDmxChannels(int c);
    int dmxMode() const { return m_show.mode; }
    void setDmxMode(int m);
    double brightness() const { return m_show.brightness; }
    void setBrightness(double b);
    bool blackout() const { return m_show.blackout; }
    void setBlackout(bool b);
    QString status() const;
    int beatsSent() const { return m_beats; }

    Q_INVOKABLE void sendButton(const QString& name, bool on);   // botón OS2L (escena del programa de luces)
    void tick();                                                 // ~40 Hz mientras algo está activo

signals:
    void changed();
    void beat();

private:
    DeckController* leader() const;
    void save();
    void reconnect();
    void updateTimer();

    QList<DeckController*> m_decks;
    QTimer m_timer, m_retry;
    QTcpSocket* m_tcp = nullptr;
    QUdpSocket* m_udp = nullptr;
    bool m_os2l = false, m_dmx = false;
    QString m_host = QStringLiteral("127.0.0.1"), m_target = QStringLiteral("255.255.255.255");
    int m_port = 8000, m_universe = 0;
    LightShow m_show;
    DeckController* m_lastLeader = nullptr;
    qint64 m_lastBeat = -1000000;
    int m_beats = 0;
    quint8 m_seq = 0;
    QElapsedTimer m_dmxClock;
};

} // namespace jx
