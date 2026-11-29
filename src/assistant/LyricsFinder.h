// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>

class QNetworkAccessManager;

namespace jx {

// Letras sincronizadas para karaoke desde LRCLIB (lrclib.net, base de datos libre y comunitaria).
// Sólo se consulta cuando el DJ lo pide; se envían artista, título y duración, nada más.
// La letra se guarda como .lrc junto a la canción (o en la carpeta de datos si no se puede escribir).
class LyricsFinder : public QObject {
    Q_OBJECT
public:
    explicit LyricsFinder(QObject* parent = nullptr);
    void setBaseUrl(const QString& url) { m_base = url; }   // pruebas (por defecto https://lrclib.net o JX_LYRICS_URL)
    bool busy() const { return m_busy; }
    void find(const QString& audioPath, const QString& artist, const QString& title, double durationSec);

    // Elige la mejor respuesta de /api/search: con letra sincronizada y duración parecida
    static QString pickSynced(const QByteArray& searchJson, double durationSec);
    static QString savePath(const QString& audioPath, QString* error);   // junto a la canción o en caché

signals:
    void finished(const QString& audioPath, bool ok, const QString& message);

private:
    void done(const QString& path, bool ok, const QString& msg);
    void save(const QString& path, const QString& lrc);
    QNetworkAccessManager* m_net;
    QString m_base;
    bool m_busy = false;
};

} // namespace jx
