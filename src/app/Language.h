// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTranslator>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;

namespace jx {

// Traducción por diccionario: el texto original (español) es la clave; resources/i18n/<idioma>.json da la traducción.
// No hace falta compilar archivos de Qt Linguist: agregar un idioma es agregar un JSON.
class JsonTranslator : public QTranslator {
public:
    bool loadJson(const QString& file);
    void setTable(QHash<QString, QString> t) { m_t = std::move(t); }
    QString translate(const char* context, const char* sourceText, const char* disambiguation = nullptr, int n = -1) const override;
    bool isEmpty() const override { return m_t.isEmpty(); }
    int size() const { return int(m_t.size()); }
    QString lookup(const QString& source) const;
private:
    QHash<QString, QString> m_t;
};

// Idioma de la interfaz: automático (el del sistema), español o inglés. Se cambia en caliente.
class Language : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY changed)   // "auto", "es", "en"
    Q_PROPERTY(QString current READ current NOTIFY changed)                       // el que se ve: "es" o "en"
public:
    explicit Language(QObject* parent = nullptr);
    QString language() const { return m_lang; }
    void setLanguage(const QString& l);
    QString current() const { return m_current; }
    Q_INVOKABLE void cycle() { setLanguage(m_current == "es" ? "en" : "es"); }
    void setEngine(QQmlEngine* e) { m_engine = e; }
    void apply();
    static QString systemLanguage();   // "en" si el sistema no está en español
signals:
    void changed();
private:
    QString m_lang = "auto", m_current = "es";
    JsonTranslator m_tr;
    bool m_installed = false;
    QQmlEngine* m_engine = nullptr;
};

} // namespace jx
