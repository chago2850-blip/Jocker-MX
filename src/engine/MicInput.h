// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QString>
#include <QStringList>
#include <memory>

namespace jx {

class MicChannel;

// Captura del micrófono (o entrada de línea) con miniaudio, en mono, a la frecuencia del motor.
class MicInput {
public:
    MicInput();
    ~MicInput();
    static QStringList devices(QString* defaultName = nullptr);   // nombres de las entradas de audio
    bool start(int deviceIndex, double sampleRate, MicChannel* sink, QString* error);   // -1 = la predeterminada
    void stop();
    bool running() const;
    QString deviceName() const { return m_name; }
    struct Impl;
private:
    std::unique_ptr<Impl> d;
    QString m_name;
};

} // namespace jx
