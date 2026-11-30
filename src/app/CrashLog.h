// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace jx {

// Registro de la sesión y reporte de fallos, sin enviar nada a internet:
//  · Los mensajes de la app se guardan en <datos>/registro/jocker-mx.log (se rota al llegar a 2 MB).
//  · Si la app se cierra por un error (señal o excepción), se escribe <datos>/fallos/fallo-<fecha>.txt
//    con la pila de llamadas y los últimos mensajes.
//  · Al abrir de nuevo, la interfaz ofrece copiar el reporte o abrir un «issue» en GitHub ya rellenado.
class CrashLog : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(bool hasReport READ hasReport NOTIFY changed)
    Q_PROPERTY(QString reportText READ reportText NOTIFY changed)
    Q_PROPERTY(QString reportPath READ reportPath NOTIFY changed)
    Q_PROPERTY(QString logPath READ logPath CONSTANT)
public:
    // Instala el registro y los manejadores de fallos. Llamar una vez, al inicio de main().
    static void install(const QString& dataDir, const QString& version);
    static QString crashDir();
    static void writeCrashReportForTest(const char* reason);   // escribe un reporte como si hubiera fallado

    explicit CrashLog(QObject* parent = nullptr);
    bool hasReport() const { return !m_path.isEmpty(); }
    QString reportText() const { return m_text; }
    QString reportPath() const { return m_path; }
    QString logPath() const;

    Q_INVOKABLE void dismiss();          // marcar como visto
    Q_INVOKABLE void copyReport() const;
    Q_INVOKABLE void openFolder() const;
    Q_INVOKABLE void reportOnGitHub() const;
    Q_INVOKABLE void rescan();           // busca reportes nuevos

signals:
    void changed();

private:
    QString m_path, m_text;
};

} // namespace jx
