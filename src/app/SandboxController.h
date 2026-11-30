// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "DeckController.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
#include <memory>
#include <vector>

namespace jx {

class Mixer;

// Sandbox: ensaya la próxima mezcla en audífonos mientras el público sigue oyendo la de ahora.
//  · Al entrar, la salida principal queda «congelada»: los decks siguen sonando con los volúmenes, EQ,
//    filtro y crossfader de ese momento (los efectos no pasan al público).
//  · Dentro puedes mover todo, saltar, cargar otra pista… y sólo lo oyes tú.
//  · Al salir, cada deck vuelve a la pista, la posición y los controles que está oyendo el público.
class SandboxController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(int seconds READ seconds NOTIFY tick)
public:
    SandboxController(AudioEngine* engine, QList<DeckController*> decks, Mixer* mixer, QObject* parent = nullptr);

    bool active() const { return m_active; }
    int seconds() const { return m_active ? int(m_clock.elapsed() / 1000) : 0; }

    Q_INVOKABLE void enter();
    Q_INVOKABLE void exit();
    Q_INVOKABLE void toggle() { m_active ? exit() : enter(); }

signals:
    void activeChanged();
    void tick();

private:
    struct Snap {
        std::shared_ptr<Track> track;
        std::shared_ptr<StemData> stems;
        QVariantMap props;
        QVariantList stemOn;
    };
    AudioEngine* m_engine;
    QList<DeckController*> m_decks;
    Mixer* m_mixer;
    std::vector<Snap> m_snap;
    QVariantMap m_mixerProps;
    bool m_active = false;
    QElapsedTimer m_clock;
    QTimer m_timer;
};

} // namespace jx
