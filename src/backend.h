#pragma once

#include "models.h"
#include "scanner.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QUrl>
#include <QStringList>
#include <QVariantList>
#include <QStringList>

class AudioEngine;
class FilePicker;
class QWindow;

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject *folderModel READ folderModel CONSTANT)
    Q_PROPERTY(QObject *libraryModel READ libraryModel CONSTANT)
    Q_PROPERTY(QObject *queueModel READ queueModel CONSTANT)

    Q_PROPERTY(QStringList rootFolders READ rootFolders NOTIFY rootFoldersChanged)
    Q_PROPERTY(QString selectedFolder READ selectedFolder NOTIFY selectedFolderChanged)
    Q_PROPERTY(QString selectedFolderName READ selectedFolderName NOTIFY selectedFolderChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY searchQueryChanged)
    Q_PROPERTY(QString libraryColumnOrder READ libraryColumnOrder WRITE setLibraryColumnOrder NOTIFY libraryColumnOrderChanged)
    Q_PROPERTY(QString libraryColumnWidths READ libraryColumnWidths WRITE setLibraryColumnWidths NOTIFY libraryColumnWidthsChanged)
    Q_PROPERTY(int totalTrackCount READ totalTrackCount NOTIFY libraryChanged)
    Q_PROPERTY(int filteredTrackCount READ filteredTrackCount NOTIFY libraryChanged)
    Q_PROPERTY(int queueCount READ queueCount NOTIFY queueChanged)
    Q_PROPERTY(int currentQueueIndex READ currentQueueIndex NOTIFY playbackChanged)

    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY currentTrackChanged)
    Q_PROPERTY(QString currentArtist READ currentArtist NOTIFY currentTrackChanged)
    Q_PROPERTY(QString currentAlbum READ currentAlbum NOTIFY currentTrackChanged)
    Q_PROPERTY(QString currentPath READ currentPath NOTIFY currentTrackChanged)
    Q_PROPERTY(QUrl currentCoverArtUrl READ currentCoverArtUrl NOTIFY currentTrackChanged)
    Q_PROPERTY(QString coverColor READ coverColor NOTIFY currentTrackChanged)
    Q_PROPERTY(QStringList currentLyricsLines READ currentLyricsLines NOTIFY lyricsChanged)
    Q_PROPERTY(int currentLyricIndex READ currentLyricIndex NOTIFY lyricsChanged)
    Q_PROPERTY(QVariantList visualizerLevels READ visualizerLevels NOTIFY visualizerLevelsChanged)
    Q_PROPERTY(bool hasCurrentTrack READ hasCurrentTrack NOTIFY currentTrackChanged)

    Q_PROPERTY(bool playing READ playing NOTIFY playbackChanged)
    Q_PROPERTY(qint64 positionMs READ positionMs NOTIFY positionChanged)
    Q_PROPERTY(qint64 durationMs READ durationMs NOTIFY durationChanged)
    Q_PROPERTY(QString positionText READ positionText NOTIFY positionChanged)
    Q_PROPERTY(QString durationText READ durationText NOTIFY durationChanged)

    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted NOTIFY volumeChanged)
    Q_PROPERTY(bool shuffle READ shuffle NOTIFY modeChanged)
    Q_PROPERTY(int repeatMode READ repeatMode NOTIFY modeChanged)

    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(int scanDone READ scanDone NOTIFY scanningChanged)
    Q_PROPERTY(int scanTotal READ scanTotal NOTIFY scanningChanged)
    Q_PROPERTY(QString statusError READ statusError NOTIFY statusErrorChanged)
    Q_PROPERTY(QString mediaToolsNotice READ mediaToolsNotice NOTIFY rootFoldersChanged)

public:
    enum RepeatMode {
        RepeatOff = 0,
        RepeatAll = 1,
        RepeatOne = 2,
    };
    Q_ENUM(RepeatMode)

    static QString resolveMediaTool(const QString &name);
    explicit Backend(AudioEngine *audio = nullptr,
                     FilePicker *picker = nullptr,
                     const QString &stateFile = {},
                     const QStringList &initialRoots = {},
                     bool autoDefaultMusicFolder = true,
                     const QString &ffprobeExecutable = {},
                     QObject *parent = nullptr);
    ~Backend() override;

    QObject *folderModel() { return &m_folderModel; }
    QObject *libraryModel() { return &m_libraryModel; }
    QObject *queueModel() { return &m_queueModel; }

    QStringList rootFolders() const { return m_rootFolders; }
    QString selectedFolder() const { return m_selectedFolder; }
    QString selectedFolderName() const;
    QString searchQuery() const { return m_searchQuery; }
    void setSearchQuery(const QString &query);
    QString libraryColumnOrder() const { return m_libraryColumnOrder; }
    void setLibraryColumnOrder(const QString &order);
    QString libraryColumnWidths() const { return m_libraryColumnWidths; }
    void setLibraryColumnWidths(const QString &widths);

    int totalTrackCount() const { return m_libraryModel.totalCount(); }
    int filteredTrackCount() const { return m_libraryModel.filteredCount(); }
    int queueCount() const { return m_queueModel.count(); }
    int currentQueueIndex() const { return m_queueModel.currentIndex(); }

    QString currentTitle() const;
    QString currentArtist() const;
    QString currentAlbum() const;
    QString currentPath() const;
    QUrl currentCoverArtUrl() const;
    QString coverColor() const;
    QStringList currentLyricsLines() const;
    int currentLyricIndex() const;
    QVariantList visualizerLevels() const { return m_visualizerLevels; }
    bool hasCurrentTrack() const;

    bool playing() const { return m_playing; }
    qint64 positionMs() const { return m_positionMs; }
    qint64 durationMs() const { return m_durationMs; }
    QString positionText() const { return formatDuration(m_positionMs); }
    QString durationText() const { return formatDuration(m_durationMs); }

    double volume() const { return m_volume; }
    void setVolume(double volume);
    bool muted() const { return m_muted; }
    bool shuffle() const { return m_shuffle; }
    int repeatMode() const { return m_repeatMode; }

    bool scanning() const { return m_scanning; }
    int scanDone() const { return m_scanDone; }
    int scanTotal() const { return m_scanTotal; }
    QString statusError() const { return m_statusError; }
    QString mediaToolsNotice() const;

    Q_INVOKABLE void chooseMusicFolder();
    Q_INVOKABLE void addRootFolder(const QString &path);
    Q_INVOKABLE void removeRootFolder(const QString &path);
    Q_INVOKABLE void rescan();

    Q_INVOKABLE void selectFolderRow(int row);
    Q_INVOKABLE void toggleFolderExpanded(int row);
    Q_INVOKABLE void expandFolder(int row);
    Q_INVOKABLE void collapseFolder(int row);

    Q_INVOKABLE void playLibraryRow(int row);
    Q_INVOKABLE void playAllFiltered();
    Q_INVOKABLE void enqueueLibraryRow(int row);
    Q_INVOKABLE void dequeueLibraryRow(int row);
    Q_INVOKABLE int queueRowForPath(const QString &path) const;
    Q_INVOKABLE QVariantList queueRowsForPath(const QString &path) const;
    Q_INVOKABLE void dequeueTrackPath(const QString &path);
    Q_INVOKABLE void dequeueTrackPaths(const QStringList &paths);
    Q_INVOKABLE QStringList enqueueMissingAlbumForQueueRow(int row);
    Q_INVOKABLE void enqueueTrackPath(const QString &path);
    Q_INVOKABLE void enqueueTrackAtQueuePosition(const QString &path, int queuePosition);
    Q_INVOKABLE void enqueueTrackPathsAtQueuePosition(const QStringList &paths, int queuePosition);
    Q_INVOKABLE void enqueueAllFiltered();
    Q_INVOKABLE void playAlbumFromLibraryPath(const QString &path);
    Q_INVOKABLE void enqueueAlbumAtQueuePosition(const QString &path, int queuePosition);
    Q_INVOKABLE void playFolderRow(int row);
    Q_INVOKABLE void enqueueFolderRow(int row);

    Q_INVOKABLE void playQueueRow(int row);
    Q_INVOKABLE void togglePlayQueueRow(int row);
    Q_INVOKABLE void removeQueueRow(int row);
    Q_INVOKABLE void duplicateQueueRow(int row);
    Q_INVOKABLE void moveQueueRow(int from, int to);
    Q_INVOKABLE void clearQueue();

    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void nextTrack();
    Q_INVOKABLE void previousTrack();
    Q_INVOKABLE void seek(qint64 positionMs);
    Q_INVOKABLE void toggleShuffle();
    Q_INVOKABLE void cycleRepeat();
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void clearError();

signals:
    void rootFoldersChanged();
    void selectedFolderChanged();
    void searchQueryChanged();
    void libraryColumnOrderChanged();
    void libraryColumnWidthsChanged();
    void libraryChanged();
    void queueChanged();
    void currentTrackChanged();
    void playbackChanged();
    void positionChanged();
    void lyricsChanged();
    void visualizerLevelsChanged();
    void durationChanged();
    void volumeChanged();
    void modeChanged();
    void scanningChanged();
    void statusErrorChanged();

private slots:
    void onDiscoveryReady(quint64 generation, const QList<Track> &tracks);
    void onMetadataBatch(quint64 generation, const QList<Track> &tracks, int done, int total);
    void onScanFinished(quint64 generation);
    void onMediaEnded();

private:
    void startActiveTrack(int queueIndex);
    void loadState(bool allowDefaultMusicFolder, const QStringList &overrideRoots);
    void saveState() const;
    void setStatusError(const QString &error);
    int pickNextShuffleIndex() const;
    void updateDurationFromCurrentTrack();

    AudioEngine *m_audio = nullptr;
    FilePicker *m_picker = nullptr;
    LibraryScanner m_scanner;
    FolderTreeModel m_folderModel;
    LibraryModel m_libraryModel;
    QueueModel m_queueModel;

    QString m_stateFile;
    QString m_ffprobe;
    QString m_ffmpeg;
    bool m_ffprobeAvailable = false;
    QStringList m_rootFolders;
    QString m_selectedFolder;
    QString m_searchQuery;
    QString m_libraryColumnOrder = QStringLiteral("trackNumber,artist,title,album,year");
    QString m_libraryColumnWidths = QStringLiteral("{}");

    bool m_playing = false;
    bool m_audioLoadedForCurrent = false;
    qint64 m_positionMs = 0;
    qint64 m_durationMs = 0;
    double m_volume = 0.85;
    bool m_muted = false;
    bool m_shuffle = false;
    int m_repeatMode = RepeatOff;
    QList<int> m_shuffleHistory;

    quint64 m_activeScanGen = 0;
    bool m_scanning = false;
    int m_scanDone = 0;
    int m_scanTotal = 0;
    QString m_statusError;
    QVariantList m_visualizerLevels{0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
                                    0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    mutable QHash<QString, QString> m_coverColorCache;
};
