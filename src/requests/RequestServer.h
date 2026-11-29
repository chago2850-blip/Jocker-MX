// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <functional>

class QTcpServer;
class QTcpSocket;

namespace jx {

// Pide-MX: el público escanea un QR, busca en la biblioteca del DJ desde el celular y pide canciones.
// Servidor HTTP pequeño en la red local (hilo principal; las peticiones son pocas y ligeras):
//   /              página para el celular (buscar, pedir, votar, ver la lista)
//   /api/status    nombre, si acepta peticiones, qué suena
//   /api/search?q= pistas de la biblioteca (sin rutas: sólo un número)
//   /api/queue     peticiones pendientes y aceptadas, con votos
//   POST /api/request  {"track": id} o {"text": "canción y artista"}, más "name" y "message"
//   POST /api/vote     {"id": n}
// Cada invitado se identifica con un código aleatorio que guarda su navegador (cabecera X-Guest); si falta, su IP.
class RequestServer : public QObject {
    Q_OBJECT
public:
    struct Track {
        qint64 id = 0;
        QString path, title, artist;
        double duration = 0, bpm = 0;
    };
    enum class Status { Pending, Accepted, Played, Rejected };
    struct Request {
        int id = 0;
        qint64 trackId = 0;       // 0 = texto libre (no está en la biblioteca)
        QString path, title, artist, guestName, message, guest;
        qint64 time = 0;          // ms
        QSet<QString> voters;     // incluye a quien la pidió
        Status status = Status::Pending;
        int votes() const { return int(voters.size()); }
    };
    struct Config {
        int port = 8090;                 // 0 = el que el sistema dé libre
        QString name = QStringLiteral("Pide tu canción");
        int maxPending = 3;              // peticiones pendientes por invitado
        int cooldownSec = 30;            // espera entre peticiones del mismo invitado
        bool allowText = true;           // pedir canciones que no están en la biblioteca
    };
    using SearchFn = std::function<QList<Track>(const QString& query, int limit)>;

    RequestServer();
    ~RequestServer() override;

    bool start(const Config& cfg, QString* error);
    void stop();
    bool running() const;
    int port() const;
    const Config& config() const { return m_cfg; }
    void setConfig(const Config& cfg);   // en caliente (el puerto sólo al reiniciar)

    void setSearch(SearchFn fn) { m_search = std::move(fn); }
    void setOpen(bool open);              // pausar/reanudar peticiones sin apagar el servidor
    bool isOpen() const { return m_open; }
    void setNowPlaying(const QString& t) { m_now = t; }
    void setClock(std::function<qint64()> fn) { m_clock = std::move(fn); }   // pruebas

    // Lado del DJ
    QList<Request> requests() const;      // pendientes primero (más votos, luego más antiguas), después aceptadas
    const Request* find(int id) const;
    bool setStatus(int id, Status s);
    int markPlayed(const QString& path);  // aceptadas o pendientes con esa ruta → tocadas; devuelve cuántas
    void clearFinished();                 // quita tocadas y rechazadas
    void clearAll();
    int pendingCount() const;

    // Lógica sin red (también la usa el HTTP); devuelve "" si salió bien o el motivo
    QString submit(const QString& guest, qint64 trackId, const QString& text, const QString& name, const QString& message, int* outId = nullptr);
    QString vote(const QString& guest, int id);

    static QByteArray pageHtml(const QString& name);

signals:
    void requestsChanged();
    void newRequest(int id);

private:
    void accept();
    void onRead(QTcpSocket* s);
    QByteArray handle(const QByteArray& method, const QByteArray& target, const QHash<QByteArray, QByteArray>& headers,
                      const QByteArray& body, const QString& peer);
    qint64 now() const;
    int queuePosition(int id) const;

    Config m_cfg;
    QTcpServer* m_server = nullptr;
    QHash<QTcpSocket*, QByteArray> m_buf;
    SearchFn m_search;
    std::function<qint64()> m_clock;
    QHash<qint64, Track> m_known;          // pistas que el público ha visto en búsquedas
    QList<Request> m_reqs;
    QHash<QString, qint64> m_lastSubmit;   // invitado → hora de su última petición
    int m_nextId = 1;
    bool m_open = true;
    QString m_now;
};

} // namespace jx
