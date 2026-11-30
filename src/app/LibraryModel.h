// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/LibraryDb.h"

#include <QAbstractListModel>
#include <QFutureWatcher>
#include <QTimer>
#include <QtQml/qqmlregistration.h>
#include <atomic>

namespace jx {

// Navegador de música respaldado por la biblioteca SQLite.
class LibraryModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Lo crea la aplicación")
    Q_PROPERTY(QString folder READ folder WRITE setFolder NOTIFY folderChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(int view READ view WRITE setView NOTIFY viewChanged)   // 0 todas, 1 historial, 2 más tocadas, 3 recientes, 4 lista, 5 carpeta inteligente
    Q_PROPERTY(QString sortKey READ sortKey NOTIFY sortChanged)
    Q_PROPERTY(bool ascending READ ascending NOTIFY sortChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int count READ rowCountQml NOTIFY countsChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(int scanned READ scanned NOTIFY scanProgress)
    Q_PROPERTY(bool analyzing READ analyzing NOTIFY analysisChanged)
    Q_PROPERTY(int analyzedCount READ analyzedCount NOTIFY analysisChanged)
    Q_PROPERTY(int analysisTotal READ analysisTotal NOTIFY analysisChanged)
    Q_PROPERTY(qint64 playlistId READ playlistId WRITE setPlaylistId NOTIFY viewChanged)   // vista 4
    Q_PROPERTY(QVariantList playlists READ playlists NOTIFY playlistsChanged)              // [{id, name, count}]
    Q_PROPERTY(qint64 smartFolderId READ smartFolderId WRITE setSmartFolderId NOTIFY viewChanged)   // vista 5
    Q_PROPERTY(QVariantList smartFolders READ smartFolders NOTIFY playlistsChanged)        // [{id, name, rule}]
    Q_PROPERTY(bool importing READ importing NOTIFY importChanged)
    Q_PROPERTY(QString importMessage READ importMessage NOTIFY importChanged)

public:
    enum Roles {
        PathRole = Qt::UserRole + 1, TitleRole, ArtistRole, AlbumRole, GenreRole, KeyRole, BpmRole,
        DurationRole, FormatRole, PlaysRole, LastPlayedRole, FileNameRole, KaraokeRole
    };

    explicit LibraryModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString folder() const { return m_folder; }
    void setFolder(const QString& f);
    QString filter() const { return m_filter; }
    void setFilter(const QString& f);
    int view() const { return m_view; }
    void setView(int v);
    QString sortKey() const { return m_sortKey; }
    bool ascending() const { return m_asc; }
    int totalCount() const { return m_total; }
    int rowCountQml() const { return static_cast<int>(m_rows.size()); }
    bool scanning() const { return m_scanning; }
    int scanned() const { return m_scannedCount.load(); }
    bool analyzing() const { return m_analyzing; }
    int analyzedCount() const { return m_analyzedCount.load(); }
    int analysisTotal() const { return m_analysisTotal; }
    qint64 playlistId() const { return m_playlistId; }
    void setPlaylistId(qint64 id);
    QVariantList playlists() const { return m_playlists; }
    qint64 smartFolderId() const { return m_smartId; }
    void setSmartFolderId(qint64 id);
    QVariantList smartFolders() const { return m_smartFolders; }
    bool importing() const { return m_importing; }
    QString importMessage() const { return m_importMessage; }

    // Carpetas inteligentes
    Q_INVOKABLE qint64 saveSmartFolder(qint64 id, const QString& name, const QString& rule);
    Q_INVOKABLE void deleteSmartFolder(qint64 id);
    Q_INVOKABLE QString smartRule(qint64 id) const { return LibraryDb::smartRule(id); }
    // Importar de Rekordbox (.xml), Traktor (.nml) o Serato (carpeta _Serato_), en segundo plano
    Q_INVOKABLE void importFrom(const QString& pathOrUrl, bool overwrite = false);
    Q_INVOKABLE QStringList importSources() const;

    Q_INVOKABLE QStringList visiblePaths() const;            // pistas visibles, en orden
    Q_INVOKABLE qint64 createPlaylist(const QString& name, const QStringList& paths = {});
    Q_INVOKABLE void renamePlaylist(qint64 id, const QString& name);
    Q_INVOKABLE void deletePlaylist(qint64 id);
    Q_INVOKABLE void addToPlaylist(qint64 id, const QStringList& paths);
    Q_INVOKABLE void removeFromPlaylist(int row);            // en la vista de lista
    Q_INVOKABLE void movePlaylistItem(int from, int to);     // en la vista de lista
    Q_INVOKABLE QStringList playlistPaths(qint64 id) const;

    Q_INVOKABLE QString pathAt(int row) const;
    Q_INVOKABLE void rescan();
    Q_INVOKABLE void sortBy(const QString& key);
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void analyzeAll();       // analiza BPM, tonalidad y duración de las pistas pendientes
    Q_INVOKABLE void cancelAnalysis() { m_cancelAnalysis = true; }

public slots:
    void setAnalysis(const QString& path, double bpm, const QString& key);
    void onPlayed(const QString& path);

signals:
    void folderChanged();
    void filterChanged();
    void viewChanged();
    void sortChanged();
    void countsChanged();
    void scanningChanged();
    void scanProgress();
    void analysisChanged();
    void playlistsChanged();
    void importChanged();
    void importFinished(bool ok, const QString& message);

private:
    QString m_folder, m_filter;
    int m_view = 0;
    QString m_sortKey = QStringLiteral("artist");
    bool m_asc = true;
    QList<TrackRow> m_rows;
    int m_total = 0;
    bool m_scanning = false;
    std::atomic<int> m_scannedCount{0};
    QFutureWatcher<void> m_watcher;
    QTimer m_filterDebounce, m_progressTimer;
    QFutureWatcher<void> m_analysisWatcher;
    bool m_analyzing = false;
    std::atomic<int> m_analyzedCount{0};
    int m_analysisTotal = 0;
    std::atomic<bool> m_cancelAnalysis{false};
    qint64 m_playlistId = 0;
    mutable QHash<QString, bool> m_karaokeCache;   // ¿tiene .cdg/.lrc al lado? (sólo filas visibles)
    QVariantList m_playlists, m_smartFolders;
    qint64 m_smartId = 0;
    bool m_importing = false;
    QString m_importMessage;
    void reloadPlaylists();
};

} // namespace jx
