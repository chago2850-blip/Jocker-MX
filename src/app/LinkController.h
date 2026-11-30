// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QObject>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <chrono>
#include <functional>
#include <memory>

namespace jx {

class AudioEngine;
class DeckController;

// Ableton Link: tempo y fase compartidos por la red local con Ableton Live, otras apps de DJ, cajas de ritmos…
//  · «Jocker-MX manda» (modo 0): el deck que más suena marca el tempo y el compás de la sesión.
//  · «Seguir a Link» (modo 1): los decks con SYNC bloqueado siguen el tempo y la fase de la sesión.
class LinkController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY changed)
    Q_PROPERTY(int peers READ peers NOTIFY changed)
    Q_PROPERTY(double tempo READ tempo NOTIFY tempoChanged)
    Q_PROPERTY(double phase READ phase NOTIFY tempoChanged)          // 0..4 dentro del compás
public:
    LinkController(AudioEngine* engine, QList<DeckController*> decks, QObject* parent = nullptr);
    ~LinkController() override;

    static bool available();
    bool enabled() const { return m_enabled; }
    void setEnabled(bool on);
    int mode() const { return m_mode; }
    void setMode(int m);
    int peers() const { return m_peers; }
    double tempo() const { return m_tempo; }
    double phase() const { return m_phase; }

    Q_INVOKABLE void setSessionTempo(double bpm);   // cambiar el tempo de la sesión (lo ven todos)
    void tick();                                     // ~50 Hz mientras está activo

    // Pruebas: reloj propio (µs) en vez del de Link, para render sin tiempo real
    void setClock(std::function<std::chrono::microseconds()> fn) { m_clock = std::move(fn); }

signals:
    void changed();
    void tempoChanged();

private:
    DeckController* leader() const;
    std::chrono::microseconds now() const;

    struct Impl;
    std::unique_ptr<Impl> d;
    AudioEngine* m_engine;
    QList<DeckController*> m_decks;
    QTimer m_timer;
    std::function<std::chrono::microseconds()> m_clock;
    bool m_enabled = false;
    int m_mode = 0;
    int m_peers = 0;
    double m_tempo = 120.0, m_phase = 0.0;
    DeckController* m_lastLeader = nullptr;
    std::chrono::microseconds m_lastForce{0};
};

} // namespace jx
