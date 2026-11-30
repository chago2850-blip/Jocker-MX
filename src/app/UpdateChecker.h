// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

class QNetworkAccessManager;

namespace jx {

// Avisa cuando hay una versión nueva de Jocker-MX en GitHub Releases.
// No descarga ni instala nada por su cuenta: muestra el aviso y abre la página o el instalador del sistema.
// Una consulta al día como máximo (se puede apagar); no envía datos del usuario, sólo pide la última versión.
class UpdateChecker : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    Q_PROPERTY(bool checking READ checking NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)        // hay una versión más nueva y no la descartaste
    Q_PROPERTY(QString currentVersion READ currentVersion CONSTANT)
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY changed)
    Q_PROPERTY(QString pageUrl READ pageUrl NOTIFY changed)          // página de la versión
    Q_PROPERTY(QString downloadUrl READ downloadUrl NOTIFY changed)  // instalador para este sistema (si lo hay)
    Q_PROPERTY(QString notes READ notes NOTIFY changed)              // primeras líneas de las notas
    Q_PROPERTY(QString status READ status NOTIFY changed)            // texto para la interfaz
public:
    struct Release {
        QString version, pageUrl, downloadUrl, notes;
        bool prerelease = false;
        bool ok = false;
    };

    explicit UpdateChecker(const QString& currentVersion, QObject* parent = nullptr);

    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);
    bool checking() const { return m_checking; }
    bool available() const;
    QString currentVersion() const { return m_current; }
    QString latestVersion() const { return m_latest.version; }
    QString pageUrl() const { return m_latest.pageUrl; }
    QString downloadUrl() const { return m_latest.downloadUrl; }
    QString notes() const { return m_latest.notes; }
    QString status() const { return m_status; }

    Q_INVOKABLE void check();                 // ahora mismo (botón «Buscar actualizaciones»)
    Q_INVOKABLE void checkIfDue();            // al iniciar: sólo si pasó un día desde la última vez
    Q_INVOKABLE void dismiss();               // no volver a avisar de esta versión
    Q_INVOKABLE void openDownload();          // abre el instalador o la página en el navegador

    // Lógica sin red (pruebas)
    static int compareVersions(const QString& a, const QString& b);   // <0, 0, >0 («v1.0.10» > «1.0.9»; «1.1.0-dev» < «1.1.0»)
    static Release parseRelease(const QByteArray& json, const QString& platformHint = QString());
    static QString platformHint();            // "windows", "macos", "linux-deb", "linux-rpm", "android"

signals:
    void changed();

private:
    QNetworkAccessManager* m_net = nullptr;
    QString m_current, m_status;
    Release m_latest;
    bool m_enabled = true, m_checking = false;
};

} // namespace jx
