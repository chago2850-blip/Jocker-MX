// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "Amf0.h"

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QVariantList>
#include <cstdint>
#include <deque>
#include <functional>

class QTcpSocket;

namespace jx {

// Dirección RTMP: rtmp://servidor[:puerto]/app  +  clave de transmisión.
struct RtmpUrl {
    bool tls = false;           // rtmps://
    QString host;
    int port = 1935;
    QString app;                // p. ej. «live2» (YouTube), «rtmp» (Facebook), «app» (Twitch)
    QString tcUrl;              // rtmp://servidor[:puerto]/app
    QString stream;             // la clave
    // Si key está vacía, el último tramo de la dirección se toma como clave.
    static RtmpUrl parse(const QString& server, const QString& key, QString* error);
};

// Sesión RTMP de publicación, con llamadas bloqueantes (vive en el hilo de transmisión).
// El socket ya está conectado (y con TLS, si es rtmps). Mensajes con cabecera completa (tipo 0).
class RtmpSession {
public:
    explicit RtmpSession(QTcpSocket* socket) : m_sock(socket) {}

    bool handshake(int timeoutMs, QString* error);
    bool connectApp(const RtmpUrl& url, int timeoutMs, QString* error);
    bool publish(const QString& stream, int timeoutMs, QString* error);   // createStream + publish
    void unpublish(const QString& stream);

    void sendMetadata(const amf0::Object& props);                        // @setDataFrame onMetaData
    void sendAudio(uint32_t tsMs, const QByteArray& flvPayload) { sendMessage(4, 8, tsMs, m_streamId, flvPayload); }
    void sendVideo(uint32_t tsMs, const QByteArray& flvPayload) { sendMessage(6, 9, tsMs, m_streamId, flvPayload); }

    // Atiende lo que llegue sin bloquear (acuses, ping, avisos). false si el servidor cortó o mandó un error.
    bool poll(QString* error);
    qint64 pendingBytes() const;          // por enviar en el socket
    bool flush();

    int outChunkSize() const { return m_outChunk; }
    int streamId() const { return m_streamId; }

private:
    struct Command { QString name; double tx = 0; QVariantList args; };
    struct InState { uint32_t ts = 0, len = 0, msid = 0, delta = 0; uint8_t type = 0; QByteArray buf; bool ext = false; };

    void sendMessage(int csid, int type, uint32_t ts, uint32_t msid, const QByteArray& payload);
    void sendCommand(const QString& name, double tx, const QVariantList& args, uint32_t msid = 0, const amf0::Object* obj = nullptr);
    bool readSome(int timeoutMs);
    bool parseChunks();
    void handleMessage(uint8_t type, uint32_t msid, const QByteArray& body);
    bool waitCommand(const std::function<bool(const Command&)>& match, int timeoutMs, Command* out, QString* error);
    static QString describe(const QVariantList& args);

    QTcpSocket* m_sock;
    QByteArray m_in;
    QHash<int, InState> m_states;
    std::deque<Command> m_commands;
    int m_inChunk = 128, m_outChunk = 128;
    uint32_t m_window = 2500000;
    uint64_t m_received = 0, m_lastAck = 0;
    uint32_t m_streamId = 0;
    QString m_fatal;
};

} // namespace jx
