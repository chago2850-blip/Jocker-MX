// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "SrtSender.h"

#include <QCoreApplication>
#include <QHostAddress>
#include <QHostInfo>
#include <QUrl>
#include <QUrlQuery>
#include <cstring>
#include <mutex>

#ifdef JX_HAVE_SRT
#include <srt.h>
#endif

namespace jx {

namespace {
QString tr(const char* s) { return QCoreApplication::translate("jx", s); }
constexpr int kChunk = 1316;   // 7 paquetes TS: lo que cabe en un datagrama SRT típico
}

SrtUrl SrtUrl::parse(const QString& url, const QString& key, QString* error) {
    SrtUrl u;
    const QUrl q(url.trimmed());
    if (q.scheme().compare(QLatin1String("srt"), Qt::CaseInsensitive) != 0 || q.host().isEmpty() || q.port() <= 0) {
        if (error) *error = tr("Dirección SRT no válida (ejemplo: srt://servidor:9000?streamid=…)");
        return {};
    }
    u.host = q.host();
    u.port = q.port();
    const QUrlQuery qq(q);
    u.streamId = qq.queryItemValue(QStringLiteral("streamid"), QUrl::FullyDecoded);
    if (u.streamId.isEmpty()) u.streamId = key.trimmed();
    const int lat = qq.queryItemValue(QStringLiteral("latency")).toInt();
    if (lat > 0) u.latencyMs = std::clamp(lat > 10000 ? lat / 1000 : lat, 20, 8000);   // ms (o µs como en ffmpeg)
    u.passphrase = qq.queryItemValue(QStringLiteral("passphrase"), QUrl::FullyDecoded);
    return u;
}

bool SrtSender::available() {
#ifdef JX_HAVE_SRT
    return true;
#else
    return false;
#endif
}

SrtSender::~SrtSender() { close(); }

bool SrtSender::connect(const SrtUrl& url, int timeoutMs, QString* error) {
    close();
#ifdef JX_HAVE_SRT
    static std::once_flag once;
    std::call_once(once, []() { srt_startup(); });
    if (!url.passphrase.isEmpty()) {
        if (error) *error = tr("Esta versión envía SRT sin cifrado: quita «passphrase» de la dirección");
        return false;
    }
    QHostAddress addr(url.host);
    if (addr.isNull()) {
        const QHostInfo hi = QHostInfo::fromName(url.host);
        for (const QHostAddress& a : hi.addresses())
            if (a.protocol() == QAbstractSocket::IPv4Protocol) { addr = a; break; }
        if (addr.isNull() && !hi.addresses().isEmpty()) addr = hi.addresses().first();
    }
    if (addr.isNull()) {
        if (error) *error = tr("No se encontró el servidor %1").arg(url.host);
        return false;
    }
    sockaddr_storage ss{};
    int len = 0;
    if (addr.protocol() == QAbstractSocket::IPv6Protocol) {
        auto* s6 = reinterpret_cast<sockaddr_in6*>(&ss);
        s6->sin6_family = AF_INET6;
        s6->sin6_port = htons(quint16(url.port));
        const Q_IPV6ADDR a6 = addr.toIPv6Address();
        std::memcpy(&s6->sin6_addr, a6.c, 16);
        len = sizeof(sockaddr_in6);
    } else {
        auto* s4 = reinterpret_cast<sockaddr_in*>(&ss);
        s4->sin_family = AF_INET;
        s4->sin_port = htons(quint16(url.port));
        s4->sin_addr.s_addr = htonl(addr.toIPv4Address());
        len = sizeof(sockaddr_in);
    }
    m_sock = srt_create_socket();
    if (m_sock == SRT_INVALID_SOCK) {
        if (error) *error = QString::fromUtf8(srt_getlasterror_str());
        m_sock = -1;
        return false;
    }
    const SRT_TRANSTYPE live = SRTT_LIVE;
    srt_setsockflag(m_sock, SRTO_TRANSTYPE, &live, sizeof(live));
    const int yes = 1;
    srt_setsockflag(m_sock, SRTO_SENDER, &yes, sizeof(yes));
    const int lat = url.latencyMs;
    srt_setsockflag(m_sock, SRTO_LATENCY, &lat, sizeof(lat));
    const int ctimeo = std::max(1000, timeoutMs);
    srt_setsockflag(m_sock, SRTO_CONNTIMEO, &ctimeo, sizeof(ctimeo));
    const int stimeo = 1000;
    srt_setsockflag(m_sock, SRTO_SNDTIMEO, &stimeo, sizeof(stimeo));
    if (!url.streamId.isEmpty()) {
        const QByteArray sid = url.streamId.toUtf8().left(512);
        srt_setsockflag(m_sock, SRTO_STREAMID, sid.constData(), int(sid.size()));
    }
    if (srt_connect(m_sock, reinterpret_cast<sockaddr*>(&ss), len) == SRT_ERROR) {
        const int rej = srt_getrejectreason(m_sock);
        QString why = QString::fromUtf8(srt_getlasterror_str());
        if (rej == SRT_REJ_BADSECRET || rej == SRT_REJ_UNSECURE) why = tr("el servidor pide cifrado (passphrase)");
        else if (rej >= SRT_REJC_PREDEFINED) why = tr("el servidor rechazó la conexión (¿streamid?)");
        if (error) *error = tr("No se pudo conectar por SRT a %1:%2 (%3)").arg(url.host).arg(url.port).arg(why);
        close();
        return false;
    }
    return true;
#else
    Q_UNUSED(url); Q_UNUSED(timeoutMs);
    if (error) *error = tr("Esta versión no tiene SRT");
    return false;
#endif
}

bool SrtSender::send(const QByteArray& ts, QString* error) {
#ifdef JX_HAVE_SRT
    if (m_sock < 0) { if (error) *error = tr("SRT sin conexión"); return false; }
    m_pending += ts;
    int pos = 0;
    while (m_pending.size() - pos >= kChunk) {
        if (srt_sendmsg2(m_sock, m_pending.constData() + pos, kChunk, nullptr) == SRT_ERROR) {
            if (error) *error = tr("SRT: %1").arg(QString::fromUtf8(srt_getlasterror_str()));
            m_pending.clear();
            return false;
        }
        pos += kChunk;
    }
    m_pending.remove(0, pos);
    return true;
#else
    Q_UNUSED(ts);
    if (error) *error = tr("Esta versión no tiene SRT");
    return false;
#endif
}

qint64 SrtSender::pendingBytes() const {
#ifdef JX_HAVE_SRT
    if (m_sock < 0) return 0;
    size_t blocks = 0, bytes = 0;
    if (srt_getsndbuffer(m_sock, &blocks, &bytes) == SRT_ERROR) return 0;
    return qint64(bytes) + m_pending.size();
#else
    return 0;
#endif
}

bool SrtSender::alive(QString* error) const {
#ifdef JX_HAVE_SRT
    if (m_sock < 0) return false;
    const SRT_SOCKSTATUS st = srt_getsockstate(m_sock);
    if (st == SRTS_CONNECTED) return true;
    if (error) *error = tr("Se cortó la conexión SRT");
    return false;
#else
    Q_UNUSED(error);
    return false;
#endif
}

void SrtSender::close() {
#ifdef JX_HAVE_SRT
    if (m_sock >= 0) srt_close(m_sock);
#endif
    m_sock = -1;
    m_pending.clear();
}

} // namespace jx
