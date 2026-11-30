// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <memory>

namespace jx {

class AudioEngine;
class DeckController;
class DvsInput;

// DVS (vinilos o CD de control) en modo relativo: el tocadiscos mueve la pista del deck
// (velocidad, sentido, scratch, frenar con la mano); al levantar la aguja, la pista se queda donde estaba.
class DvsController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(QStringList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(int device READ device WRITE setDevice NOTIFY settingsChanged)       // -1 = la del sistema
    Q_PROPERTY(int carrier READ carrier WRITE setCarrier NOTIFY settingsChanged)     // 0 Serato (1 kHz), 1 Traktor (2 kHz)
    Q_PROPERTY(QStringList carrierNames READ carrierNames CONSTANT)
    Q_PROPERTY(bool on READ on WRITE setOn NOTIFY stateChanged)
    Q_PROPERTY(bool running READ running NOTIFY stateChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY stateChanged)
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY stateChanged)
    Q_PROPERTY(int channels READ channels NOTIFY stateChanged)
    Q_PROPERTY(bool deckA READ deckA WRITE setDeckA NOTIFY settingsChanged)          // el tocadiscos 1 controla el deck A
    Q_PROPERTY(bool deckB READ deckB WRITE setDeckB NOTIFY settingsChanged)
    Q_PROPERTY(bool swapA READ swapA WRITE setSwapA NOTIFY settingsChanged)
    Q_PROPERTY(bool swapB READ swapB WRITE setSwapB NOTIFY settingsChanged)
    Q_PROPERTY(double levelA READ levelA NOTIFY meter)
    Q_PROPERTY(double levelB READ levelB NOTIFY meter)
    Q_PROPERTY(double speedA READ speedA NOTIFY meter)
    Q_PROPERTY(double speedB READ speedB NOTIFY meter)
    Q_PROPERTY(bool signalA READ signalA NOTIFY meter)
    Q_PROPERTY(bool signalB READ signalB NOTIFY meter)
    // Modo absoluto (beta): la posición de la aguja en el disco es la posición en la pista (needle drop)
    Q_PROPERTY(bool absolute READ absolute WRITE setAbsolute NOTIFY settingsChanged)
    Q_PROPERTY(bool lockedA READ lockedA NOTIFY meter)      // posición leída del disco
    Q_PROPERTY(bool lockedB READ lockedB NOTIFY meter)
public:
    DvsController(AudioEngine* engine, DeckController* a, DeckController* b, QObject* parent = nullptr);
    ~DvsController() override;

    QStringList devices() const { return m_devices; }
    int device() const { return m_device; }
    void setDevice(int i);
    int carrier() const { return m_carrier; }
    void setCarrier(int c);
    QStringList carrierNames() const;
    static double carrierHz(int c) { return c == 1 ? 2000.0 : 1000.0; }
    bool on() const { return m_on; }
    void setOn(bool v);
    bool running() const;
    QString errorText() const { return m_error; }
    QString deviceName() const;
    int channels() const;
    bool deckA() const { return m_use[0]; }
    void setDeckA(bool v) { setUse(0, v); }
    bool deckB() const { return m_use[1]; }
    void setDeckB(bool v) { setUse(1, v); }
    bool swapA() const { return m_swap[0]; }
    void setSwapA(bool v) { setSwap(0, v); }
    bool swapB() const { return m_swap[1]; }
    void setSwapB(bool v) { setSwap(1, v); }
    double levelA() const { return m_level[0]; }
    double levelB() const { return m_level[1]; }
    double speedA() const { return m_speed[0]; }
    double speedB() const { return m_speed[1]; }
    bool signalA() const { return m_signal[0]; }
    bool signalB() const { return m_signal[1]; }
    bool absolute() const { return m_absolute; }
    void setAbsolute(bool v);
    bool lockedA() const { return m_locked[0]; }
    bool lockedB() const { return m_locked[1]; }

    Q_INVOKABLE void refreshDevices();
    Q_INVOKABLE void toggle() { setOn(!m_on); }

    DvsInput& input() { return *m_input; }
    void tick();   // aplica la velocidad del tocadiscos a los decks (público para las pruebas)

signals:
    void devicesChanged();
    void settingsChanged();
    void stateChanged();
    void meter();

private:
    void setUse(int i, bool v);
    void setSwap(int i, bool v);
    void release(int i);
    void save();
    bool restart();

    AudioEngine* m_engine;
    DeckController* m_decks[2];
    std::unique_ptr<DvsInput> m_input;
    QStringList m_devices;
    int m_device = -1, m_carrier = 0;
    bool m_on = false;
    bool m_use[2] = {true, true}, m_swap[2] = {false, false}, m_taken[2] = {false, false};
    double m_level[2] = {0, 0}, m_speed[2] = {0, 0};
    bool m_signal[2] = {false, false};
    bool m_absolute = false, m_locked[2] = {false, false};
    void applyLookup();
    QString m_error;
    QTimer m_timer;
    int m_meterDiv = 0;
    bool m_testFeed = false;
    QTimer m_fake;
    double m_fakePh[2] = {0, 0}, m_fakeT = 0;
public:
    void setTestMode(bool t) { m_testFeed = t; }   // pruebas: sin tarjeta, se alimenta con input().feed()
};

} // namespace jx
