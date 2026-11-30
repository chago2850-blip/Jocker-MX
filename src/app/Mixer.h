// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "DeckController.h"
#include "engine/AudioEngine.h"

#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace jx {

// Sección maestra del mezclador + información del dispositivo. Impulsa el refresco de la UI.
class Mixer : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(double crossfader READ crossfader WRITE setCrossfader NOTIFY changed)
    Q_PROPERTY(int crossfaderCurve READ crossfaderCurve WRITE setCrossfaderCurve NOTIFY changed)   // 0 suave, 1 mezcla larga, 2 corte
    Q_PROPERTY(QStringList curveNames READ curveNames CONSTANT)
    Q_PROPERTY(int deckCount READ deckCount NOTIFY changed)              // decks en uso: de 2 a 99
    Q_PROPERTY(int savedDeckCount READ savedDeckCount NOTIFY changed)    // los pedidos (si son más que los creados, al reiniciar)
    Q_PROPERTY(int createdDecks READ createdDecks CONSTANT)
    Q_PROPERTY(QVariantList decks READ deckList CONSTANT)                // todos los decks creados (índice → deck)
    // Cada lado del controlador/pantalla muestra uno de sus decks: izquierda A, C, E…; derecha B, D, F…
    Q_PROPERTY(int leftDeck READ leftDeck NOTIFY layersChanged)
    Q_PROPERTY(int rightDeck READ rightDeck NOTIFY layersChanged)
    Q_PROPERTY(bool layerC READ layerC WRITE setLayerC NOTIFY layersChanged)   // compatibilidad: el lado izquierdo muestra C
    Q_PROPERTY(bool layerD READ layerD WRITE setLayerD NOTIFY layersChanged)   // el lado derecho muestra D
    Q_PROPERTY(bool externalMixer READ externalMixer WRITE setExternalMixer NOTIFY changed)   // cada deck a su propia salida
    Q_PROPERTY(bool externalMixerAvailable READ externalMixerAvailable NOTIFY audioChanged)
    Q_PROPERTY(double masterVolume READ masterVolume WRITE setMasterVolume NOTIFY changed)
    Q_PROPERTY(double cueMix READ cueMix WRITE setCueMix NOTIFY changed)
    Q_PROPERTY(double headphoneVolume READ headphoneVolume WRITE setHeadphoneVolume NOTIFY changed)
    Q_PROPERTY(bool splitCue READ splitCue WRITE setSplitCue NOTIFY changed)
    Q_PROPERTY(double levelL READ levelL NOTIFY levelsChanged)
    Q_PROPERTY(double levelR READ levelR NOTIFY levelsChanged)
    Q_PROPERTY(bool limiting READ limiting NOTIFY levelsChanged)
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY audioChanged)
    Q_PROPERTY(QString backend READ backend NOTIFY audioChanged)
    Q_PROPERTY(double sampleRate READ sampleRate NOTIFY audioChanged)
    Q_PROPERTY(int outputChannels READ outputChannels NOTIFY audioChanged)
    Q_PROPERTY(double latencyMs READ latencyMs NOTIFY audioChanged)
    Q_PROPERTY(bool noAudioDevice READ noAudioDevice NOTIFY audioChanged)
    Q_PROPERTY(bool headphonesAvailable READ headphonesAvailable NOTIFY audioChanged)

public:
    Mixer(AudioEngine* engine, QList<DeckController*> decks, QObject* parent = nullptr);

    double crossfader() const { return m_engine->crossfader.load(); }
    void setCrossfader(double v) { m_engine->crossfader.store(static_cast<float>(std::clamp(v, -1.0, 1.0))); emit changed(); }
    int crossfaderCurve() const { return m_engine->xfCurve.load(); }
    void setCrossfaderCurve(int c);
    QStringList curveNames() const;
    static constexpr int kMaxDecks = 99;
    int deckCount() const { return m_deckCount; }
    int savedDeckCount() const { return m_savedDeckCount; }
    int createdDecks() const { return int(m_decks.size()); }
    QVariantList deckList() const;
    static int savedDecksSetting();                        // cuántos decks crear al arrancar
    Q_INVOKABLE void setDeckCount(int n);
    int leftDeck() const { return sideDeck(0); }
    int rightDeck() const { return sideDeck(1); }
    Q_INVOKABLE void selectDeck(int index);                // lo pone en su lado (los pares a la izquierda)
    Q_INVOKABLE void stepDeck(int side, int dir);          // siguiente/anterior deck de ese lado
    Q_INVOKABLE QVariantList sideDecks(int side) const;    // decks en uso de un lado
    Q_INVOKABLE QVariantList scanPlugins(const QString& extraDir = QString()) const;   // efectos CLAP instalados [{path, id, name, vendor}]
    Q_INVOKABLE QStringList pluginFolders() const;
    Q_PROPERTY(QStringList audioDevices READ audioDevices NOTIFY audioChanged)
    Q_PROPERTY(int audioPeriod READ audioPeriod NOTIFY audioChanged)            // cuadros por bloque (latencia)
    QStringList audioDevices() const { return m_audioDevices; }
    int audioPeriod() const;
    Q_INVOKABLE void refreshAudioDevices();
    Q_INVOKABLE bool setAudioOutput(const QString& device, int period);         // cambia de tarjeta al momento y lo recuerda
    bool layerC() const { return sideDeck(0) == 2; }
    void setLayerC(bool v) { selectDeck(v ? 2 : 0); }
    bool layerD() const { return sideDeck(1) == 3; }
    void setLayerD(bool v) { selectDeck(v ? 3 : 1); }
    // Deck que controla un lado (0 izquierda, 1 derecha)
    int sideDeck(int side) const {
        const int i = m_side[side & 1];
        return i < m_deckCount && i < int(m_decks.size()) && (i & 1) == (side & 1) ? i : (side & 1);
    }
    bool externalMixer() const { return m_engine->externalMixer.load(); }
    void setExternalMixer(bool v);
    bool externalMixerAvailable() const { return m_engine->outputChannels() >= 4; }
    double masterVolume() const { return m_engine->masterVolume.load(); }
    void setMasterVolume(double v) { m_engine->masterVolume.store(static_cast<float>(std::clamp(v, 0.0, 1.0))); emit changed(); }
    double cueMix() const { return m_engine->cueMix.load(); }
    void setCueMix(double v) { m_engine->cueMix.store(static_cast<float>(std::clamp(v, 0.0, 1.0))); emit changed(); }
    double headphoneVolume() const { return m_engine->headphoneVolume.load(); }
    void setHeadphoneVolume(double v) { m_engine->headphoneVolume.store(static_cast<float>(std::clamp(v, 0.0, 1.0))); emit changed(); }
    bool splitCue() const { return m_engine->splitCue.load(); }
    void setSplitCue(bool b) { m_engine->splitCue.store(b); emit changed(); }

    double levelL() const { return m_l; }
    double levelR() const { return m_r; }
    bool limiting() const { return m_limiting; }
    QString deviceName() const { return m_engine->deviceName(); }
    QString backend() const { return m_engine->backendName(); }
    double sampleRate() const { return m_engine->sampleRate(); }
    int outputChannels() const { return m_engine->outputChannels(); }
    double latencyMs() const { return 1000.0 * m_engine->blockSize() / m_engine->sampleRate(); }
    bool noAudioDevice() const { return m_engine->isNullDevice(); }
    bool headphonesAvailable() const { return m_engine->outputChannels() >= 4; }

signals:
    void changed();
    void levelsChanged();
    void layersChanged();
    void audioChanged();

private:
    void tick();
    AudioEngine* m_engine;
    QList<DeckController*> m_decks;
    QTimer m_timer;
    double m_l = 0, m_r = 0;
    bool m_limiting = false;
    int m_deckCount = 2, m_savedDeckCount = 2;
    QStringList m_audioDevices;
    int m_side[2] = {0, 1};
};

} // namespace jx
