// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>

namespace jx {

// Dirección SRT: srt://servidor:puerto?streamid=…&latency=…  (la clave, si se da aparte, es el streamid)
struct SrtUrl {
    QString host;
    int port = 0;
    QString streamId;
    int latencyMs = 200;
    QString passphrase;
    static bool isSrt(const QString& url) { return url.trimmed().startsWith(QLatin1String("srt://"), Qt::CaseInsensitive); }
    static SrtUrl parse(const QString& url, const QString& key, QString* error);
};

// Envío de MPEG-TS por SRT en modo «caller» (OBS, vMix, Restream, servidores SRT, decodificadores de hardware).
// Esta versión se compila sin cifrado: las direcciones con passphrase se rechazan con un aviso claro.
class SrtSender {
public:
    SrtSender() = default;
    ~SrtSender();
    SrtSender(const SrtSender&) = delete;
    SrtSender& operator=(const SrtSender&) = delete;

    static bool available();
    bool connect(const SrtUrl& url, int timeoutMs, QString* error);
    bool send(const QByteArray& ts, QString* error);   // paquetes TS; se agrupan de 7 en 7 (1316 bytes)
    qint64 pendingBytes() const;                       // por enviar en el búfer de SRT
    bool alive(QString* error) const;
    void close();

private:
    int m_sock = -1;
    QByteArray m_pending;                              // resto de menos de 1316 bytes
};

} // namespace jx
