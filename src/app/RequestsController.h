// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "requests/RequestServer.h"

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace jx {

class AutomixController;
class DeckController;
class LibraryModel;
class Mixer;

// Pide-MX para la interfaz: encender/apagar, QR, ajustes y la lista de peticiones con sus acciones.
class RequestsController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(bool running READ running NOTIFY statusChanged)
    Q_PROPERTY(int port READ port WRITE setPort NOTIFY configChanged)
    Q_PROPERTY(QString name READ name WRITE setName NOTIFY configChanged)
    Q_PROPERTY(bool open READ open WRITE setOpen NOTIFY configChanged)              // aceptar peticiones nuevas
    Q_PROPERTY(bool allowText READ allowText WRITE setAllowText NOTIFY configChanged)
    Q_PROPERTY(int maxPending READ maxPending WRITE setMaxPending NOTIFY configChanged)
    Q_PROPERTY(bool autoQueue READ autoQueue WRITE setAutoQueue NOTIFY configChanged)  // aceptar y mandar al Automix sin preguntar
    Q_PROPERTY(QString url READ url NOTIFY statusChanged)
    Q_PROPERTY(QStringList urls READ urls NOTIFY statusChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY statusChanged)
    Q_PROPERTY(QVariantList requests READ requests NOTIFY requestsChanged)
    Q_PROPERTY(int pendingCount READ pendingCount NOTIFY requestsChanged)
    Q_PROPERTY(QString lastText READ lastText NOTIFY newRequest)
public:
    RequestsController(LibraryModel* library, AutomixController* automix, DeckController* a, DeckController* b, Mixer* mixer,
                       QObject* parent = nullptr);

    bool running() const { return m_server.running(); }
    int port() const { return m_cfg.port; }
    void setPort(int p);
    QString name() const { return m_cfg.name; }
    void setName(const QString& n);
    bool open() const { return m_server.isOpen(); }
    void setOpen(bool o);
    bool allowText() const { return m_cfg.allowText; }
    void setAllowText(bool v);
    int maxPending() const { return m_cfg.maxPending; }
    void setMaxPending(int n);
    bool autoQueue() const { return m_autoQueue; }
    void setAutoQueue(bool v);
    QString url() const;
    QStringList urls() const;
    QString errorText() const { return m_error; }
    QVariantList requests() const;
    int pendingCount() const { return m_server.pendingCount(); }
    QString lastText() const { return m_last; }

    Q_INVOKABLE bool start();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void toggle() { running() ? stop() : (void)start(); }
    // where: 0 siguiente en el Automix, 1 al final del Automix, 2 deck A, 3 deck B, 4 sólo marcar como aceptada
    Q_INVOKABLE void accept(int id, int where);
    Q_INVOKABLE void reject(int id);
    Q_INVOKABLE void markPlayed(int id);
    Q_INVOKABLE void clearFinished() { m_server.clearFinished(); }
    Q_INVOKABLE void clearAll() { m_server.clearAll(); }

    RequestServer& server() { return m_server; }

signals:
    void configChanged();
    void statusChanged();
    void requestsChanged();
    void newRequest();

private:
    void save();
    void tick();

    LibraryModel* m_library;
    AutomixController* m_automix;
    DeckController* m_a;
    DeckController* m_b;
    Mixer* m_mixer;
    RequestServer m_server;
    RequestServer::Config m_cfg;
    bool m_autoQueue = false;
    QTimer m_timer;
    QString m_error, m_last;
};

} // namespace jx
