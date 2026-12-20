#pragma once

#include "track.h"

#include <QAbstractListModel>
#include <QHash>
#include <QList>
#include <QSet>
#include <QStringList>

class FolderTreeModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QString selectedPath READ selectedPath NOTIFY selectionChanged)
    Q_PROPERTY(int selectedRow READ selectedRow NOTIFY selectionChanged)

public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        PathRole,
        DepthRole,
        ExpandedRole,
        HasChildrenRole,
        TrackCountRole,
        IsRootAllRole,
        IsRootFolderRole,
        SelectedRole
    };

    explicit FolderTreeModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setTreeData(const QStringList &roots, const QList<Track> &tracks);
    void setSelectedPath(const QString &path);
    QString selectedPath() const { return m_selectedPath; }
    int selectedRow() const;

    Q_INVOKABLE void toggleExpand(int row);
    Q_INVOKABLE void expand(int row);
    Q_INVOKABLE void collapse(int row);

    QString pathAt(int row) const;
    bool isRootAllAt(int row) const;
    Q_INVOKABLE bool hasChildrenAt(int row) const;
    Q_INVOKABLE bool isExpandedAt(int row) const;
    Q_INVOKABLE int parentRowAt(int row) const;
    int rowForPath(const QString &path) const;

signals:
    void selectionChanged();

private:
    struct TreeNode {
        QString name;
        QString path;
        int depth = 0;
        int trackCount = 0;
        bool isRootAll = false;
        bool isRootFolder = false;
        QList<int> children;
    };

    struct VisibleRow {
        int nodeIndex = -1;
    };

    void rebuildVisible();
    void appendVisibleSubtree(int nodeIndex);
    int visibleSubtreeSize(int nodeIndex) const;

    QList<TreeNode> m_nodes;
    QList<int> m_topNodes;
    QList<VisibleRow> m_visible;
    QSet<QString> m_expandedPaths;
    QString m_selectedPath;
    int m_totalTracks = 0;
};

class LibraryModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int filteredCount READ filteredCount NOTIFY countsChanged)
    // Pixel metrics shared with Main.qml so the library ListView's cacheBuffer
    // can cover the whole content and its contentHeight stays exact.
    Q_PROPERTY(int trackStripHeight READ trackStripHeight CONSTANT)
    Q_PROPERTY(int albumHeaderHeight READ albumHeaderHeight CONSTANT)
    Q_PROPERTY(int rowSpacing READ rowSpacing CONSTANT)
    Q_PROPERTY(qreal contentHeightPx READ contentHeightPx NOTIFY contentHeightPxChanged)

public:
    enum Roles {
        PathRole = Qt::UserRole + 1,
        TitleRole,
        ArtistRole,
        AlbumRole,
        FolderRole,
        SubtitleRole,
        DurationMsRole,
        DurationTextRole,
        TrackNumberRole,
        YearRole,
        AlbumHeaderRole,
        AlbumArtistRole,
        AlbumVariousArtistsRole,
        AlbumTitleRole,
        AlbumYearRole,
        AlbumTrackCountRole,
        AlbumDurationTextRole,
        AlbumBitrateKbpsRole,
        AlbumFormatsRole,
        AlbumSizeBytesRole,
        AlbumCoverUrlRole
    };

    explicit LibraryModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setTracks(const QList<Track> &tracks);
    void updateTracks(const QList<Track> &updated);
    void setFilter(const QString &folderPath, const QString &searchQuery);

    int totalCount() const { return m_allTracks.size(); }
    int filteredCount() const { return m_filtered.size(); }
    int trackStripHeight() const { return 42; }
    int albumHeaderHeight() const { return 120; }
    int rowSpacing() const { return 2; }
    qreal contentHeightPx() const { return m_contentHeightPx; }
    Track trackAt(int row) const;
    Q_INVOKABLE QString pathAtRow(int row) const;
    Q_INVOKABLE int rowForPath(const QString &path) const;
    Q_INVOKABLE bool albumHeaderAtRow(int row) const;
    Q_INVOKABLE int albumFirstRowFor(int row) const;
    Q_INVOKABLE int albumLastRowFor(int row) const;
    Q_INVOKABLE QVariantList artistPathsForRow(int row) const;
    Track trackForPath(const QString &path) const;
    QList<Track> tracksForAlbumPath(const QString &path) const;
    QList<Track> filteredTracks() const;
    QList<Track> tracksInFolder(const QString &folderPath) const;
    QHash<QString, Track> cachedTracksByPath() const;

signals:
    void countsChanged();
    void contentHeightPxChanged();

private:
    void refilter();
    void rebuildAlbumSummaries();
    static QString albumGroupKey(const Track &track);
    static void sortTracksForLibrary(QList<Track> &tracks);
    static bool matchesFolder(const Track &track, const QString &folderPath);
    static bool matchesSearch(const Track &track, const QStringList &terms);
    static QString subtitleFor(const Track &track);

    QList<Track> m_allTracks;
    struct AlbumSummary {
        QString artist;
        QString album;
        QString coverArtPath;
        QSet<QString> artists;
        QSet<QString> formats;
        int year = 0;
        int trackCount = 0;
        qint64 durationMs = 0;
        qint64 sizeBytes = 0;
        qint64 bitrateDurationSum = 0;
        qint64 bitrateDurationMs = 0;
        qint64 bitrateSum = 0;
        int bitrateCount = 0;
    };
    QHash<QString, AlbumSummary> m_albumSummaries;
    QHash<QString, int> m_indexByPath;
    QList<int> m_filtered;
    QString m_folderFilter;
    QString m_searchQuery;
    qreal m_contentHeightPx = 0;
};

class QueueModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentIndexChanged)

public:
    enum Roles {
        PathRole = Qt::UserRole + 1,
        TitleRole,
        ArtistRole,
        AlbumRole,
        SubtitleRole,
        DurationMsRole,
        DurationTextRole,
        CurrentRole,
        CoverArtUrlRole
    };

    explicit QueueModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_tracks.size(); }
    int currentIndex() const { return m_currentIndex; }
    Track trackAt(int index) const;
    const QList<Track> &tracks() const { return m_tracks; }

    void setQueue(const QList<Track> &tracks, int currentIndex);
    void appendTracks(const QList<Track> &tracks);
    void insertTracks(int row, const QList<Track> &tracks);
    void setCurrentIndex(int index);
    bool removeAt(int index);
    bool moveItem(int from, int to);
    void clear();
    void updateTracks(const QHash<QString, Track> &byPath);

signals:
    void countChanged();
    void currentIndexChanged();

private:
    static QString subtitleFor(const Track &track);

    QList<Track> m_tracks;
    int m_currentIndex = -1;
};
