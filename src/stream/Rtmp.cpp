// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Rtmp.h"

#include <QElapsedTimer>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QUrl>
#include <algorithm>
#include <functional>

namespace jx {

RtmpUrl RtmpUrl::parse(const QString& serverIn, const QString& keyIn, QString* error) {
    RtmpUrl u;
    const QString server = serverIn.trimmed();
    QString key = keyIn.trimmed();
    const QUrl url(server);
    const QString scheme = url.scheme().toLower();
    if (!url.isValid() || (scheme != QLatin1String("rtmp") && scheme != QLatin1String("rtmps")) || url.host().isEmpty()) {
        if (error) *error = QStringLiteral("La dirección debe empezar con rtmp:// o rtmps://");
        return {};
    }
    u.tls = scheme == QLatin1String("rtmps");
    u.host = url.host();
    u.port = url.port(u.tls ? 443 : 1935);
    QString path = url.path(QUrl::FullyEncoded);
    if (url.hasQuery()) path += QLatin1Char('?') + url.query(QUrl::FullyEncoded);
    while (path.startsWith(QLatin1Char('/'))) path.remove(0, 1);
    while (path.endsWith(QLatin1Char('/'))) path.chop(1);
    if (key.isEmpty()) {                       // rtmp://servidor/app/clave
        const int cut = path.lastIndexOf(QLatin1Char('/'));
        if (cut <= 0) { if (error) *error = QStringLiteral("Falta la clave de transmisión"); return {}; }
        key = path.mid(cut + 1);
        path = path.left(cut);
    }
    if (path.isEmpty()) { if (error) *error = QStringLiteral("Falta la aplicación en la dirección (p. ej. /live2)"); return {}; }
    u.app = path;
    u.stream = key;
    const bool defaultPort = (u.tls && u.port == 443) || (!u.tls && u.port == 1935);
    u.tcUrl = scheme + QStringLiteral("://") + u.host + (defaultPort ? QString() : QStringLiteral(":%1").arg(u.port)) + QLatin1Char('/') + u.app;
    return u;
}

// ------------------------------------------------------------------ envío
static void be(QByteArray& o, uint32_t v, int bytes) { for (int i = bytes - 1; i >= 0; --i) o.append(char((v >> (i * 8)) & 0xff)); }

void RtmpSession::sendMessage(int csid, int type, uint32_t ts, uint32_t msid, const QByteArray& payload) {
    QByteArray o;
    o.reserve(payload.size() + 32 + payload.size() / m_outChunk);
    const bool ext = ts >= 0xffffff;
    o.append(char(csid & 0x3f));                         // fmt 0
    be(o, ext ? 0xffffff : ts, 3);
    be(o, uint32_t(payload.size()), 3);
    o.append(char(type));
    for (int i = 0; i < 4; ++i) o.append(char((msid >> (i * 8)) & 0xff));   // id de flujo: little endian
    if (ext) be(o, ts, 4);
    int pos = 0;
    while (pos < payload.size()) {
        if (pos > 0) {
            o.append(char(0xc0 | (csid & 0x3f)));          // fmt 3: continuación
            if (ext) be(o, ts, 4);
        }
        const int n = std::min(m_outChunk, int(payload.size() - pos));
        o.append(payload.constData() + pos, n);
        pos += n;
    }
    m_sock->write(o);
}

void RtmpSession::sendCommand(const QString& name, double tx, const QVariantList& args, uint32_t msid, const amf0::Object* obj) {
    QByteArray b;
    amf0::writeString(b, name);
    amf0::writeNumber(b, tx);
    if (obj) amf0::writeObject(b, *obj);
    for (const QVariant& a : args) amf0::writeValue(b, a);
    sendMessage(msid ? 4 : 3, 20, 0, msid, b);
}

bool RtmpSession::flush() { return m_sock->flush() || m_sock->bytesToWrite() == 0; }
qint64 RtmpSession::pendingBytes() const { return m_sock->bytesToWrite(); }

// ------------------------------------------------------------------ recepción
bool RtmpSession::readSome(int timeoutMs) {
    if (m_sock->bytesAvailable() == 0 && !m_sock->waitForReadyRead(timeoutMs)) return false;
    const QByteArray d = m_sock->readAll();
    m_received += uint64_t(d.size());
    m_in.append(d);
    return true;
}

bool RtmpSession::parseChunks() {
    for (;;) {
        if (m_in.isEmpty()) return true;
        const uint8_t b0 = uint8_t(m_in[0]);
        const int fmt = b0 >> 6;
        int csid = b0 & 0x3f, pos = 1;
        if (csid == 0) { if (m_in.size() < 2) return true; csid = 64 + uint8_t(m_in[1]); pos = 2; }
        else if (csid == 1) { if (m_in.size() < 3) return true; csid = 64 + uint8_t(m_in[1]) + 256 * uint8_t(m_in[2]); pos = 3; }
        static const int hlen[4] = {11, 7, 3, 0};
        if (m_in.size() < pos + hlen[fmt]) return true;
        InState st = m_states.value(csid);
        auto rd = [&](int p, int n) { uint32_t v = 0; for (int i = 0; i < n; ++i) v = v << 8 | uint8_t(m_in[p + i]); return v; };
        uint32_t tsField = st.ext ? 0xffffff : 0;
        if (fmt <= 2) tsField = rd(pos, 3);
        if (fmt <= 1) { st.len = rd(pos + 3, 3); st.type = uint8_t(m_in[pos + 6]); }
        if (fmt == 0) st.msid = uint32_t(uint8_t(m_in[pos + 7])) | uint32_t(uint8_t(m_in[pos + 8])) << 8 | uint32_t(uint8_t(m_in[pos + 9])) << 16 | uint32_t(uint8_t(m_in[pos + 10])) << 24;
        pos += hlen[fmt];
        const bool ext = tsField == 0xffffff;
        uint32_t extTs = 0;
        if (ext) { if (m_in.size() < pos + 4) return true; extTs = rd(pos, 4); pos += 4; }
        const bool starting = st.buf.isEmpty();
        if (fmt <= 2) {
            const uint32_t t = ext ? extTs : tsField;
            if (fmt == 0) st.ts = t; else { st.delta = t; if (starting) st.ts += t; }
            st.ext = ext;
        } else if (starting) {
            st.ts += st.delta;
        }
        const int need = int(st.len) - st.buf.size();
        const int n = std::min(need, m_inChunk);
        if (m_in.size() < pos + n) return true;
        st.buf.append(m_in.constData() + pos, n);
        m_in.remove(0, pos + n);
        if (st.buf.size() >= int(st.len)) {
            const QByteArray body = st.buf;
            st.buf.clear();
            m_states.insert(csid, st);
            handleMessage(st.type, st.msid, body);
        } else {
            m_states.insert(csid, st);
        }
    }
}

void RtmpSession::handleMessage(uint8_t type, uint32_t, const QByteArray& body) {
    auto u32 = [&](int p) { uint32_t v = 0; for (int i = 0; i < 4 && p + i < body.size(); ++i) v = v << 8 | uint8_t(body[p + i]); return v; };
    switch (type) {
    case 1: m_inChunk = int(std::clamp<uint32_t>(u32(0) & 0x7fffffff, 1, 0xffffff)); break;
    case 4:                                          // control de usuario
        if (body.size() >= 6 && uint8_t(body[1]) == 6) {   // ping → pong
            QByteArray p;
            be(p, 7, 2);
            p.append(body.mid(2, 4));
            sendMessage(2, 4, 0, 0, p);
        }
        break;
    case 5: m_window = std::max<uint32_t>(u32(0), 1); break;
    case 20: case 17: {
        bool ok = false;
        const QVariantList v = amf0::readAll(type == 17 ? body.mid(1) : body, &ok);
        if (v.size() >= 2) {
            Command c{v[0].toString(), v[1].toDouble(), v.mid(2)};
            if (c.name == QLatin1String("onStatus")) {
                const QString code = describe(c.args);
                if (code.contains(QLatin1String("Failed")) || code.contains(QLatin1String("BadName")) || code.contains(QLatin1String("Rejected"))
                    || code.contains(QLatin1String("Error")))
                    m_fatal = code;
            }
            m_commands.push_back(std::move(c));
            while (m_commands.size() > 64) m_commands.pop_front();
        }
        break;
    }
    default: break;
    }
    if (m_received - m_lastAck >= m_window / 2) {    // acuse de recibo
        QByteArray a;
        be(a, uint32_t(m_received & 0xffffffff), 4);
        sendMessage(2, 3, 0, 0, a);
        m_lastAck = m_received;
    }
}

QString RtmpSession::describe(const QVariantList& args) {
    for (const QVariant& a : args) {
        const QVariantMap m = a.toMap();
        if (m.contains(QStringLiteral("code"))) {
            const QString d = m.value(QStringLiteral("description")).toString();
            return m.value(QStringLiteral("code")).toString() + (d.isEmpty() ? QString() : QStringLiteral(": ") + d);
        }
    }
    return {};
}

bool RtmpSession::waitCommand(const std::function<bool(const Command&)>& match, int timeoutMs, Command* out, QString* error) {
    QElapsedTimer t;
    t.start();
    for (;;) {
        for (auto it = m_commands.begin(); it != m_commands.end(); ++it) {
            if (match(*it)) { if (out) *out = *it; m_commands.erase(it); return true; }
        }
        if (!m_fatal.isEmpty()) { if (error) *error = m_fatal; return false; }
        const int left = timeoutMs - int(t.elapsed());
        if (left <= 0) { if (error) *error = QStringLiteral("El servidor no respondió a tiempo"); return false; }
        if (!readSome(std::min(left, 200))) {
            if (m_sock->state() != QAbstractSocket::ConnectedState) { if (error) *error = QStringLiteral("El servidor cerró la conexión"); return false; }
            continue;
        }
        parseChunks();
    }
}

// ------------------------------------------------------------------ protocolo
bool RtmpSession::handshake(int timeoutMs, QString* error) {
    QByteArray c01;
    c01.append(char(3));                                   // versión RTMP
    c01.append(QByteArray(8, 0));                          // tiempo + ceros
    for (int i = 0; i < 1528; ++i) c01.append(char(QRandomGenerator::global()->bounded(256)));
    m_sock->write(c01);
    m_sock->waitForBytesWritten(timeoutMs);
    QElapsedTimer t;
    t.start();
    while (m_in.size() < 1 + 1536 * 2) {
        const int left = timeoutMs - int(t.elapsed());
        if (left <= 0 || (!readSome(left) && m_sock->state() != QAbstractSocket::ConnectedState)) {
            if (error) *error = m_sock->state() == QAbstractSocket::ConnectedState ? QStringLiteral("El servidor no respondió al saludo RTMP")
                                                                                  : QStringLiteral("El servidor cerró la conexión en el saludo RTMP");
            return false;
        }
    }
    if (uint8_t(m_in[0]) != 3) { if (error) *error = QStringLiteral("El servidor no habla RTMP"); return false; }
    m_sock->write(m_in.mid(1, 1536));                      // C2 = S1
    m_in.remove(0, 1 + 1536 * 2);
    m_received = 0;
    return m_sock->waitForBytesWritten(timeoutMs) || m_sock->bytesToWrite() == 0;
}

bool RtmpSession::connectApp(const RtmpUrl& url, int timeoutMs, QString* error) {
    QByteArray cs;
    be(cs, 4096, 4);
    sendMessage(2, 1, 0, 0, cs);                           // tamaño de bloque de salida
    m_outChunk = 4096;
    const amf0::Object obj = {
        {QStringLiteral("app"), url.app},
        {QStringLiteral("type"), QStringLiteral("nonprivate")},
        {QStringLiteral("flashVer"), QStringLiteral("FMLE/3.0 (compatible; Jocker-MX)")},
        {QStringLiteral("swfUrl"), url.tcUrl},
        {QStringLiteral("tcUrl"), url.tcUrl},
    };
    sendCommand(QStringLiteral("connect"), 1, {}, 0, &obj);
    m_sock->flush();
    Command c;
    if (!waitCommand([](const Command& k) { return k.tx == 1 && (k.name == QLatin1String("_result") || k.name == QLatin1String("_error")); }, timeoutMs, &c, error))
        return false;
    if (c.name == QLatin1String("_error")) {
        if (error) *error = QStringLiteral("El servidor rechazó la conexión (%1)").arg(describe(c.args));
        return false;
    }
    QByteArray win;
    be(win, 2500000, 4);
    sendMessage(2, 5, 0, 0, win);
    return true;
}

bool RtmpSession::publish(const QString& stream, int timeoutMs, QString* error) {
    sendCommand(QStringLiteral("releaseStream"), 2, {QVariant(), stream});
    sendCommand(QStringLiteral("FCPublish"), 3, {QVariant(), stream});
    sendCommand(QStringLiteral("createStream"), 4, {QVariant()});
    m_sock->flush();
    Command c;
    if (!waitCommand([](const Command& k) { return k.tx == 4 && (k.name == QLatin1String("_result") || k.name == QLatin1String("_error")); }, timeoutMs, &c, error))
        return false;
    if (c.name == QLatin1String("_error") || c.args.size() < 2) {
        if (error) *error = QStringLiteral("El servidor no abrió el flujo");
        return false;
    }
    m_streamId = uint32_t(c.args.value(1).toDouble());
    sendCommand(QStringLiteral("publish"), 5, {QVariant(), stream, QStringLiteral("live")}, m_streamId);
    m_sock->flush();
    if (!waitCommand([](const Command& k) {
            return k.name == QLatin1String("onStatus") && describe(k.args).startsWith(QLatin1String("NetStream.Publish.Start"));
        }, timeoutMs, nullptr, error)) {
        if (error && error->startsWith(QLatin1String("NetStream.Publish.BadName")))
            *error = QStringLiteral("Clave de transmisión rechazada o ya en uso (%1)").arg(*error);
        return false;
    }
    return true;
}

void RtmpSession::unpublish(const QString& stream) {
    sendCommand(QStringLiteral("FCUnpublish"), 6, {QVariant(), stream});
    if (m_streamId) sendCommand(QStringLiteral("deleteStream"), 7, {QVariant(), double(m_streamId)});
    m_sock->flush();
}

void RtmpSession::sendMetadata(const amf0::Object& props) {
    QByteArray b;
    amf0::writeString(b, QStringLiteral("@setDataFrame"));
    amf0::writeString(b, QStringLiteral("onMetaData"));
    amf0::writeEcmaArray(b, props);
    sendMessage(4, 18, 0, m_streamId, b);
}

bool RtmpSession::poll(QString* error) {
    if (m_sock->bytesAvailable() > 0 || m_sock->waitForReadyRead(0)) {
        const QByteArray d = m_sock->readAll();
        m_received += uint64_t(d.size());
        m_in.append(d);
        parseChunks();
    }
    if (!m_fatal.isEmpty()) { if (error) *error = m_fatal; return false; }
    if (m_sock->state() != QAbstractSocket::ConnectedState) {
        if (error) *error = QStringLiteral("Se perdió la conexión con el servidor");
        return false;
    }
    return true;
}

} // namespace jx
