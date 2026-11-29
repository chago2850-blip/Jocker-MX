// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QString>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <utility>
#include <vector>

namespace jx::amf0 {

// AMF0: el formato de los comandos de RTMP (connect, publish, onStatus, onMetaData…).
// Números → double, booleanos, cadenas, objetos (orden conservado), nulo.
using Object = std::vector<std::pair<QString, QVariant>>;   // objeto con el orden de sus claves

void writeNumber(QByteArray& out, double v);
void writeBool(QByteArray& out, bool v);
void writeString(QByteArray& out, const QString& s);
void writeNull(QByteArray& out);
void writeObject(QByteArray& out, const Object& o);
void writeEcmaArray(QByteArray& out, const Object& o);
void writeValue(QByteArray& out, const QVariant& v);   // double/int/bool/QString/QVariantMap/inválido = nulo

// Lee todos los valores de un mensaje. Los objetos y arreglos ECMA se devuelven como QVariantMap.
QVariantList readAll(const QByteArray& data, bool* ok = nullptr);

} // namespace jx::amf0
