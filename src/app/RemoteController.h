// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "remote/RemoteServer.h"

#include <QObject>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

namespace jx {

class AutomixController;
class DeckController;
class Mixer;
class RecordingController;
class SamplerController;

// Control remoto web para la interfaz: encender/apagar, PIN, QR y el puente entre la página y la app.
class RemoteController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(bool running READ running NOTIFY statusChanged)
    Q_PROPERTY(int port READ port WRITE setPort NOTIFY statusChanged)
    Q_PROPERTY(QString pin READ pin NOTIFY statusChanged)
    Q_PROPERTY(QString url READ url NOTIFY statusChanged)            // con el PIN (para el QR)
    Q_PROPERTY(QStringList urls READ urls NOTIFY statusChanged)      // sin el PIN (para escribirla a mano)
    Q_PROPERTY(int clients READ clients NOTIFY clientsChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY statusChanged)
    Q_PROPERTY(bool autoStart READ autoStart WRITE setAutoStart NOTIFY statusChanged)
    Q_PROPERTY(QString lastCommand READ lastCommand NOTIFY clientsChanged)
public:
    RemoteController(QList<DeckController*> decks, Mixer* mixer, AutomixController* automix, SamplerController* sampler,
                     RecordingController* recorder, QObject* parent = nullptr);

    bool running() const { return m_server.running(); }
    int port() const { return m_port; }
    void setPort(int p);
    QString pin() const { return m_server.pin(); }
    QString url() const;
    QStringList urls() const;
    int clients() const { return m_server.clients(); }
    QString errorText() const { return m_error; }
    bool autoStart() const { return m_autoStart; }
    void setAutoStart(bool on);
    QString lastCommand() const { return m_last; }

    Q_INVOKABLE bool start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void toggle() { running() ? stop() : (void)start(); }
    Q_INVOKABLE void newPin();

    // Sin red (pruebas y servidor)
    QJsonObject state() const;
    QString command(const QJsonObject& c);
    RemoteServer& server() { return m_server; }

signals:
    void statusChanged();
    void clientsChanged();

private:
    QList<DeckController*> m_decks;
    Mixer* m_mixer;
    AutomixController* m_automix;
    SamplerController* m_sampler;
    RecordingController* m_recorder;
    RemoteServer m_server;
    int m_port = 8092;
    bool m_autoStart = false;
    QString m_error, m_last;
};

} // namespace jx
