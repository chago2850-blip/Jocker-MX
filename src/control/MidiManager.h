// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QSet>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
#include <functional>
#include <memory>
#include <vector>

namespace rt { namespace midi { class RtMidiIn; class RtMidiOut; } }

namespace jx {

class DeckController;
class Mixer;
class SamplerController;
class RecordingController;

// Controladores MIDI: entradas de todos los dispositivos, mapeo de mensajes a acciones y MIDI learn.
class MidiManager : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(QStringList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList actions READ actions CONSTANT)
    Q_PROPERTY(QVariantMap bindings READ bindings NOTIFY bindingsChanged)
    Q_PROPERTY(QString learning READ learning NOTIFY learningChanged)
    Q_PROPERTY(QString lastMessage READ lastMessage NOTIFY activity)
    Q_PROPERTY(int ticksPerTurn READ ticksPerTurn WRITE setTicksPerTurn NOTIFY settingsChanged)
    Q_PROPERTY(QString mappingFile READ mappingFile CONSTANT)
    Q_PROPERTY(int jogEncoding READ jogEncoding WRITE setJogEncoding NOTIFY settingsChanged)   // 0 auto, 1 complemento a dos, 2 centrado en 64
    Q_PROPERTY(bool ledFeedback READ ledFeedback WRITE setLedFeedback NOTIFY settingsChanged)  // encender las luces del controlador
    Q_PROPERTY(QVariantList presets READ presets CONSTANT)
    Q_PROPERTY(QString mappingName READ mappingName NOTIFY bindingsChanged)
    Q_PROPERTY(QString suggestedPreset READ suggestedPreset NOTIFY devicesChanged)              // plantilla para el equipo conectado
    Q_PROPERTY(int outputs READ outputs NOTIFY devicesChanged)
    // Capa SHIFT: mientras se mantiene el botón asignado a «shift», los controles usan su segunda función
    Q_PROPERTY(bool shift READ shift NOTIFY shiftChanged)
    Q_PROPERTY(bool learnShift READ learnShift WRITE setLearnShift NOTIFY shiftChanged)   // aprender en la capa SHIFT

public:
    MidiManager(QList<DeckController*> decks, Mixer* mixer, SamplerController* sampler = nullptr,
                RecordingController* recorder = nullptr, QObject* parent = nullptr);
    ~MidiManager() override;
    void setAutomix(class AutomixController* a) { m_automix = a; }
    void setSandbox(class SandboxController* s) { m_sandbox = s; }

    QStringList devices() const { return m_deviceNames; }
    QVariantList actions() const;
    QVariantMap bindings() const;          // acción → descripción del mensaje ("CC 7 · canal 1")
    QString learning() const { return m_learning; }
    QString lastMessage() const { return m_lastMessage; }
    int ticksPerTurn() const { return m_ticksPerTurn; }
    void setTicksPerTurn(int t);
    QString mappingFile() const;
    int jogEncoding() const { return m_jogEncoding; }
    void setJogEncoding(int e);
    bool ledFeedback() const { return m_led; }
    void setLedFeedback(bool v);
    QVariantList presets() const;           // [{id, name, file}] plantillas incluidas
    QString mappingName() const { return m_mappingName; }
    QString suggestedPreset() const;
    int outputs() const { return int(m_outputs.size()); }
    bool shift() const { return !m_shiftHeld.isEmpty(); }
    bool learnShift() const { return m_learnShift; }
    void setLearnShift(bool v);
    static constexpr int kShiftLayer = 1 << 24;    // bit de la clave para la capa SHIFT

    Q_INVOKABLE void learn(const QString& action);     // el próximo mensaje se asigna a la acción
    Q_INVOKABLE void cancelLearn();
    Q_INVOKABLE void clearBinding(const QString& action);
    Q_INVOKABLE void clearAll();
    Q_INVOKABLE void refreshDevices();
    // Inyecta un mensaje como si viniera de un dispositivo (pruebas, controladores virtuales).
    Q_INVOKABLE void injectMessage(int status, int data1, int data2);
    // Controles HID (los traduce HidManager): kind 0 botón, 1 absoluto (v 0..1), 2 relativo (delta con signo).
    // device = ranura del equipo (0-15), element = número de control dentro del equipo (0-255).
    void injectHid(int kind, int device, int element, double v, int delta, bool pressed);
    // Tipos de clave propios para HID (no chocan con los mensajes MIDI que se procesan)
    static constexpr int kHidButton = 0xA0, kHidAbsolute = 0xD0, kHidRelative = 0xC0;

    Q_INVOKABLE bool loadPreset(const QString& id);              // reemplaza el mapeo por una plantilla
    Q_INVOKABLE bool importMapping(const QString& fileOrUrl);    // un .json de Jocker-MX (compartido por otro DJ)
    Q_INVOKABLE bool exportMapping(const QString& fileOrUrl) const;
    // Estado de la luz de una acción: -1 sin luz, 0 apagada, 1 encendida (público para pruebas)
    int ledState(const QString& action) const;
    void updateLeds();
    void setLedSink(std::function<void(const std::vector<unsigned char>&)> fn) { m_ledSink = std::move(fn); }   // pruebas

    bool loadMapping(const QString& file = QString());
    bool saveMapping(const QString& file = QString()) const;

signals:
    void devicesChanged();
    void bindingsChanged();
    void learningChanged();
    void activity();
    void settingsChanged();
    void shiftChanged();

private:
    struct Input;   // contiene rt::midi::RtMidiIn
    static int keyOf(int type, int channel, int number) { return (type << 16) | (channel << 8) | number; }
    void handle(const std::vector<unsigned char>& msg);
    void process(int type, int ch, int number, bool pressed, int raw, double v);
    void dispatch(const QString& action, int type, int value, double v, bool pressed);
    void openOutputs(const QStringList& inputs);
    void jogTick();
    static QString describe(int key);

    QList<DeckController*> m_decks;
    Mixer* m_mixer;
    SamplerController* m_sampler;
    RecordingController* m_recorder;
    AutomixController* m_automix = nullptr;
    SandboxController* m_sandbox = nullptr;
    std::vector<std::unique_ptr<Input>> m_inputs;
    QStringList m_deviceNames;
    QHash<int, QString> m_map;            // clave del mensaje → acción
    QString m_learning;
    QSet<int> m_shiftHeld;                 // botones SHIFT que están pulsados
    bool m_learnShift = false;
    QHash<int, int> m_pressedVia;          // botón pulsado → clave que se usó (la suelta va a la misma acción)
    QString m_lastMessage;
    int m_ticksPerTurn = 400;
    QTimer m_pollTimer, m_jogTimer, m_ledTimer;
    int m_jogEncoding = 0;
    bool m_led = true;
    QString m_mappingName;
    unsigned char m_msb[16][32] = {};             // MSB de los CC de 14 bits (0-31) por canal
    std::vector<std::unique_ptr<rt::midi::RtMidiOut>> m_outputs;
    QHash<int, int> m_ledSent;                     // clave del mensaje → último valor enviado
    std::function<void(const std::vector<unsigned char>&)> m_ledSink;

    struct JogState { double accum = 0; bool touch = false; bool scratching = false; bool nudging = false; qint64 lastMs = 0; };
    JogState m_jog[4];
};

} // namespace jx
