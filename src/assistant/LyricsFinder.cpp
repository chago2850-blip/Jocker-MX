// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "LyricsFinder.h"

#include "karaoke/Lrc.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>
#include <cmath>

namespace jx {

LyricsFinder::LyricsFinder(QObject* parent) : QObject(parent), m_net(new QNetworkAccessManager(this)) {
    const QByteArray env = qgetenv("JX_LYRICS_URL");
    m_base = env.isEmpty() ? QStringLiteral("https://lrclib.net") : QString::fromUtf8(env);
}

QString LyricsFinder::pickSynced(const QByteArray& json, double duration) {
    QString best;
    double bestDiff = 1e9;
    const QJsonDocument d = QJsonDocument::fromJson(json);
    const QJsonArray arr = d.isArray() ? d.array() : QJsonArray{d.object()};
    for (const QJsonValue& v : arr) {
        const QJsonObject o = v.toObject();
        const QString lrc = o.value("syncedLyrics").toString();
        if (lrc.trimmed().isEmpty()) continue;
        const double dur = o.value("duration").toDouble();
        const double diff = duration > 0 && dur > 0 ? std::abs(dur - duration) : 0;
        if (duration > 0 && dur > 0 && diff > 8) continue;   // otra versión de la canción
        if (diff < bestDiff) { bestDiff = diff; best = lrc; }
    }
    return best;
}

QString LyricsFinder::savePath(const QString& audioPath, QString* error) {
    const QFileInfo fi(audioPath);
    const QString side = fi.dir().filePath(fi.completeBaseName() + QStringLiteral(".lrc"));
    if (QFileInfo::exists(side) || QFileInfo(fi.absolutePath()).isWritable()) return side;
    const QString cache = lyricsCachePath(audioPath);
    if (!QDir().mkpath(QFileInfo(cache).absolutePath())) { if (error) *error = QCoreApplication::translate("jx", "No se pudo guardar la letra"); return {}; }
    return cache;
}

void LyricsFinder::done(const QString& path, bool ok, const QString& msg) {
    m_busy = false;
    emit finished(path, ok, msg);
}

void LyricsFinder::save(const QString& path, const QString& lrc) {
    QString err;
    QString target = savePath(path, &err);
    if (target.isEmpty()) { done(path, false, err); return; }
    QFile f(target);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        target = lyricsCachePath(path);   // la carpeta de la música es de sólo lectura
        QDir().mkpath(QFileInfo(target).absolutePath());
        f.setFileName(target);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) { done(path, false, QCoreApplication::translate("jx", "No se pudo guardar la letra")); return; }
    }
    f.write(lrc.toUtf8());
    f.close();
    done(path, true, QCoreApplication::translate("jx", "Letra guardada: %1").arg(QFileInfo(target).fileName()));
}

void LyricsFinder::find(const QString& audioPath, const QString& artist, const QString& title, double duration) {
    if (m_busy) return;
    if (title.trimmed().isEmpty()) { emit finished(audioPath, false, QCoreApplication::translate("jx", "La canción no tiene título")); return; }
    m_busy = true;
    auto request = [this](const QString& path, const QUrlQuery& q) {
        QUrl u(m_base + path);
        u.setQuery(q);
        QNetworkRequest r(u);
        r.setHeader(QNetworkRequest::UserAgentHeader,
                    QStringLiteral("Jocker-MX/%1 (https://github.com/chago2850-blip/Jocker-MX)").arg(QCoreApplication::applicationVersion()));
        r.setTransferTimeout(15000);
        return m_net->get(r);
    };
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("track_name"), title);
    if (!artist.isEmpty()) q.addQueryItem(QStringLiteral("artist_name"), artist);
    if (duration > 0) q.addQueryItem(QStringLiteral("duration"), QString::number(int(std::lround(duration))));
    QNetworkReply* exact = request(QStringLiteral("/api/get"), q);
    connect(exact, &QNetworkReply::finished, this, [=, this]() {
        exact->deleteLater();
        const int status = exact->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (exact->error() == QNetworkReply::NoError && status == 200) {
            const QString lrc = pickSynced(exact->readAll(), 0);
            if (!lrc.isEmpty()) { save(audioPath, lrc); return; }
        } else if (status == 0) {
            done(audioPath, false, QCoreApplication::translate("jx", "Sin conexión con lrclib.net (%1)").arg(exact->errorString()));
            return;
        }
        // Sin coincidencia exacta: búsqueda libre, eligiendo la de duración parecida
        QUrlQuery sq;
        sq.addQueryItem(QStringLiteral("q"), (artist.isEmpty() ? QString() : artist + ' ') + title);
        QNetworkReply* search = request(QStringLiteral("/api/search"), sq);
        connect(search, &QNetworkReply::finished, this, [=, this]() {
            search->deleteLater();
            if (search->error() != QNetworkReply::NoError) { done(audioPath, false, QCoreApplication::translate("jx", "Error al buscar: %1").arg(search->errorString())); return; }
            const QString lrc = pickSynced(search->readAll(), duration);
            if (lrc.isEmpty()) { done(audioPath, false, QCoreApplication::translate("jx", "No hay letra sincronizada para esta canción")); return; }
            save(audioPath, lrc);
        });
    });
}

} // namespace jx
