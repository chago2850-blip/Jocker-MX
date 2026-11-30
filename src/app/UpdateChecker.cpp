// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "UpdateChecker.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSettings>
#include <QUrl>

namespace jx {

namespace {
const char* kDefaultUrl = "https://api.github.com/repos/chago2850-blip/Jocker-MX/releases/latest";

QString releasesUrl() {
    const QByteArray env = qgetenv("JX_UPDATE_URL");   // pruebas
    if (!env.isEmpty()) return QString::fromUtf8(env);
    return QSettings().value("updates/url", QString::fromLatin1(kDefaultUrl)).toString();
}
}

UpdateChecker::UpdateChecker(const QString& currentVersion, QObject* parent)
    : QObject(parent), m_current(currentVersion) {
    m_enabled = QSettings().value("updates/check", true).toBool();
}

void UpdateChecker::setEnabled(bool on) {
    if (on == m_enabled) return;
    m_enabled = on;
    QSettings().setValue("updates/check", on);
    emit changed();
}

bool UpdateChecker::available() const {
    if (!m_latest.ok || compareVersions(m_latest.version, m_current) <= 0) return false;
    return QSettings().value("updates/skip").toString() != m_latest.version;
}

int UpdateChecker::compareVersions(const QString& a, const QString& b) {
    static const QRegularExpression re(QStringLiteral("^v?(\\d+)(?:\\.(\\d+))?(?:\\.(\\d+))?(?:-([0-9A-Za-z.-]+))?"));
    const auto ma = re.match(a.trimmed()), mb = re.match(b.trimmed());
    if (!ma.hasMatch() || !mb.hasMatch()) return QString::compare(a, b);
    for (int i = 1; i <= 3; ++i) {
        const int x = ma.captured(i).toInt(), y = mb.captured(i).toInt();
        if (x != y) return x < y ? -1 : 1;
    }
    const QString pa = ma.captured(4), pb = mb.captured(4);
    if (pa.isEmpty() != pb.isEmpty()) return pa.isEmpty() ? 1 : -1;   // la estable va después de su -dev
    // «dev.42» vs «dev.7»: comparar por partes, números como números
    const QStringList xa = pa.split('.'), xb = pb.split('.');
    for (int i = 0; i < std::max(xa.size(), xb.size()); ++i) {
        if (i >= xa.size()) return -1;
        if (i >= xb.size()) return 1;
        bool na = false, nb = false;
        const int ia = xa[i].toInt(&na), ib = xb[i].toInt(&nb);
        if (na && nb) { if (ia != ib) return ia < ib ? -1 : 1; continue; }
        const int c = QString::compare(xa[i], xb[i]);
        if (c) return c < 0 ? -1 : 1;
    }
    return 0;
}

QString UpdateChecker::platformHint() {
#if defined(Q_OS_ANDROID)
    return QStringLiteral("android");
#elif defined(Q_OS_WIN)
    return QStringLiteral("windows");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macos");
#else
    return QFile::exists(QStringLiteral("/usr/bin/rpm")) && !QFile::exists(QStringLiteral("/usr/bin/dpkg"))
               ? QStringLiteral("linux-rpm") : QStringLiteral("linux-deb");
#endif
}

UpdateChecker::Release UpdateChecker::parseRelease(const QByteArray& json, const QString& hint) {
    Release r;
    const QJsonObject o = QJsonDocument::fromJson(json).object();
    QString tag = o.value("tag_name").toString();
    if (tag.isEmpty()) return r;
    if (tag.startsWith('v')) tag = tag.mid(1);
    r.version = tag;
    r.pageUrl = o.value("html_url").toString();
    r.prerelease = o.value("prerelease").toBool();
    QStringList lines;
    for (const QString& l : o.value("body").toString().split('\n')) {
        const QString t = l.trimmed();
        if (t.isEmpty() || t.startsWith(QLatin1String("|")) || t.startsWith(QLatin1String("---"))) continue;
        lines << t;
        if (lines.size() >= 6) break;
    }
    r.notes = lines.join('\n');
    const QString h = hint.isEmpty() ? platformHint() : hint;
    auto matches = [&](const QString& name) {
        const QString n = name.toLower();
        if (h == "windows") return n.endsWith(".exe");
        if (h == "macos") return n.endsWith(".dmg");
        if (h == "android") return n.endsWith(".apk");
        if (h == "linux-rpm") return n.endsWith(".rpm");
        return n.endsWith(".deb");
    };
    for (const QJsonValue& v : o.value("assets").toArray()) {
        const QJsonObject a = v.toObject();
        if (matches(a.value("name").toString())) { r.downloadUrl = a.value("browser_download_url").toString(); break; }
    }
    r.ok = true;
    return r;
}

void UpdateChecker::checkIfDue() {
    if (!m_enabled) return;
    const qint64 last = QSettings().value("updates/last", 0).toLongLong();
    if (QDateTime::currentSecsSinceEpoch() - last < 86400) {
        // Recordar lo que se encontró la última vez sin volver a preguntar
        const QByteArray cached = QSettings().value("updates/cache").toByteArray();
        if (!cached.isEmpty()) { m_latest = parseRelease(cached); emit changed(); }
        return;
    }
    check();
}

void UpdateChecker::check() {
    if (m_checking) return;
    if (!m_net) m_net = new QNetworkAccessManager(this);
    m_checking = true;
    m_status = tr("Buscando actualizaciones…");
    emit changed();
    QNetworkRequest req{QUrl(releasesUrl())};
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Jocker-MX/%1").arg(m_current));
    req.setRawHeader("Accept", "application/vnd.github+json");
    req.setTransferTimeout(15000);
    QNetworkReply* reply = m_net->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        m_checking = false;
        if (reply->error() != QNetworkReply::NoError) {
            m_status = tr("No se pudo consultar: %1").arg(reply->errorString());
            emit changed();
            return;
        }
        const QByteArray body = reply->readAll();
        const Release r = parseRelease(body);
        if (!r.ok) {
            m_status = tr("Respuesta no válida del servidor de versiones");
            emit changed();
            return;
        }
        m_latest = r;
        QSettings s;
        s.setValue("updates/last", QDateTime::currentSecsSinceEpoch());
        s.setValue("updates/cache", body);
        m_status = compareVersions(r.version, m_current) > 0 ? tr("Hay una versión nueva: %1").arg(r.version)
                                                              : tr("Tienes la versión más reciente (%1)").arg(m_current);
        emit changed();
    });
}

void UpdateChecker::dismiss() {
    if (!m_latest.ok) return;
    QSettings().setValue("updates/skip", m_latest.version);
    emit changed();
}

void UpdateChecker::openDownload() {
    const QString url = !m_latest.downloadUrl.isEmpty() ? m_latest.downloadUrl : m_latest.pageUrl;
    if (!url.isEmpty()) QDesktopServices::openUrl(QUrl(url));
}

} // namespace jx
