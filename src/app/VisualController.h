// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "engine/AudioEngine.h"
#include "visuals/Spectrum.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <memory>

namespace jx {

class DeckController;
class Mixer;

// Visuales que siguen a la música y efectos de video para la pantalla del público.
// Toma la mezcla final del motor (sin bloquearlo), la analiza ~30 veces por segundo sólo mientras alguien
// la está mirando, y marca el golpe con el BPM del deck que suena (o con el bajo si no hay BPM).
class VisualController : public QObject, public AudioTap {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(QStringList styleNames READ styleNames CONSTANT)
    Q_PROPERTY(QStringList fxNames READ fxNames CONSTANT)
    Q_PROPERTY(QStringList modeNames READ modeNames CONSTANT)
    Q_PROPERTY(int style READ style WRITE setStyle NOTIFY settingsChanged)
    Q_PROPERTY(int activeStyle READ activeStyle NOTIFY activeStyleChanged)
    Q_PROPERTY(bool autoCycle READ autoCycle WRITE setAutoCycle NOTIFY settingsChanged)   // cambia de estilo cada 16 compases
    Q_PROPERTY(int effect READ effect WRITE setEffect NOTIFY settingsChanged)              // efecto de video (VideoFx)
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY settingsChanged)                    // 0 sin video · 1 siempre · 2 apagados
    Q_PROPERTY(bool showTitle READ showTitle WRITE setShowTitle NOTIFY settingsChanged)
    Q_PROPERTY(QString djName READ djName WRITE setDjName NOTIFY settingsChanged)
    Q_PROPERTY(QString title READ title NOTIFY frameUpdated)
    Q_PROPERTY(double bass READ bass NOTIFY frameUpdated)
    Q_PROPERTY(double mid READ mid NOTIFY frameUpdated)
    Q_PROPERTY(double high READ high NOTIFY frameUpdated)
    Q_PROPERTY(double level READ level NOTIFY frameUpdated)
    Q_PROPERTY(double beat READ beat NOTIFY frameUpdated)
    Q_PROPERTY(double bpm READ bpm NOTIFY frameUpdated)
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
public:
    VisualController(AudioEngine* engine, DeckController* a, DeckController* b, Mixer* mixer, QObject* parent = nullptr);
    ~VisualController() override;

    QStringList styleNames() const;
    QStringList fxNames() const;
    QStringList modeNames() const;
    int style() const { return m_style; }
    void setStyle(int s);
    int activeStyle() const { return m_activeStyle; }
    bool autoCycle() const { return m_autoCycle; }
    void setAutoCycle(bool on);
    int effect() const { return m_effect; }
    void setEffect(int fx);
    int mode() const { return m_mode; }
    void setMode(int m);
    bool showTitle() const { return m_showTitle; }
    void setShowTitle(bool on);
    QString djName() const { return m_djName; }
    void setDjName(const QString& n);

    QString title() const { return m_title; }
    double bass() const { return m_an.frame().bass; }
    double mid() const { return m_an.frame().mid; }
    double high() const { return m_an.frame().high; }
    double level() const { return m_an.frame().level; }
    double beat() const { return m_an.frame().beat; }
    double bpm() const { return m_bpm; }
    bool active() const { return m_viewers > 0; }
    const VisualFrame& frame() const { return m_an.frame(); }

    // Quien muestra visuales o efectos se registra; sin nadie mirando no se analiza nada.
    Q_INVOKABLE void addViewer();
    Q_INVOKABLE void removeViewer();
    Q_INVOKABLE void nextStyle();

    void push(const float* stereo, int frames) override;   // hilo de audio
    void analyzeNow(double dt);                             // un cuadro de análisis (lo llama el temporizador; pruebas)
    static constexpr int kTapSlot = 2;

signals:
    void settingsChanged();
    void activeStyleChanged();
    void frameUpdated();
    void activeChanged();

private:
    void save();
    void onBeat();

    AudioEngine* m_engine;
    QPointer<DeckController> m_a, m_b;
    QPointer<Mixer> m_mixer;
    SpectrumAnalysis m_an;
    QTimer m_timer;
    QElapsedTimer m_clock;
    qint64 m_lastMs = 0;
    int m_viewers = 0;

    // Anillo de muestras mono escrito por el hilo de audio (sólo se lee lo más reciente).
    static constexpr size_t kRing = 8192;
    std::unique_ptr<std::atomic<float>[]> m_ring;
    std::atomic<size_t> m_head{0};
    std::vector<float> m_window;
    double m_rate = 48000;

    int m_style = 0, m_activeStyle = 0, m_effect = 0, m_mode = 0;
    bool m_autoCycle = true, m_showTitle = true;
    QString m_djName, m_title;
    double m_bpm = 0;
    int m_lastDeckBeat = -1000000, m_beatsInStyle = 0;
    double m_sinceBeat = 10;
};

} // namespace jx
