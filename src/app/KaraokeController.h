// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

namespace jx {

class DeckController;
class Mixer;

// Rotación de cantantes: cada turno tiene nombre, canción y tono (semitonos).
// «Siguiente cantante» carga la canción en el deck libre desde el principio y aplica su tono.
class KaraokeController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(QVariantList singers READ singers NOTIFY singersChanged)   // [{name, path, title, artist, key, karaoke}]
    Q_PROPERTY(QString currentName READ currentName NOTIFY currentChanged)
    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY currentChanged)
    Q_PROPERTY(int karaokeDeck READ karaokeDeck NOTIFY currentChanged)   // -1 ninguno, 0 A, 1 B
    Q_PROPERTY(bool autoPlay READ autoPlay WRITE setAutoPlay NOTIFY settingsChanged)
    Q_PROPERTY(int sungCount READ sungCount NOTIFY currentChanged)
    // Música de fondo entre cantantes: una lista de reproducción que suena sola cuando nadie canta
    Q_PROPERTY(bool bgEnabled READ bgEnabled WRITE setBgEnabled NOTIFY settingsChanged)
    Q_PROPERTY(qint64 bgPlaylist READ bgPlaylist WRITE setBgPlaylist NOTIFY settingsChanged)
    Q_PROPERTY(double bgVolume READ bgVolume WRITE setBgVolume NOTIFY settingsChanged)
    Q_PROPERTY(bool bgPlaying READ bgPlaying NOTIFY bgChanged)
    Q_PROPERTY(QString bgTitle READ bgTitle NOTIFY bgChanged)
    Q_PROPERTY(QString bgStatus READ bgStatus NOTIFY bgChanged)

public:
    KaraokeController(DeckController* a, DeckController* b, Mixer* mixer, QObject* parent = nullptr);

    QVariantList singers() const;
    QString currentName() const { return m_currentName; }
    QString currentTitle() const { return m_currentTitle; }
    int karaokeDeck() const { return m_deck; }
    bool autoPlay() const { return m_autoPlay; }
    void setAutoPlay(bool on);
    int sungCount() const { return m_sung; }
    int count() const { return int(m_list.size()); }
    bool bgEnabled() const { return m_bgEnabled; }
    void setBgEnabled(bool on);
    qint64 bgPlaylist() const { return m_bgPlaylist; }
    void setBgPlaylist(qint64 id);
    double bgVolume() const { return m_bgVolume; }
    void setBgVolume(double v);
    bool bgPlaying() const { return m_bg != Bg::Off; }
    QString bgTitle() const { return m_bgTitle; }
    QString bgStatus() const;
    int bgDeck() const { return m_bgDeck; }
    void poll();                            // revisa la música de fondo (cada 250 ms; público para pruebas)

    static constexpr int kIdleMs = 1500, kFadeInMs = 2000, kFadeOutMs = 2500;

    Q_INVOKABLE void addSinger(const QString& name, const QString& path, int key = 0);
    Q_INVOKABLE void removeSinger(int i);
    Q_INVOKABLE void moveSinger(int from, int to);
    Q_INVOKABLE void setSingerKey(int i, int key);
    Q_INVOKABLE void setSingerName(int i, const QString& name);
    Q_INVOKABLE bool startNext();          // carga el siguiente turno; false si no hay
    Q_INVOKABLE void clear();
    Q_INVOKABLE static bool hasKaraokeFiles(const QString& audioPath);   // ¿tiene .cdg o .lrc al lado, o es .kar?
    Q_INVOKABLE void startBackground();    // música de fondo ya (en el deck libre)
    Q_INVOKABLE void stopBackground();     // bajarla con fundido y parar

signals:
    void singersChanged();
    void currentChanged();
    void settingsChanged();
    void bgChanged();

private:
    struct Singer { QString name, path; int key = 0; };
    void save();
    DeckController* deck(int i) const;

    DeckController* m_a;
    DeckController* m_b;
    Mixer* m_mixer;
    QList<Singer> m_list;
    QString m_currentName, m_currentTitle;
    int m_deck = -1;
    bool m_autoPlay = false;
    int m_sung = 0;
    QMetaObject::Connection m_pending;

    enum class Bg { Off, Loading, FadeIn, Playing, FadeOut };
    void loadBackground(int deck);
    void setBg(Bg s);
    Bg m_bg = Bg::Off;
    bool m_bgEnabled = false;
    qint64 m_bgPlaylist = 0;
    double m_bgVolume = 0.6, m_bgPrevVolume = 1.0, m_bgFadeFrom = 0;
    int m_bgDeck = -1, m_bgIndex = 0, m_xfPending = -1;
    QString m_bgTitle, m_bgError;
    QElapsedTimer m_bgClock, m_idle;
    QTimer m_timer;
    QMetaObject::Connection m_bgPending;
};

} // namespace jx
