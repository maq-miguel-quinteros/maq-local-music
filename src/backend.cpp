#include "backend.h"

#include "audioengine.h"
#include "filepicker.h"
#include "qtaudioengine.h"

#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QWindow>
#include <algorithm>

namespace {

QString cleanDir(const QString &path) {
    QString cleaned = QDir::cleanPath(path);
    while (cleaned.size() > 1 && cleaned.endsWith(QLatin1Char('/')))
        cleaned.chop(1);
    return cleaned;
}

QString bundledExecutableCandidate(const QString &baseDir, const QString &name) {
    QString candidate = baseDir + QLatin1Char('/') + name;
#ifdef Q_OS_WIN
    candidate += QStringLiteral(".exe");
#endif
    const QFileInfo info(candidate);
    return info.isFile() && info.isExecutable() ? QDir::cleanPath(info.absoluteFilePath()) : QString();
}

QJsonObject trackToJson(const Track &t) {
    QJsonObject o;
    o.insert(QStringLiteral("path"), t.path);
    o.insert(QStringLiteral("folder"), t.folder);
    o.insert(QStringLiteral("title"), t.title);
    o.insert(QStringLiteral("artist"), t.artist);
    o.insert(QStringLiteral("albumArtist"), t.albumArtist);
    o.insert(QStringLiteral("album"), t.album);
    o.insert(QStringLiteral("lyrics"), t.lyrics);
    o.insert(QStringLiteral("codecName"), t.codecName);
    o.insert(QStringLiteral("coverArtPath"), t.coverArtPath);
    o.insert(QStringLiteral("trackNumber"), t.trackNumber);
    o.insert(QStringLiteral("year"), t.year);
    o.insert(QStringLiteral("bitrateKbps"), t.bitrateKbps);
    o.insert(QStringLiteral("hasEmbeddedArtwork"), t.hasEmbeddedArtwork);
    o.insert(QStringLiteral("durationMs"), static_cast<double>(t.durationMs));
    o.insert(QStringLiteral("modifiedMs"), static_cast<double>(t.modifiedMs));
    o.insert(QStringLiteral("size"), static_cast<double>(t.size));
    o.insert(QStringLiteral("metadataLoaded"), t.metadataLoaded);
    return o;
}

Track trackFromJson(const QJsonObject &o) {
    Track t;
    t.path = o.value(QStringLiteral("path")).toString();
    t.folder = o.value(QStringLiteral("folder")).toString();
    t.title = o.value(QStringLiteral("title")).toString();
    t.artist = o.value(QStringLiteral("artist")).toString();
    t.albumArtist = o.value(QStringLiteral("albumArtist")).toString();
    t.album = o.value(QStringLiteral("album")).toString();
    t.lyrics = o.value(QStringLiteral("lyrics")).toString();
    t.codecName = o.value(QStringLiteral("codecName")).toString();
    t.coverArtPath = o.value(QStringLiteral("coverArtPath")).toString();
    t.trackNumber = o.value(QStringLiteral("trackNumber")).toInt();
    t.year = o.value(QStringLiteral("year")).toInt();
    t.bitrateKbps = o.value(QStringLiteral("bitrateKbps")).toInt();
    t.hasEmbeddedArtwork = o.value(QStringLiteral("hasEmbeddedArtwork")).toBool();
    t.durationMs = static_cast<qint64>(o.value(QStringLiteral("durationMs")).toDouble());
    t.modifiedMs = static_cast<qint64>(o.value(QStringLiteral("modifiedMs")).toDouble());
    t.size = static_cast<qint64>(o.value(QStringLiteral("size")).toDouble());
    t.metadataLoaded = o.value(QStringLiteral("metadataLoaded")).toBool();
    if (!o.contains(QStringLiteral("year")) || !o.contains(QStringLiteral("codecName"))
        || !o.contains(QStringLiteral("coverArtPath")) || !o.contains(QStringLiteral("bitrateKbps"))
        || !o.contains(QStringLiteral("albumArtist")) || !o.contains(QStringLiteral("lyrics")))
        t.metadataLoaded = false;
    return t;
}

} // namespace

QString Backend::resolveMediaTool(const QString &name) {
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        appDir,
        appDir + QStringLiteral("/bin"),
        appDir + QStringLiteral("/../Resources/bin"),
        appDir + QStringLiteral("/../bin")
    };
    for (const QString &candidateDir : candidates) {
        if (const QString tool = bundledExecutableCandidate(QDir::cleanPath(candidateDir), name); !tool.isEmpty())
            return tool;
    }
    return QStandardPaths::findExecutable(name);
}

Backend::Backend(AudioEngine *audio,
                 FilePicker *picker,
                 const QString &stateFile,
                 const QStringList &initialRoots,
                 bool autoDefaultMusicFolder,
                 const QString &ffprobeExecutable,
                 QObject *parent)
    : QObject(parent),
      m_audio(audio ? audio : new QtAudioEngine(this)),
      m_picker(picker ? picker : createDefaultFilePicker(this)),
      m_stateFile(stateFile.isEmpty()
                      ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/state.json")
                      : stateFile),
      m_ffprobe(ffprobeExecutable.isEmpty()
                    ? resolveMediaTool(QStringLiteral("ffprobe"))
                    : ffprobeExecutable),
      m_ffmpeg(resolveMediaTool(QStringLiteral("ffmpeg"))),
      m_ffprobeAvailable(ffprobeExecutable.isEmpty()
                             ? !m_ffprobe.isEmpty()
                             : !QStandardPaths::findExecutable(ffprobeExecutable).isEmpty()) {
    if (!m_audio->parent())
        m_audio->setParent(this);
    if (!m_picker->parent())
        m_picker->setParent(this);

    connect(m_audio, &AudioEngine::playingChanged, this, [this](bool playing) {
        if (m_playing != playing) {
            m_playing = playing;
            emit playbackChanged();
        }
    });
    connect(m_audio, &AudioEngine::positionChanged, this, [this](qint64 pos) {
        if (m_positionMs != pos) {
            m_positionMs = pos;
            emit positionChanged();
            emit lyricsChanged();
        }
    });
    connect(m_audio, &AudioEngine::durationChanged, this, [this](qint64 dur) {
        if (dur > 0 && m_durationMs != dur) {
            m_durationMs = dur;
            emit durationChanged();
        }
    });
    connect(m_audio, &AudioEngine::mediaEnded, this, &Backend::onMediaEnded);
    connect(m_audio, &AudioEngine::errorOccurred, this, &Backend::setStatusError);
    connect(m_audio, &AudioEngine::visualizerLevelsChanged, this, [this](const QVariantList &levels) {
        m_visualizerLevels = levels;
        emit visualizerLevelsChanged();
    });

    connect(m_picker, &FilePicker::folderPicked, this, &Backend::addRootFolder);
    connect(m_picker, &FilePicker::failed, this, &Backend::setStatusError);

    connect(&m_scanner, &LibraryScanner::discoveryReady, this, &Backend::onDiscoveryReady);
    connect(&m_scanner, &LibraryScanner::metadataBatch, this, &Backend::onMetadataBatch);
    connect(&m_scanner, &LibraryScanner::scanFinished, this, &Backend::onScanFinished);

    connect(&m_libraryModel, &LibraryModel::countsChanged, this, &Backend::libraryChanged);
    connect(&m_queueModel, &QueueModel::countChanged, this, &Backend::queueChanged);
    connect(&m_queueModel, &QueueModel::currentIndexChanged, this, [this]() {
        emit playbackChanged();
        emit currentTrackChanged();
        emit lyricsChanged();
    });

    loadState(autoDefaultMusicFolder, initialRoots);
    m_audio->setVolume(m_volume);
    m_audio->setMuted(m_muted);

    if (!m_rootFolders.isEmpty())
        rescan();
}

Backend::~Backend() {
    m_scanner.cancel();
    saveState();
}

QString Backend::selectedFolderName() const {
    if (m_selectedFolder.isEmpty())
        return {};
    const QString name = QFileInfo(m_selectedFolder).fileName();
    return name.isEmpty() ? m_selectedFolder : name;
}

void Backend::setSearchQuery(const QString &query) {
    if (m_searchQuery == query)
        return;
    m_searchQuery = query;
    m_libraryModel.setFilter(m_selectedFolder, m_searchQuery);
    emit searchQueryChanged();
}

void Backend::setLibraryColumnOrder(const QString &order) {
    if (m_libraryColumnOrder == order)
        return;
    m_libraryColumnOrder = order;
    emit libraryColumnOrderChanged();
    saveState();
}

void Backend::setLibraryColumnWidths(const QString &widths) {
    if (m_libraryColumnWidths == widths)
        return;
    m_libraryColumnWidths = widths;
    emit libraryColumnWidthsChanged();
    saveState();
}

QString Backend::currentTitle() const {
    return m_queueModel.trackAt(m_queueModel.currentIndex()).title;
}

QString Backend::currentArtist() const {
    return m_queueModel.trackAt(m_queueModel.currentIndex()).artist;
}

QString Backend::currentAlbum() const {
    return m_queueModel.trackAt(m_queueModel.currentIndex()).album;
}

QString Backend::currentPath() const {
    return m_queueModel.trackAt(m_queueModel.currentIndex()).path;
}

QUrl Backend::currentCoverArtUrl() const {
    const QString path = m_queueModel.trackAt(m_queueModel.currentIndex()).coverArtPath;
    return path.isEmpty() ? QUrl() : QUrl::fromLocalFile(path);
}

QString Backend::coverColor() const {
    const QString path = m_queueModel.trackAt(m_queueModel.currentIndex()).coverArtPath;
    if (path.isEmpty())
        return {};
    const auto cached = m_coverColorCache.constFind(path);
    if (cached != m_coverColorCache.constEnd())
        return cached.value();

    QString result;
    const QImage image(path);
    if (!image.isNull()) {
        const QImage small = image.scaled(16, 16, Qt::IgnoreAspectRatio,
                                          Qt::SmoothTransformation);
        qint64 r = 0, g = 0, b = 0, n = 0;
        for (int y = 0; y < small.height(); ++y) {
            for (int x = 0; x < small.width(); ++x) {
                const QRgb pixel = small.pixel(x, y);
                if (qAlpha(pixel) < 128)
                    continue;
                r += qRed(pixel);
                g += qGreen(pixel);
                b += qBlue(pixel);
                ++n;
            }
        }
        if (n > 0)
            result = QColor::fromRgb(int(r / n), int(g / n), int(b / n))
                         .name(QColor::HexRgb);
    }
    m_coverColorCache.insert(path, result);
    return result;
}

namespace {

struct LyricCue {
    qint64 positionMs = -1;
    QString text;
};

QList<LyricCue> lyricCues(const QString &raw, QStringList *plainLines = nullptr) {
    QList<LyricCue> cues;
    static const QRegularExpression timestamp(QStringLiteral("\\[(\\d{1,2}):(\\d{2})(?:[.:](\\d{1,3}))?\\]"));
    static const QRegularExpression metadataLine(QStringLiteral("^\\[(?:ar|al|ti|by|re|ve|length|offset):.*\\]$"),
                                                 QRegularExpression::CaseInsensitiveOption);
    const QStringList lines = raw.split(QLatin1Char('\n'));
    for (QString line : lines) {
        line = line.trimmed();
        if (line.isEmpty() || metadataLine.match(line).hasMatch())
            continue;
        QList<qint64> stamps;
        auto matches = timestamp.globalMatch(line);
        while (matches.hasNext()) {
            const QRegularExpressionMatch match = matches.next();
            const int minutes = match.captured(1).toInt();
            const int seconds = match.captured(2).toInt();
            QString fraction = match.captured(3);
            int millis = 0;
            if (!fraction.isEmpty()) {
                if (fraction.size() == 1)
                    fraction += QStringLiteral("00");
                else if (fraction.size() == 2)
                    fraction += QLatin1Char('0');
                millis = fraction.left(3).toInt();
            }
            stamps.append((minutes * 60LL + seconds) * 1000 + millis);
        }
        line.remove(timestamp);
        line = line.trimmed();
        if (line.isEmpty())
            continue;
        if (plainLines)
            plainLines->append(line);
        for (qint64 stamp : stamps)
            cues.append({stamp, line});
    }
    std::stable_sort(cues.begin(), cues.end(), [](const LyricCue &a, const LyricCue &b) {
        return a.positionMs < b.positionMs;
    });
    return cues;
}

} // namespace

QStringList Backend::currentLyricsLines() const {
    const Track track = m_queueModel.trackAt(m_queueModel.currentIndex());
    if (!track.lyrics.trimmed().isEmpty()) {
        const QList<LyricCue> cues = lyricCues(track.lyrics);
        if (!cues.isEmpty()) {
            QStringList timedLines;
            for (const LyricCue &cue : cues)
                timedLines.append(cue.text);
            return timedLines;
        }
        QStringList plainLines;
        lyricCues(track.lyrics, &plainLines);
        if (!plainLines.isEmpty())
            return plainLines;
    }
    return {tr("sin letra en los metadatos")};
}

int Backend::currentLyricIndex() const {
    const Track track = m_queueModel.trackAt(m_queueModel.currentIndex());
    if (track.lyrics.trimmed().isEmpty())
        return -1;
    const QList<LyricCue> cues = lyricCues(track.lyrics);
    if (cues.isEmpty())
        return -1;
    int active = -1;
    for (int i = 0; i < cues.size(); ++i) {
        if (cues[i].positionMs > m_positionMs)
            break;
        active = i;
    }
    return active;
}

bool Backend::hasCurrentTrack() const {
    return m_queueModel.currentIndex() >= 0 && m_queueModel.currentIndex() < m_queueModel.count();
}

void Backend::setVolume(double volume) {
    const double clamped = std::clamp(volume, 0.0, 1.0);
    if (qFuzzyCompare(1.0 + m_volume, 1.0 + clamped))
        return;
    m_volume = clamped;
    m_audio->setVolume(m_volume);
    emit volumeChanged();
}

void Backend::chooseMusicFolder() {
    clearError();
    m_picker->pickFolder(tr("Choose Music Folder"), nullptr);
}

void Backend::addRootFolder(const QString &path) {
    const QString cleaned = cleanDir(path);
    if (cleaned.isEmpty())
        return;
    const QFileInfo info(cleaned);
    if (!info.exists() || !info.isDir()) {
        setStatusError(tr("Folder does not exist: %1").arg(cleaned));
        return;
    }

    if (!m_rootFolders.contains(cleaned)) {
        m_rootFolders.append(cleaned);
        emit rootFoldersChanged();
    }
    m_selectedFolder = cleaned;
    m_folderModel.setSelectedPath(cleaned);
    m_libraryModel.setFilter(m_selectedFolder, m_searchQuery);
    emit selectedFolderChanged();
    rescan();
    saveState();
}

void Backend::removeRootFolder(const QString &path) {
    const QString cleaned = cleanDir(path);
    if (!m_rootFolders.removeAll(cleaned))
        return;
    emit rootFoldersChanged();

    if (m_selectedFolder == cleaned || m_selectedFolder.startsWith(cleaned + QLatin1Char('/'))) {
        m_selectedFolder.clear();
        m_folderModel.setSelectedPath({});
        m_libraryModel.setFilter({}, m_searchQuery);
        emit selectedFolderChanged();
    }

    if (m_rootFolders.isEmpty()) {
        m_scanner.cancel();
        m_scanning = false;
        m_scanDone = 0;
        m_scanTotal = 0;
        emit scanningChanged();
        m_libraryModel.setTracks({});
        m_folderModel.setTreeData({}, {});
    } else {
        rescan();
    }
    saveState();
}

void Backend::rescan() {
    if (m_rootFolders.isEmpty())
        return;
    clearError();
    ++m_activeScanGen;
    m_scanning = true;
    m_scanDone = 0;
    m_scanTotal = 0;
    emit scanningChanged();
    const QString artworkDirectory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                                     + QStringLiteral("/artwork");
    m_scanner.startScan(m_rootFolders, m_libraryModel.cachedTracksByPath(), m_ffprobe, artworkDirectory, m_ffmpeg);
}

QString Backend::mediaToolsNotice() const {
    if (m_rootFolders.isEmpty())
        return {};

    QStringList notices;
    if (!m_ffprobeAvailable)
        notices.append(tr("ffprobe not found. Showing filenames and folder artwork; install FFmpeg for tags."));
    if (m_ffmpeg.isEmpty())
        notices.append(tr("ffmpeg not found. Embedded cover art extraction is disabled."));
    return notices.join(QLatin1Char('\n'));
}

void Backend::selectFolderRow(int row) {
    if (row < 0 || row >= m_folderModel.rowCount())
        return;
    const QString next = m_folderModel.isRootAllAt(row) ? QString() : m_folderModel.pathAt(row);
    if (m_selectedFolder == next)
        return;
    m_selectedFolder = next;
    m_folderModel.setSelectedPath(next);
    m_libraryModel.setFilter(m_selectedFolder, m_searchQuery);
    emit selectedFolderChanged();
}

void Backend::toggleFolderExpanded(int row) {
    m_folderModel.toggleExpand(row);
}

void Backend::expandFolder(int row) {
    m_folderModel.expand(row);
}

void Backend::collapseFolder(int row) {
    m_folderModel.collapse(row);
}

void Backend::playLibraryRow(int row) {
    const QList<Track> tracks = m_libraryModel.filteredTracks();
    if (row < 0 || row >= tracks.size())
        return;
    m_shuffleHistory.clear();
    m_queueModel.setQueue(tracks, row);
    startActiveTrack(row);
}

void Backend::playAllFiltered() {
    const QList<Track> tracks = m_libraryModel.filteredTracks();
    if (tracks.isEmpty())
        return;
    m_shuffleHistory.clear();
    const int startIdx = (m_shuffle && tracks.size() > 1)
        ? QRandomGenerator::global()->bounded(tracks.size())
        : 0;
    m_queueModel.setQueue(tracks, startIdx);
    startActiveTrack(startIdx);
}

void Backend::enqueueLibraryRow(int row) {
    enqueueTrackPath(m_libraryModel.trackAt(row).path);
}

void Backend::dequeueLibraryRow(int row) {
    if (row < 0 || row >= m_libraryModel.rowCount())
        return;
    dequeueTrackPath(m_libraryModel.trackAt(row).path);
}

int Backend::queueRowForPath(const QString &path) const {
    for (int i = 0; i < m_queueModel.count(); ++i) {
        if (m_queueModel.trackAt(i).path == path)
            return i;
    }
    return -1;
}

QVariantList Backend::queueRowsForPath(const QString &path) const {
    QVariantList rows;
    for (int i = 0; i < m_queueModel.count(); ++i) {
        if (m_queueModel.trackAt(i).path == path)
            rows.append(i);
    }
    return rows;
}

void Backend::dequeueTrackPath(const QString &path) {
    int row;
    while ((row = queueRowForPath(path)) >= 0)
        removeQueueRow(row);
}

void Backend::dequeueTrackPaths(const QStringList &paths) {
    // Batch variant of dequeueTrackPath: one pass over the queue, one state
    // save, and at most one playback restart instead of one per removed row.
    const QSet<QString> wanted(paths.begin(), paths.end());
    if (wanted.isEmpty() || m_queueModel.count() == 0)
        return;
    const int prevIndex = m_queueModel.currentIndex();
    const QString currentPath = prevIndex >= 0 ? m_queueModel.trackAt(prevIndex).path : QString();
    const bool removedCurrent = !currentPath.isEmpty() && wanted.contains(currentPath);
    const bool wasPlaying = m_playing;

    for (int row = m_queueModel.count() - 1; row >= 0; --row) {
        if (wanted.contains(m_queueModel.trackAt(row).path))
            m_queueModel.removeAt(row);
    }
    m_shuffleHistory.clear();

    if (m_queueModel.count() == 0) {
        m_audio->stop();
        m_audioLoadedForCurrent = false;
        m_positionMs = 0;
        m_durationMs = 0;
        emit positionChanged();
        emit durationChanged();
    } else if (removedCurrent) {
        const int nextIndex = m_queueModel.currentIndex();
        if (wasPlaying && nextIndex >= 0) {
            startActiveTrack(nextIndex);
        } else {
            m_audio->stop();
            m_audioLoadedForCurrent = false;
            m_positionMs = 0;
            updateDurationFromCurrentTrack();
            emit positionChanged();
        }
    }
    saveState();
}

QStringList Backend::enqueueMissingAlbumForQueueRow(int row) {
    QStringList added;
    if (row < 0 || row >= m_queueModel.count())
        return added;
    const QString albumPath = m_queueModel.trackAt(row).path;
    QStringList missing;
    for (const Track &track : m_libraryModel.tracksForAlbumPath(albumPath)) {
        if (queueRowsForPath(track.path).isEmpty())
            missing.append(track.path);
    }
    if (missing.isEmpty())
        return added;
    enqueueTrackPathsAtQueuePosition(missing, -1);
    return missing;
}

void Backend::enqueueTrackPath(const QString &path) {
    const Track track = m_libraryModel.trackForPath(path);
    if (track.path.isEmpty())
        return;
    const bool wasEmpty = m_queueModel.count() == 0;
    m_queueModel.appendTracks({track});
    if (wasEmpty) {
        m_queueModel.setCurrentIndex(0);
        m_audioLoadedForCurrent = false;
        updateDurationFromCurrentTrack();
    }
    saveState();
}

void Backend::enqueueTrackAtQueuePosition(const QString &path, int queuePosition) {
    const Track track = m_libraryModel.trackForPath(path);
    if (track.path.isEmpty())
        return;
    const bool wasEmpty = m_queueModel.count() == 0;
    m_queueModel.insertTracks(queuePosition, {track});
    if (wasEmpty) {
        m_queueModel.setCurrentIndex(0);
        m_audioLoadedForCurrent = false;
        updateDurationFromCurrentTrack();
    }
    saveState();
}

void Backend::enqueueTrackPathsAtQueuePosition(const QStringList &paths, int queuePosition) {
    QList<Track> tracks;
    tracks.reserve(paths.size());
    for (const QString &path : paths) {
        const Track track = m_libraryModel.trackForPath(path);
        if (!track.path.isEmpty())
            tracks.append(track);
    }
    if (tracks.isEmpty())
        return;
    const bool wasEmpty = m_queueModel.count() == 0;
    if (queuePosition < 0)
        m_queueModel.appendTracks(tracks);
    else
        m_queueModel.insertTracks(queuePosition, tracks);
    if (wasEmpty) {
        m_queueModel.setCurrentIndex(0);
        m_audioLoadedForCurrent = false;
        updateDurationFromCurrentTrack();
    }
    saveState();
}

void Backend::enqueueAllFiltered() {
    const QList<Track> tracks = m_libraryModel.filteredTracks();
    if (tracks.isEmpty())
        return;
    const bool wasEmpty = m_queueModel.count() == 0;
    m_queueModel.appendTracks(tracks);
    if (wasEmpty) {
        m_queueModel.setCurrentIndex(0);
        m_audioLoadedForCurrent = false;
        updateDurationFromCurrentTrack();
    }
    saveState();
}

void Backend::playAlbumFromLibraryPath(const QString &path) {
    const QList<Track> tracks = m_libraryModel.tracksForAlbumPath(path);
    if (tracks.isEmpty())
        return;
    m_shuffleHistory.clear();
    m_queueModel.setQueue(tracks, 0);
    startActiveTrack(0);
}

void Backend::enqueueAlbumAtQueuePosition(const QString &path, int queuePosition) {
    const QList<Track> tracks = m_libraryModel.tracksForAlbumPath(path);
    if (tracks.isEmpty())
        return;
    const bool wasEmpty = m_queueModel.count() == 0;
    m_queueModel.insertTracks(queuePosition, tracks);
    if (wasEmpty) {
        m_queueModel.setCurrentIndex(0);
        m_audioLoadedForCurrent = false;
        updateDurationFromCurrentTrack();
    }
    saveState();
}

void Backend::playFolderRow(int row) {
    if (row < 0 || row >= m_folderModel.rowCount())
        return;
    selectFolderRow(row);
    const QString path = m_folderModel.isRootAllAt(row) ? QString() : m_folderModel.pathAt(row);
    const QList<Track> tracks = m_libraryModel.tracksInFolder(path);
    if (tracks.isEmpty())
        return;
    m_shuffleHistory.clear();
    const int startIdx = (m_shuffle && tracks.size() > 1)
        ? QRandomGenerator::global()->bounded(tracks.size())
        : 0;
    m_queueModel.setQueue(tracks, startIdx);
    startActiveTrack(startIdx);
}

void Backend::enqueueFolderRow(int row) {
    if (row < 0 || row >= m_folderModel.rowCount())
        return;
    const QString path = m_folderModel.isRootAllAt(row) ? QString() : m_folderModel.pathAt(row);
    const QList<Track> tracks = m_libraryModel.tracksInFolder(path);
    if (tracks.isEmpty())
        return;
    const bool wasEmpty = m_queueModel.count() == 0;
    m_queueModel.appendTracks(tracks);
    if (wasEmpty) {
        m_queueModel.setCurrentIndex(0);
        m_audioLoadedForCurrent = false;
        updateDurationFromCurrentTrack();
    }
    saveState();
}

void Backend::playQueueRow(int row) {
    if (row < 0 || row >= m_queueModel.count())
        return;
    startActiveTrack(row);
}

void Backend::togglePlayQueueRow(int row) {
    if (row >= 0 && row == m_queueModel.currentIndex() && m_queueModel.count() > 0) {
        togglePlayPause();
        return;
    }
    playQueueRow(row);
}

void Backend::duplicateQueueRow(int row) {
    if (row < 0 || row >= m_queueModel.count())
        return;
    m_queueModel.insertTracks(row + 1, {m_queueModel.trackAt(row)});
    saveState();
}

void Backend::removeQueueRow(int row) {
    if (row < 0 || row >= m_queueModel.count())
        return;
    const int prevIndex = m_queueModel.currentIndex();
    const bool removingCurrent = (row == prevIndex);
    const bool wasPlaying = m_playing;

    if (!m_queueModel.removeAt(row))
        return;
    m_shuffleHistory.clear();

    if (m_queueModel.count() == 0) {
        m_audio->stop();
        m_audioLoadedForCurrent = false;
        m_positionMs = 0;
        m_durationMs = 0;
        emit positionChanged();
        emit durationChanged();
    } else if (removingCurrent) {
        const int nextIndex = m_queueModel.currentIndex();
        if (wasPlaying && nextIndex >= 0) {
            startActiveTrack(nextIndex);
        } else {
            m_audio->stop();
            m_audioLoadedForCurrent = false;
            m_positionMs = 0;
            updateDurationFromCurrentTrack();
            emit positionChanged();
        }
    }
    saveState();
}

void Backend::moveQueueRow(int from, int to) {
    if (m_queueModel.moveItem(from, to))
        saveState();
}

void Backend::clearQueue() {
    if (m_queueModel.count() == 0)
        return;
    m_audio->stop();
    m_audioLoadedForCurrent = false;
    m_shuffleHistory.clear();
    m_queueModel.clear();
    m_positionMs = 0;
    m_durationMs = 0;
    emit positionChanged();
    emit durationChanged();
    saveState();
}

void Backend::togglePlayPause() {
    if (m_playing) {
        m_audio->pause();
        return;
    }
    if (hasCurrentTrack()) {
        if (!m_audioLoadedForCurrent)
            startActiveTrack(m_queueModel.currentIndex());
        else
            m_audio->play();
        return;
    }
    if (m_queueModel.count() > 0) {
        startActiveTrack(0);
        return;
    }
    playAllFiltered();
}

void Backend::nextTrack() {
    const int count = m_queueModel.count();
    if (count == 0)
        return;
    const int cur = m_queueModel.currentIndex();
    if (cur >= 0)
        m_shuffleHistory.append(cur);

    if (m_shuffle && count > 1) {
        startActiveTrack(pickNextShuffleIndex());
        return;
    }

    if (cur + 1 < count) {
        startActiveTrack(cur + 1);
    } else if (m_repeatMode == RepeatAll) {
        startActiveTrack(0);
    } else {
        m_audio->stop();
        m_audioLoadedForCurrent = false;
        m_positionMs = 0;
        emit positionChanged();
        emit lyricsChanged();
    }
}

void Backend::previousTrack() {
    const int count = m_queueModel.count();
    if (count == 0)
        return;
    if (m_positionMs > 3000) {
        seek(0);
        return;
    }

    if (m_shuffle && !m_shuffleHistory.isEmpty()) {
        const int prev = m_shuffleHistory.takeLast();
        if (prev >= 0 && prev < count) {
            startActiveTrack(prev);
            return;
        }
    }

    const int cur = m_queueModel.currentIndex();
    if (cur > 0)
        startActiveTrack(cur - 1);
    else if (m_repeatMode == RepeatAll)
        startActiveTrack(count - 1);
    else
        seek(0);
}

void Backend::seek(qint64 positionMs) {
    const qint64 clamped = std::max<qint64>(0, m_durationMs > 0 ? std::min(positionMs, m_durationMs) : positionMs);
    if (hasCurrentTrack() && !m_audioLoadedForCurrent)
        return;
    m_audio->seek(clamped);
    if (m_positionMs != clamped) {
        m_positionMs = clamped;
        emit positionChanged();
        emit lyricsChanged();
    }
}

void Backend::toggleShuffle() {
    m_shuffle = !m_shuffle;
    if (!m_shuffle)
        m_shuffleHistory.clear();
    emit modeChanged();
    saveState();
}

void Backend::cycleRepeat() {
    m_repeatMode = (m_repeatMode + 1) % 3;
    emit modeChanged();
    saveState();
}

void Backend::toggleMute() {
    m_muted = !m_muted;
    m_audio->setMuted(m_muted);
    emit volumeChanged();
    saveState();
}

void Backend::clearError() {
    if (m_statusError.isEmpty())
        return;
    m_statusError.clear();
    emit statusErrorChanged();
}

void Backend::startActiveTrack(int queueIndex) {
    const Track track = m_queueModel.trackAt(queueIndex);
    if (track.path.isEmpty())
        return;
    clearError();
    if (!QFileInfo::exists(track.path)) {
        setStatusError(tr("Track file not found: %1").arg(track.path));
        return;
    }
    m_queueModel.setCurrentIndex(queueIndex);
    m_audioLoadedForCurrent = true;
    m_positionMs = 0;
    m_durationMs = track.durationMs;
    emit positionChanged();
    emit lyricsChanged();
    emit durationChanged();
    m_audio->playTrack(track.path);
}

void Backend::onDiscoveryReady(quint64, const QList<Track> &tracks) {
    m_libraryModel.setTracks(tracks);
    m_folderModel.setTreeData(m_rootFolders, tracks);
    m_queueModel.updateTracks(m_libraryModel.cachedTracksByPath());
    updateDurationFromCurrentTrack();
    emit currentTrackChanged();
    emit lyricsChanged();
}

void Backend::onMetadataBatch(quint64, const QList<Track> &tracks, int done, int total) {
    m_libraryModel.updateTracks(tracks);
    QHash<QString, Track> byPath;
    for (const Track &t : tracks)
        byPath.insert(t.path, t);
    m_queueModel.updateTracks(byPath);
    updateDurationFromCurrentTrack();
    emit currentTrackChanged();
    emit lyricsChanged();

    m_scanDone = done;
    m_scanTotal = total;
    emit scanningChanged();
}

void Backend::onScanFinished(quint64) {
    m_scanning = false;
    emit scanningChanged();
    saveState();
}

void Backend::onMediaEnded() {
    if (m_repeatMode == RepeatOne && hasCurrentTrack()) {
        startActiveTrack(m_queueModel.currentIndex());
        return;
    }
    nextTrack();
}

int Backend::pickNextShuffleIndex() const {
    const int count = m_queueModel.count();
    if (count <= 1)
        return 0;
    const int cur = m_queueModel.currentIndex();
    int candidate = cur;
    for (int tries = 0; tries < 6 && candidate == cur; ++tries)
        candidate = QRandomGenerator::global()->bounded(count);
    if (candidate == cur)
        candidate = (cur + 1) % count;
    return candidate;
}

void Backend::updateDurationFromCurrentTrack() {
    if (!hasCurrentTrack())
        return;
    const Track t = m_queueModel.trackAt(m_queueModel.currentIndex());
    if (t.durationMs > 0 && m_durationMs == 0) {
        m_durationMs = t.durationMs;
        emit durationChanged();
    }
}

void Backend::setStatusError(const QString &error) {
    if (error.isEmpty())
        return;
    m_statusError = error;
    emit statusErrorChanged();
}

void Backend::loadState(bool allowDefaultMusicFolder, const QStringList &overrideRoots) {
    QHash<QString, Track> cachedByPath;
    QStringList queuedPaths;
    int savedQueueIndex = -1;

    QFile file(m_stateFile);
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
        const QJsonArray rootsArr = root.value(QStringLiteral("rootFolders")).toArray();
        for (const QJsonValue &v : rootsArr) {
            const QString p = cleanDir(v.toString());
            if (!p.isEmpty() && QFileInfo(p).isDir() && !m_rootFolders.contains(p))
                m_rootFolders.append(p);
        }

        m_selectedFolder = cleanDir(root.value(QStringLiteral("selectedFolder")).toString());
        m_libraryColumnOrder = root.value(QStringLiteral("libraryColumnOrder"))
                                   .toString(m_libraryColumnOrder);
        m_libraryColumnWidths = root.value(QStringLiteral("libraryColumnWidths"))
                                    .toString(m_libraryColumnWidths);
        if (!m_selectedFolder.isEmpty() && !QFileInfo(m_selectedFolder).isDir())
            m_selectedFolder.clear();

        if (root.contains(QStringLiteral("volume")))
            m_volume = std::clamp(root.value(QStringLiteral("volume")).toDouble(0.85), 0.0, 1.0);
        m_muted = root.value(QStringLiteral("muted")).toBool(false);
        m_shuffle = root.value(QStringLiteral("shuffle")).toBool(false);
        m_repeatMode = std::clamp(root.value(QStringLiteral("repeatMode")).toInt(RepeatOff), 0, 2);

        const QJsonArray cacheArr = root.value(QStringLiteral("tracksCache")).toArray();
        for (const QJsonValue &v : cacheArr) {
            const Track t = trackFromJson(v.toObject());
            if (!t.path.isEmpty())
                cachedByPath.insert(t.path, t);
        }

        const QJsonArray queueArr = root.value(QStringLiteral("queue")).toArray();
        for (const QJsonValue &v : queueArr) {
            const QString p = cleanDir(v.toString());
            if (!p.isEmpty())
                queuedPaths.append(p);
        }
        savedQueueIndex = root.value(QStringLiteral("currentQueueIndex")).toInt(-1);
    }

    if (!overrideRoots.isEmpty()) {
        m_rootFolders.clear();
        for (const QString &raw : overrideRoots) {
            const QString cleaned = cleanDir(raw);
            if (!cleaned.isEmpty() && QFileInfo(cleaned).isDir() && !m_rootFolders.contains(cleaned))
                m_rootFolders.append(cleaned);
        }
        m_selectedFolder.clear();
    } else if (m_rootFolders.isEmpty() && allowDefaultMusicFolder) {
        const QString musicDir = cleanDir(QStandardPaths::writableLocation(QStandardPaths::MusicLocation));
        if (!musicDir.isEmpty() && QFileInfo(musicDir).isDir())
            m_rootFolders.append(musicDir);
    }

    if (!cachedByPath.isEmpty()) {
        QList<Track> cachedList = cachedByPath.values();
        m_libraryModel.setTracks(cachedList);
        m_folderModel.setTreeData(m_rootFolders, cachedList);
        m_folderModel.setSelectedPath(m_selectedFolder);
        m_libraryModel.setFilter(m_selectedFolder, m_searchQuery);
    } else if (!m_rootFolders.isEmpty()) {
        m_folderModel.setTreeData(m_rootFolders, {});
    }

    if (!queuedPaths.isEmpty()) {
        QList<Track> restoredQueue;
        for (const QString &p : queuedPaths) {
            if (!QFileInfo::exists(p))
                continue;
            if (cachedByPath.contains(p))
                restoredQueue.append(cachedByPath.value(p));
            else
                restoredQueue.append(LibraryScanner::fallbackTrackFromPath(p, QFileInfo(p).absolutePath()));
        }
        if (!restoredQueue.isEmpty()) {
            const int idx = std::clamp(savedQueueIndex, 0, static_cast<int>(restoredQueue.size()) - 1);
            m_queueModel.setQueue(restoredQueue, idx);
            updateDurationFromCurrentTrack();
        }
    }
}

void Backend::saveState() const {
    if (m_stateFile.isEmpty())
        return;

    const QFileInfo info(m_stateFile);
    QDir().mkpath(info.absolutePath());

    QJsonObject root;
    QJsonArray rootsArr;
    for (const QString &r : m_rootFolders)
        rootsArr.append(r);
    root.insert(QStringLiteral("rootFolders"), rootsArr);
    root.insert(QStringLiteral("selectedFolder"), m_selectedFolder);
    root.insert(QStringLiteral("libraryColumnOrder"), m_libraryColumnOrder);
    root.insert(QStringLiteral("libraryColumnWidths"), m_libraryColumnWidths);
    root.insert(QStringLiteral("volume"), m_volume);
    root.insert(QStringLiteral("muted"), m_muted);
    root.insert(QStringLiteral("shuffle"), m_shuffle);
    root.insert(QStringLiteral("repeatMode"), m_repeatMode);
    root.insert(QStringLiteral("currentQueueIndex"), m_queueModel.currentIndex());

    QJsonArray queueArr;
    for (const Track &t : m_queueModel.tracks())
        queueArr.append(t.path);
    root.insert(QStringLiteral("queue"), queueArr);

    QJsonArray cacheArr;
    const QHash<QString, Track> cached = m_libraryModel.cachedTracksByPath();
    for (auto it = cached.constBegin(); it != cached.constEnd(); ++it)
        cacheArr.append(trackToJson(it.value()));
    root.insert(QStringLiteral("tracksCache"), cacheArr);

    QSaveFile file(m_stateFile);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    file.commit();
}
