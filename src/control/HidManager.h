// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "HidDescriptor.h"

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <memory>
#include <thread>
#include <vector>

namespace jx {

class MidiManager;

// Controladores HID (los que no hablan MIDI: muchos equipos de Native Instruments, modos HID de Pioneer,
// consolas caseras con Arduino…). Lee su descriptor, detecta qué control se movió y lo entrega al MidiManager,
// así funcionan el aprendizaje, la capa SHIFT y los mapeos como con cualquier controlador MIDI.
// Teclados y ratones se ignoran. Las luces de los equipos HID no se manejan.
class HidManager : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)   // [{id, name, open, enabled, error}]

public:
    explicit HidManager(MidiManager* midi, QObject* parent = nullptr);
    ~HidManager() override;

    static bool available();
    QVariantList devices() const;
    Q_INVOKABLE void setEnabled(const QString& id, bool on);   // id = "vid:pid"
    Q_INVOKABLE void refresh();

    // Ranura estable de un equipo (0-15): es el «canal» de sus controles en el mapeo
    static int slotFor(const QString& id);
    // Para pruebas: entrega un reporte como si viniera del equipo
    void feedForTest(const QString& id, const HidLayout& layout, const QByteArray& report);

signals:
    void devicesChanged();

private:
    struct Dev;
    void onReport(Dev* d, const QByteArray& r);
    void closeAll();

    MidiManager* m_midi;
    std::vector<std::unique_ptr<Dev>> m_devs;
    QTimer m_poll;
    QStringList m_seen;
};

} // namespace jx
