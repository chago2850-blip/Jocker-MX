// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Language.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QQmlEngine>
#include <QSettings>

namespace jx {

bool JsonTranslator::loadJson(const QString& file) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    m_t.clear();
    m_t.reserve(o.size());
    for (auto it = o.begin(); it != o.end(); ++it) m_t.insert(it.key(), it.value().toString());
    return !m_t.isEmpty();
}

QString JsonTranslator::lookup(const QString& src) const {
    const auto it = m_t.constFind(src);
    if (it != m_t.constEnd()) return it.value();
    // Fragmentos con espacios alrededor (" esperando"): se traducen sin ellos y se devuelven igual
    int a = 0, b = int(src.size());
    while (a < b && src.at(a).isSpace()) ++a;
    while (b > a && src.at(b - 1).isSpace()) --b;
    if (a == 0 && b == src.size()) return {};
    const auto it2 = m_t.constFind(src.mid(a, b - a));
    if (it2 == m_t.constEnd()) return {};
    return src.left(a) + it2.value() + src.mid(b);
}

QString JsonTranslator::translate(const char*, const char* sourceText, const char*, int) const {
    if (!sourceText || m_t.isEmpty()) return {};
    return lookup(QString::fromUtf8(sourceText));
}

Language::Language(QObject* parent) : QObject(parent) {
    m_lang = QSettings().value("ui/language", "auto").toString();
    if (m_lang != "es" && m_lang != "en") m_lang = "auto";
    if (qEnvironmentVariableIsSet("JX_LANG")) m_lang = qEnvironmentVariable("JX_LANG");
}

QString Language::systemLanguage() {
    for (const QString& l : QLocale::system().uiLanguages())
        if (l.startsWith("es", Qt::CaseInsensitive)) return "es";
    return "en";
}

void Language::setLanguage(const QString& l) {
    const QString v = (l == "es" || l == "en") ? l : "auto";
    if (v == m_lang) return;
    m_lang = v;
    QSettings().setValue("ui/language", v);
    apply();
}

void Language::apply() {
    const QString want = m_lang == "auto" ? systemLanguage() : m_lang;
    if (m_installed) { QCoreApplication::removeTranslator(&m_tr); m_installed = false; }
    if (want != "es" && m_tr.loadJson(QStringLiteral(":/JockerMX/resources/i18n/%1.json").arg(want))) {
        QCoreApplication::installTranslator(&m_tr);
        m_installed = true;
    }
    m_current = m_installed ? want : QStringLiteral("es");
    if (m_engine) m_engine->retranslate();
    emit changed();
}

} // namespace jx
