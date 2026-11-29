// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "assistant/LyricsFinder.h"
#include "assistant/Suggester.h"

#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace jx {

class AutomixController;
class DeckController;
class LibraryModel;

// Asistente Jocker para la interfaz: qué tocar después (sin internet) y letras sincronizadas para karaoke.
class AssistantController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(QVariantList suggestions READ suggestions NOTIFY suggestionsChanged)
    Q_PROPERTY(QString basedOn READ basedOn NOTIFY suggestionsChanged)
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY settingsChanged)          // 0 mantener, 1 subir, 2 bajar
    Q_PROPERTY(bool autoFill READ autoFill WRITE setAutoFill NOTIFY settingsChanged)   // Automix sin fin
    Q_PROPERTY(QString lyricsStatus READ lyricsStatus NOTIFY lyricsChanged)
    Q_PROPERTY(bool lyricsBusy READ lyricsBusy NOTIFY lyricsChanged)
public:
    AssistantController(LibraryModel* library, AutomixController* automix, DeckController* a, DeckController* b,
                        QObject* parent = nullptr);

    QVariantList suggestions() const;
    QString basedOn() const { return m_basedOn; }
    int mode() const { return m_mode; }
    void setMode(int m);
    bool autoFill() const { return m_autoFill; }
    void setAutoFill(bool v);
    QString lyricsStatus() const { return m_lyricsStatus; }
    bool lyricsBusy() const { return m_finder.busy(); }

    Q_INVOKABLE void refresh();                 // recalcula (también vuelve a leer la biblioteca)
    Q_INVOKABLE void addNext(int row);          // al Automix, la siguiente
    Q_INVOKABLE void add(int row);              // al final del Automix
    Q_INVOKABLE void loadTo(int row, int deck); // 0 A, 1 B
    Q_INVOKABLE void findLyrics(int deck);      // busca la letra sincronizada de la pista del deck

    LyricsFinder& finder() { return m_finder; }
    void setLibrary(const QVector<SuggestTrack>& tracks);   // pruebas
    int fillAutomix();                                       // devuelve cuántas añadió

signals:
    void suggestionsChanged();
    void settingsChanged();
    void lyricsChanged();

private:
    void loadLibrary();
    DeckController* reference() const;
    void scheduleRefresh() { m_debounce.start(); }

    LibraryModel* m_library;
    AutomixController* m_automix;
    DeckController* m_a;
    DeckController* m_b;
    LyricsFinder m_finder;
    QVector<SuggestTrack> m_tracks;
    bool m_libLoaded = false, m_fixedLib = false;
    QVector<Suggestion> m_sugs;
    QString m_basedOn, m_lyricsStatus;
    int m_mode = 0;
    bool m_autoFill = false;
    QTimer m_debounce;
};

} // namespace jx
