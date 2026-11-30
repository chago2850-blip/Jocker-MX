// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <functional>

class QTcpServer;
class QTcpSocket;

namespace jx {

// Control remoto desde el celular o la tableta (red local, sin internet ni app que instalar):
//   /                 página de control (decks, mezclador, Automix, sampler)
//   GET  /api/state   estado (qué suena, play, BPM, volúmenes, crossfader, Automix…)
//   POST /api/cmd     {"cmd": "play", "deck": 0, "value": 0.5}
// Todo lo que no sea la página pide el PIN (cabecera X-Pin). El QR lleva el PIN, así que basta con escanearlo.
// Tras 5 PIN equivocados, esa IP espera un minuto.
class RemoteServer : public QObject {
    Q_OBJECT
public:
    using StateFn = std::function<QJsonObject()>;
    using CommandFn = std::function<QString(const QJsonObject& cmd)>;   // "" si salió bien, o el motivo

    RemoteServer();
    ~RemoteServer() override;

    bool start(int port, QString* error);
    void stop();
    bool running() const;
    int port() const;

    void setPin(const QString& pin) { m_pin = pin; }
    QString pin() const { return m_pin; }
    void setState(StateFn fn) { m_state = std::move(fn); }
    void setCommand(CommandFn fn) { m_command = std::move(fn); }
    void setClock(std::function<qint64()> fn) { m_clock = std::move(fn); }   // pruebas
    int clients() const;                    // controles que pidieron el estado en los últimos 10 s

    // Lógica sin red (también la usa el HTTP)
    QByteArray handle(const QByteArray& method, const QByteArray& target, const QHash<QByteArray, QByteArray>& headers,
                      const QByteArray& body, const QString& peer);
    static QByteArray pageHtml();
    static QString randomPin();

signals:
    void commandReceived(const QString& cmd);
    void clientsChanged();

private:
    void accept();
    void onRead(QTcpSocket* s);
    qint64 now() const;

    QTcpServer* m_server = nullptr;
    QHash<QTcpSocket*, QByteArray> m_buf;
    QString m_pin;
    StateFn m_state;
    CommandFn m_command;
    std::function<qint64()> m_clock;
    QHash<QString, QList<qint64>> m_failures;   // IP → horas de PIN equivocados
    QHash<QString, qint64> m_seen;              // IP → última vez que pidió el estado
};

} // namespace jx
