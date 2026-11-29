// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <memory>
#include <thread>

namespace jx {

class AudioEngine;
class MicChannel;
class MicInput;

// Micrófono del DJ: abrir/cerrar, entrada, voz (ganancia, filtro, compuerta, compresor, eco),
// talkover (la música baja mientras hablas) y a dónde va (bocinas y/o transmisión).
// JX_FAKE_MIC=1 (pruebas): una voz sintética que habla 2,5 s y calla 2 s.
class MicController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(QStringList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(int device READ device WRITE setDevice NOTIFY settingsChanged)        // -1 = la del sistema
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY stateChanged)
    Q_PROPERTY(bool capturing READ capturing NOTIFY stateChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY stateChanged)
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY stateChanged)
    Q_PROPERTY(double gainDb READ gainDb WRITE setGainDb NOTIFY settingsChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY settingsChanged)
    Q_PROPERTY(bool lowCut READ lowCut WRITE setLowCut NOTIFY settingsChanged)
    Q_PROPERTY(bool gate READ gate WRITE setGate NOTIFY settingsChanged)
    Q_PROPERTY(bool compressor READ compressor WRITE setCompressor NOTIFY settingsChanged)
    Q_PROPERTY(bool echo READ echo WRITE setEcho NOTIFY settingsChanged)
    Q_PROPERTY(int talkover READ talkover WRITE setTalkover NOTIFY settingsChanged)  // 0 no · 1 al hablar · 2 siempre
    Q_PROPERTY(double duckDb READ duckDb WRITE setDuckDb NOTIFY settingsChanged)
    Q_PROPERTY(bool toSpeakers READ toSpeakers WRITE setToSpeakers NOTIFY settingsChanged)
    Q_PROPERTY(bool toStream READ toStream WRITE setToStream NOTIFY settingsChanged)
    Q_PROPERTY(double level READ level NOTIFY levelChanged)
    Q_PROPERTY(double inputLevel READ inputLevel NOTIFY levelChanged)
    Q_PROPERTY(double duck READ duck NOTIFY levelChanged)               // ganancia de la música 0..1
    Q_PROPERTY(bool talking READ talking NOTIFY levelChanged)
public:
    explicit MicController(AudioEngine* engine, QObject* parent = nullptr);
    ~MicController() override;

    QStringList devices() const { return m_devices; }
    int device() const { return m_device; }
    void setDevice(int d);
    bool on() const;
    void setOn(bool on);
    bool capturing() const { return m_capturing; }
    QString errorText() const { return m_error; }
    QString deviceName() const { return m_deviceName; }
    double gainDb() const;
    void setGainDb(double g);
    double volume() const;
    void setVolume(double v);
    bool lowCut() const;
    void setLowCut(bool on);
    bool gate() const;
    void setGate(bool on);
    bool compressor() const;
    void setCompressor(bool on);
    bool echo() const;
    void setEcho(bool on);
    int talkover() const;
    void setTalkover(int m);
    double duckDb() const;
    void setDuckDb(double d);
    bool toSpeakers() const;
    void setToSpeakers(bool on);
    bool toStream() const;
    void setToStream(bool on);
    double level() const;
    double inputLevel() const;
    double duck() const;
    bool talking() const;

    Q_INVOKABLE void toggle() { setOn(!on()); }
    Q_INVOKABLE void refreshDevices();

signals:
    void devicesChanged();
    void settingsChanged();
    void stateChanged();
    void levelChanged();

private:
    void save();
    bool openCapture();
    void closeCapture();
    MicChannel& ch() const;

    AudioEngine* m_engine;
    std::unique_ptr<MicInput> m_input;
    QStringList m_devices;
    int m_device = -1;
    bool m_capturing = false, m_fake = false;
    QString m_error, m_deviceName;
    QTimer m_meter;
    std::thread m_fakeThread;
    std::atomic<bool> m_fakeRun{false};
};

} // namespace jx
