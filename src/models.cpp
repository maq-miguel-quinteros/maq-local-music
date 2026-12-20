#include "models.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>

namespace {

QString cleanFolderPath(const QString &path) {
    QString cleaned = QDir::cleanPath(path);
    while (cleaned.size() > 1 && cleaned.endsWith(QLatin1Char('/')))
        cleaned.chop(1);
    return cleaned;
}

QString trackSubtitle(const Track &track) {
    if (!track.artist.isEmpty() && !track.album.isEmpty())
        return track.artist + QStringLiteral(" · ") + track.album;
    if (!track.artist.isEmpty())
        return track.artist;
    if (!track.album.isEmpty())
        return track.album;
    return QFileInfo(track.folder).fileName();
}

QString trackFormat(const Track &track) {
    if (!track.codecName.isEmpty())
        return track.codecName.toUpper();
    const QString extension = QFileInfo(track.path).suffix();
    return extension.isEmpty() ? QString() : extension.toUpper();
}

QString albumArtistName(const Track &track) {
    return track.albumArtist.trimmed().isEmpty() ? track.artist : track.albumArtist;
}

} // namespace

// ---------------- FolderTreeModel ----------------

FolderTreeModel::FolderTreeModel(QObject *parent) : QAbstractListModel(parent) {}

int FolderTreeModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_visible.size();
}

QVariant FolderTreeModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visible.size())
        return {};
    const TreeNode &node = m_nodes[m_visible[index.row()].nodeIndex];
    switch (role) {
    case NameRole:
        return node.name;
    case PathRole:
        return node.path;
    case DepthRole:
        return node.depth;
    case ExpandedRole:
        return !node.children.isEmpty() && m_expandedPaths.contains(node.path);
    case HasChildrenRole:
        return !node.children.isEmpty();
    case TrackCountRole:
        return node.trackCount;
    case IsRootAllRole:
        return node.isRootAll;
    case IsRootFolderRole:
        return node.isRootFolder;
    case SelectedRole:
        return node.isRootAll ? m_selectedPath.isEmpty() : (m_selectedPath == node.path);
    default:
        return {};
    }
}

QHash<int, QByteArray> FolderTreeModel::roleNames() const {
    return {
        {NameRole, "name"},
        {PathRole, "path"},
        {DepthRole, "depth"},
        {ExpandedRole, "expanded"},
        {HasChildrenRole, "hasChildren"},
        {TrackCountRole, "trackCount"},
        {IsRootAllRole, "isRootAll"},
        {IsRootFolderRole, "isRootFolder"},
        {SelectedRole, "selected"},
    };
}

void FolderTreeModel::setTreeData(const QStringList &roots, const QList<Track> &tracks) {
    beginResetModel();
    m_nodes.clear();
    m_topNodes.clear();
    m_visible.clear();
    m_totalTracks = tracks.size();

    // Node 0 is always the virtual "All Music" entry.
    TreeNode allNode;
    allNode.name = QStringLiteral("All Music");
    allNode.path = QString();
    allNode.depth = 0;
    allNode.trackCount = tracks.size();
    allNode.isRootAll = true;
    m_nodes.append(allNode);
    m_topNodes.append(0);

    // Count direct tracks per folder.
    QHash<QString, int> directCounts;
    for (const Track &t : tracks)
        directCounts[cleanFolderPath(t.folder)] += 1;

    // Build directory hierarchy per root so folders stay grouped under their root.
    for (const QString &rawRoot : roots) {
        const QString rootPath = cleanFolderPath(rawRoot);
        if (rootPath.isEmpty())
            continue;

        // First launch expands root folders automatically.
        if (!m_expandedPaths.contains(rootPath) && m_nodes.size() == 1)
            m_expandedPaths.insert(rootPath);

        QHash<QString, int> nodeByPath;
        auto createNode = [&](const QString &dirPath, int depth, bool isRoot) {
            if (auto it = nodeByPath.constFind(dirPath); it != nodeByPath.constEnd())
                return it.value();
            TreeNode n;
            const QString folderName = QFileInfo(dirPath).fileName();
            n.name = folderName.isEmpty() ? dirPath : folderName;
            n.path = dirPath;
            n.depth = depth;
            n.isRootFolder = isRoot;
            const int idx = m_nodes.size();
            m_nodes.append(n);
            nodeByPath.insert(dirPath, idx);
            return idx;
        };

        const int rootIdx = createNode(rootPath, 0, true);
        m_topNodes.append(rootIdx);

        // Collect all unique folders that lie inside this root and have tracks.
        QSet<QString> foldersToAdd;
        for (auto it = directCounts.constBegin(); it != directCounts.constEnd(); ++it) {
            const QString folder = it.key();
            if (folder == rootPath || folder.startsWith(rootPath + QLatin1Char('/'))) {
                QString cur = folder;
                while (cur.size() >= rootPath.size()) {
                    foldersToAdd.insert(cur);
                    if (cur == rootPath)
                        break;
                    cur = cleanFolderPath(QFileInfo(cur).absolutePath());
                }
            }
        }

        QStringList sortedFolders = foldersToAdd.values();
        std::sort(sortedFolders.begin(), sortedFolders.end(), [](const QString &a, const QString &b) {
            const int depthA = a.count(QLatin1Char('/'));
            const int depthB = b.count(QLatin1Char('/'));
            if (depthA != depthB)
                return depthA < depthB;
            return a.compare(b, Qt::CaseInsensitive) < 0;
        });

        for (const QString &folder : sortedFolders) {
            if (folder == rootPath)
                continue;
            const QString parentPath = cleanFolderPath(QFileInfo(folder).absolutePath());
            const int parentIdx = nodeByPath.value(parentPath, rootIdx);
            const int childIdx = createNode(folder, m_nodes[parentIdx].depth + 1, false);
            if (!m_nodes[parentIdx].children.contains(childIdx))
                m_nodes[parentIdx].children.append(childIdx);
        }

        // Propagate track counts upward.
        for (auto it = directCounts.constBegin(); it != directCounts.constEnd(); ++it) {
            const QString folder = it.key();
            if (folder == rootPath || folder.startsWith(rootPath + QLatin1Char('/'))) {
                QString cur = folder;
                while (cur.size() >= rootPath.size()) {
                    if (nodeByPath.contains(cur))
                        m_nodes[nodeByPath.value(cur)].trackCount += it.value();
                    if (cur == rootPath)
                        break;
                    cur = cleanFolderPath(QFileInfo(cur).absolutePath());
                }
            }
        }

        // Sort children alphabetically at each node.
        for (TreeNode &node : m_nodes) {
            if (node.children.size() > 1) {
                std::sort(node.children.begin(), node.children.end(), [&](int a, int b) {
                    return m_nodes[a].name.compare(m_nodes[b].name, Qt::CaseInsensitive) < 0;
                });
            }
        }
    }

    if (!m_selectedPath.isEmpty() && rowForPath(m_selectedPath) < 0)
        m_selectedPath.clear();

    rebuildVisible();
    endResetModel();
    emit selectionChanged();
}

void FolderTreeModel::rebuildVisible() {
    m_visible.clear();
    for (int idx : m_topNodes)
        appendVisibleSubtree(idx);
}

void FolderTreeModel::appendVisibleSubtree(int nodeIndex) {
    m_visible.append(VisibleRow{nodeIndex});
    const TreeNode &node = m_nodes[nodeIndex];
    if (!node.children.isEmpty() && m_expandedPaths.contains(node.path)) {
        for (int childIdx : node.children)
            appendVisibleSubtree(childIdx);
    }
}

int FolderTreeModel::visibleSubtreeSize(int nodeIndex) const {
    int size = 1;
    const TreeNode &node = m_nodes[nodeIndex];
    if (!node.children.isEmpty() && m_expandedPaths.contains(node.path)) {
        for (int childIdx : node.children)
            size += visibleSubtreeSize(childIdx);
    }
    return size;
}

void FolderTreeModel::setSelectedPath(const QString &path) {
    const QString cleaned = path.isEmpty() ? QString() : cleanFolderPath(path);
    if (m_selectedPath == cleaned)
        return;
    m_selectedPath = cleaned;
    if (!m_visible.isEmpty())
        emit dataChanged(index(0), index(m_visible.size() - 1), {SelectedRole});
    emit selectionChanged();
}

int FolderTreeModel::selectedRow() const {
    return rowForPath(m_selectedPath);
}

void FolderTreeModel::toggleExpand(int row) {
    if (row < 0 || row >= m_visible.size())
        return;
    const TreeNode &node = m_nodes[m_visible[row].nodeIndex];
    if (node.children.isEmpty())
        return;
    if (m_expandedPaths.contains(node.path))
        collapse(row);
    else
        expand(row);
}

void FolderTreeModel::expand(int row) {
    if (row < 0 || row >= m_visible.size())
        return;
    const int nodeIndex = m_visible[row].nodeIndex;
    const TreeNode &node = m_nodes[nodeIndex];
    if (node.children.isEmpty() || m_expandedPaths.contains(node.path))
        return;
    m_expandedPaths.insert(node.path);
    int insertCount = 0;
    for (int childIdx : node.children)
        insertCount += visibleSubtreeSize(childIdx);
    beginInsertRows(QModelIndex(), row + 1, row + insertCount);
    rebuildVisible();
    endInsertRows();
    emit dataChanged(index(row), index(row), {ExpandedRole});
    emit selectionChanged();
}

void FolderTreeModel::collapse(int row) {
    if (row < 0 || row >= m_visible.size())
        return;
    const int nodeIndex = m_visible[row].nodeIndex;
    const TreeNode &node = m_nodes[nodeIndex];
    if (node.children.isEmpty() || !m_expandedPaths.contains(node.path))
        return;
    int removeCount = 0;
    for (int childIdx : node.children)
        removeCount += visibleSubtreeSize(childIdx);
    beginRemoveRows(QModelIndex(), row + 1, row + removeCount);
    m_expandedPaths.remove(node.path);
    rebuildVisible();
    endRemoveRows();
    emit dataChanged(index(row), index(row), {ExpandedRole});
    emit selectionChanged();
}

QString FolderTreeModel::pathAt(int row) const {
    if (row < 0 || row >= m_visible.size())
        return {};
    return m_nodes[m_visible[row].nodeIndex].path;
}

bool FolderTreeModel::isRootAllAt(int row) const {
    if (row < 0 || row >= m_visible.size())
        return false;
    return m_nodes[m_visible[row].nodeIndex].isRootAll;
}

bool FolderTreeModel::hasChildrenAt(int row) const {
    if (row < 0 || row >= m_visible.size())
        return false;
    return !m_nodes[m_visible[row].nodeIndex].children.isEmpty();
}

bool FolderTreeModel::isExpandedAt(int row) const {
    if (row < 0 || row >= m_visible.size())
        return false;
    const TreeNode &node = m_nodes[m_visible[row].nodeIndex];
    return !node.children.isEmpty() && m_expandedPaths.contains(node.path);
}

int FolderTreeModel::parentRowAt(int row) const {
    if (row < 0 || row >= m_visible.size())
        return -1;
    const int depth = m_nodes[m_visible[row].nodeIndex].depth;
    if (depth <= 0)
        return -1;
    for (int r = row - 1; r >= 0; --r) {
        const int d = m_nodes[m_visible[r].nodeIndex].depth;
        if (d == depth - 1)
            return r;
        if (d < depth - 1)
            return -1;
    }
    return -1;
}

int FolderTreeModel::rowForPath(const QString &path) const {
    const QString cleaned = path.isEmpty() ? QString() : cleanFolderPath(path);
    for (int i = 0; i < m_visible.size(); ++i) {
        const TreeNode &node = m_nodes[m_visible[i].nodeIndex];
        if (cleaned.isEmpty() ? node.isRootAll : (node.path == cleaned))
            return i;
    }
    return -1;
}

// ---------------- LibraryModel ----------------

LibraryModel::LibraryModel(QObject *parent) : QAbstractListModel(parent) {}

int LibraryModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_filtered.size();
}

QVariant LibraryModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_filtered.size())
        return {};
    const Track &t = m_allTracks[m_filtered[index.row()]];
    switch (role) {
    case PathRole:
        return t.path;
    case TitleRole:
        return t.title;
    case ArtistRole:
        return t.artist;
    case AlbumRole:
        return t.album;
    case FolderRole:
        return t.folder;
    case SubtitleRole:
        return subtitleFor(t);
    case DurationMsRole:
        return t.durationMs;
    case DurationTextRole:
        return formatDuration(t.durationMs);
    case TrackNumberRole:
        return t.trackNumber;
    case YearRole:
        return t.year;
    case AlbumHeaderRole:
        return index.row() == 0
            || albumGroupKey(t) != albumGroupKey(m_allTracks[m_filtered[index.row() - 1]]);
    case AlbumArtistRole:
    case AlbumVariousArtistsRole:
    case AlbumTitleRole:
    case AlbumYearRole:
    case AlbumTrackCountRole:
    case AlbumDurationTextRole:
    case AlbumBitrateKbpsRole:
    case AlbumFormatsRole:
    case AlbumSizeBytesRole:
    case AlbumCoverUrlRole: {
        const auto summaryIt = m_albumSummaries.constFind(albumGroupKey(t));
        if (summaryIt == m_albumSummaries.constEnd())
            return {};
        const AlbumSummary &summary = summaryIt.value();
        switch (role) {
        case AlbumArtistRole: return summary.artist;
        case AlbumVariousArtistsRole: return summary.artists.size() > 1;
        case AlbumTitleRole: return summary.album;
        case AlbumYearRole: return summary.year;
        case AlbumTrackCountRole: return summary.trackCount;
        case AlbumDurationTextRole: return formatDuration(summary.durationMs);
        case AlbumBitrateKbpsRole:
            if (summary.bitrateDurationMs > 0)
                return static_cast<int>(std::llround(static_cast<double>(summary.bitrateDurationSum)
                                                     / summary.bitrateDurationMs));
            return summary.trackCount > 0
                ? static_cast<int>(std::llround(static_cast<double>(summary.bitrateSum)
                                                 / std::max(1, summary.bitrateCount)))
                : 0;
        case AlbumFormatsRole: {
            QStringList formats = summary.formats.values();
            formats.sort(Qt::CaseInsensitive);
            return formats.join(QStringLiteral(" · "));
        }
        case AlbumSizeBytesRole: return summary.sizeBytes;
        case AlbumCoverUrlRole:
            return summary.coverArtPath.isEmpty() ? QVariant() : QVariant(QUrl::fromLocalFile(summary.coverArtPath));
        default: return {};
        }
    }
    default:
        return {};
    }
}

QHash<int, QByteArray> LibraryModel::roleNames() const {
    return {
        {PathRole, "path"},
        {TitleRole, "title"},
        {ArtistRole, "artist"},
        {AlbumRole, "album"},
        {FolderRole, "folder"},
        {SubtitleRole, "subtitle"},
        {DurationMsRole, "durationMs"},
        {DurationTextRole, "durationText"},
        {TrackNumberRole, "trackNumber"},
        {YearRole, "year"},
        {AlbumHeaderRole, "albumHeader"},
        {AlbumArtistRole, "albumArtist"},
        {AlbumVariousArtistsRole, "albumVariousArtists"},
        {AlbumTitleRole, "albumTitle"},
        {AlbumYearRole, "albumYear"},
        {AlbumTrackCountRole, "albumTrackCount"},
        {AlbumDurationTextRole, "albumDurationText"},
        {AlbumBitrateKbpsRole, "albumBitrateKbps"},
        {AlbumFormatsRole, "albumFormats"},
        {AlbumSizeBytesRole, "albumSizeBytes"},
        {AlbumCoverUrlRole, "albumCoverUrl"},
    };
}

void LibraryModel::setTracks(const QList<Track> &tracks) {
    m_allTracks = tracks;
    sortTracksForLibrary(m_allTracks);
    m_indexByPath.clear();
    m_indexByPath.reserve(m_allTracks.size());
    for (int i = 0; i < m_allTracks.size(); ++i)
        m_indexByPath.insert(m_allTracks[i].path, i);

    rebuildAlbumSummaries();
    refilter();
}

void LibraryModel::updateTracks(const QList<Track> &updated) {
    if (updated.isEmpty())
        return;

    QSet<int> changedAllIndices;
    for (const Track &t : updated) {
        auto it = m_indexByPath.constFind(t.path);
        if (it != m_indexByPath.constEnd()) {
            m_allTracks[it.value()] = t;
            changedAllIndices.insert(it.value());
        }
    }

    if (changedAllIndices.isEmpty())
        return;

    // Metadata updates can change the album group or any visible group summary.
    sortTracksForLibrary(m_allTracks);
    m_indexByPath.clear();
    for (int i = 0; i < m_allTracks.size(); ++i)
        m_indexByPath.insert(m_allTracks[i].path, i);
    rebuildAlbumSummaries();
    refilter();
}

QString LibraryModel::albumGroupKey(const Track &track) {
    // An album is identified by its folder and title only. The track artist
    // must not split it: compilations often have a different artist per track
    // and still belong under one album header.
    const QString folder = cleanFolderPath(track.folder).toCaseFolded();
    const QString album = track.album.trimmed().toCaseFolded();
    if (album.isEmpty())
        return folder;
    return folder + QChar(0x1f) + album;
}

void LibraryModel::sortTracksForLibrary(QList<Track> &tracks) {
    const auto nameCompare = [](const QString &a, const QString &b) {
        if (a.isEmpty() != b.isEmpty())
            return a.isEmpty() ? 1 : -1;
        const int cmp = a.compare(b, Qt::CaseInsensitive);
        return cmp != 0 ? cmp : a.compare(b, Qt::CaseSensitive);
    };

    // Album groups are the sort unit. A group's year and leading track number
    // decide where the whole album goes, so two albums never interleave just
    // because their individual track numbers alternate.
    struct AlbumGroupOrder {
        QString folder;
        int year = 0;
        int firstNumber = std::numeric_limits<int>::max();
        QString firstName;
    };
    QHash<QString, AlbumGroupOrder> groups;
    for (const Track &track : tracks) {
        const QString key = albumGroupKey(track);
        AlbumGroupOrder &group = groups[key];
        if (group.folder.isEmpty())
            group.folder = cleanFolderPath(track.folder);
        if (group.year <= 0 && track.year > 0)
            group.year = track.year;
        if (track.trackNumber > 0 && track.trackNumber < group.firstNumber)
            group.firstNumber = track.trackNumber;
        const QString fileName = QFileInfo(track.path).fileName();
        if (group.firstName.isEmpty() || nameCompare(fileName, group.firstName) < 0)
            group.firstName = fileName;
    }

    std::sort(tracks.begin(), tracks.end(), [&groups, &nameCompare](const Track &a, const Track &b) {
        const QString keyA = albumGroupKey(a);
        const QString keyB = albumGroupKey(b);
        if (keyA != keyB) {
            const AlbumGroupOrder &groupA = groups.constFind(keyA).value();
            const AlbumGroupOrder &groupB = groups.constFind(keyB).value();

            // 1. Source folder path ascending: everything inside one folder
            // stays together, so a compilation is not scattered.
            const int folderCmp = nameCompare(groupA.folder, groupB.folder);
            if (folderCmp != 0)
                return folderCmp < 0;

            // 2. Album year, oldest to newest; unknown years go last. A track
            // missing its year stays with its album.
            const int yearA = groupA.year > 0 ? groupA.year : std::numeric_limits<int>::max();
            const int yearB = groupB.year > 0 ? groupB.year : std::numeric_limits<int>::max();
            if (yearA != yearB)
                return yearA < yearB;

            // 3. Within a folder and year, the album with the lower leading
            // track number comes first; albums without numbers use file names.
            if (groupA.firstNumber != groupB.firstNumber)
                return groupA.firstNumber < groupB.firstNumber;
            const int nameCmp = nameCompare(groupA.firstName, groupB.firstName);
            if (nameCmp != 0)
                return nameCmp < 0;
            return keyA < keyB;
        }

        // 4. Inside one album: track number ascending, missing numbers last.
        const int numberA = a.trackNumber > 0 ? a.trackNumber : std::numeric_limits<int>::max();
        const int numberB = b.trackNumber > 0 ? b.trackNumber : std::numeric_limits<int>::max();
        if (numberA != numberB)
            return numberA < numberB;

        // 5. Without a track number, the file name is the order.
        const QString nameA = QFileInfo(a.path).fileName();
        const QString nameB = QFileInfo(b.path).fileName();
        const int fileNameCmp = nameCompare(nameA, nameB);
        return fileNameCmp != 0 ? fileNameCmp < 0 : a.path < b.path;
    });
}

void LibraryModel::rebuildAlbumSummaries() {
    m_albumSummaries.clear();
    for (const Track &track : m_allTracks) {
        AlbumSummary &summary = m_albumSummaries[albumGroupKey(track)];
        if (summary.trackCount == 0) {
            summary.artist = albumArtistName(track);
            summary.album = track.album.isEmpty() ? QFileInfo(track.folder).fileName() : track.album;
        }
        const QString artist = albumArtistName(track).trimmed();
        if (!artist.isEmpty())
            summary.artists.insert(artist.toCaseFolded());
        if (summary.year == 0 && track.year > 0)
            summary.year = track.year;
        if (summary.coverArtPath.isEmpty() && !track.coverArtPath.isEmpty())
            summary.coverArtPath = track.coverArtPath;
        if (track.durationMs > 0)
            summary.durationMs += track.durationMs;
        summary.sizeBytes += std::max<qint64>(0, track.size);
        if (track.bitrateKbps > 0) {
            if (track.durationMs > 0) {
                summary.bitrateDurationSum += static_cast<qint64>(track.bitrateKbps) * track.durationMs;
                summary.bitrateDurationMs += track.durationMs;
            }
            summary.bitrateSum += track.bitrateKbps;
            ++summary.bitrateCount;
        }
        const QString format = trackFormat(track);
        if (!format.isEmpty())
            summary.formats.insert(format);
        ++summary.trackCount;
    }
}

void LibraryModel::setFilter(const QString &folderPath, const QString &searchQuery) {
    const QString cleanedFolder = folderPath.isEmpty() ? QString() : cleanFolderPath(folderPath);
    if (m_folderFilter == cleanedFolder && m_searchQuery == searchQuery)
        return;
    m_folderFilter = cleanedFolder;
    m_searchQuery = searchQuery;
    refilter();
}

void LibraryModel::refilter() {
    beginResetModel();
    m_filtered.clear();
    const QStringList terms = m_searchQuery.trimmed().split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    for (int i = 0; i < m_allTracks.size(); ++i) {
        const Track &t = m_allTracks[i];
        if (matchesFolder(t, m_folderFilter) && matchesSearch(t, terms))
            m_filtered.append(i);
    }
    endResetModel();

    // Exact pixel height of the library ListView content. The view only knows
    // delegate heights for rows it has instantiated, so without this the
    // bottom of a long list is unreachable by wheel/scrollbar.
    qreal heightPx = 0;
    for (int row = 0; row < m_filtered.size(); ++row) {
        heightPx += trackStripHeight()
                  + (albumHeaderAtRow(row) ? albumHeaderHeight() : 0);
    }
    if (!m_filtered.isEmpty())
        heightPx += rowSpacing() * (m_filtered.size() - 1);
    if (heightPx != m_contentHeightPx) {
        m_contentHeightPx = heightPx;
        emit contentHeightPxChanged();
    }
    emit countsChanged();
}

bool LibraryModel::matchesFolder(const Track &track, const QString &folderPath) {
    if (folderPath.isEmpty())
        return true;
    const QString tf = cleanFolderPath(track.folder);
    return tf == folderPath || tf.startsWith(folderPath + QLatin1Char('/'));
}

bool LibraryModel::matchesSearch(const Track &track, const QStringList &terms) {
    if (terms.isEmpty())
        return true;
    for (const QString &term : terms) {
        if (!track.title.contains(term, Qt::CaseInsensitive)
            && !track.artist.contains(term, Qt::CaseInsensitive)
            && !track.album.contains(term, Qt::CaseInsensitive)
            && (track.year <= 0 || !QString::number(track.year).contains(term, Qt::CaseInsensitive))
            && !track.path.contains(term, Qt::CaseInsensitive)) {
            return false;
        }
    }
    return true;
}

QString LibraryModel::subtitleFor(const Track &track) {
    return trackSubtitle(track);
}

Track LibraryModel::trackAt(int row) const {
    if (row < 0 || row >= m_filtered.size())
        return {};
    return m_allTracks[m_filtered[row]];
}

QString LibraryModel::pathAtRow(int row) const {
    return trackAt(row).path;
}

int LibraryModel::rowForPath(const QString &path) const {
    const auto it = m_indexByPath.constFind(path);
    if (it == m_indexByPath.constEnd())
        return -1;
    return m_filtered.indexOf(it.value());
}

bool LibraryModel::albumHeaderAtRow(int row) const {
    if (row < 0 || row >= m_filtered.size())
        return false;
    const Track &t = m_allTracks[m_filtered[row]];
    return row == 0
        || albumGroupKey(t) != albumGroupKey(m_allTracks[m_filtered[row - 1]]);
}

int LibraryModel::albumFirstRowFor(int row) const {
    if (row < 0 || row >= m_filtered.size())
        return -1;
    const QString key = albumGroupKey(m_allTracks[m_filtered[row]]);
    int first = row;
    while (first > 0 && albumGroupKey(m_allTracks[m_filtered[first - 1]]) == key)
        --first;
    return first;
}

int LibraryModel::albumLastRowFor(int row) const {
    if (row < 0 || row >= m_filtered.size())
        return -1;
    const QString key = albumGroupKey(m_allTracks[m_filtered[row]]);
    int last = row;
    while (last + 1 < m_filtered.size()
           && albumGroupKey(m_allTracks[m_filtered[last + 1]]) == key)
        ++last;
    return last;
}

QVariantList LibraryModel::artistPathsForRow(int row) const {
    // Every track whose album artist matches the cursor row's, across all
    // folders and regardless of the active filter, in global library order:
    // whole albums grouped by folder, oldest year first, as displayed.
    QVariantList paths;
    if (row < 0 || row >= m_filtered.size())
        return paths;
    const auto artistOf = [](const Track &t) {
        const QString name = albumArtistName(t);
        return name.isEmpty() ? t.artist.trimmed() : name.trimmed();
    };
    const QString artist = artistOf(trackAt(row));
    if (artist.isEmpty())
        return paths;
    for (const Track &t : m_allTracks) {
        if (artistOf(t).compare(artist, Qt::CaseInsensitive) == 0)
            paths.append(t.path);
    }
    return paths;
}

Track LibraryModel::trackForPath(const QString &path) const {
    const auto it = m_indexByPath.constFind(path);
    return it == m_indexByPath.constEnd() ? Track{} : m_allTracks[it.value()];
}

QList<Track> LibraryModel::tracksForAlbumPath(const QString &path) const {
    const Track selected = trackForPath(path);
    if (selected.path.isEmpty())
        return {};
    const QString group = albumGroupKey(selected);
    QList<Track> result;
    for (const Track &track : m_allTracks) {
        if (albumGroupKey(track) == group)
            result.append(track);
    }
    return result;
}

QList<Track> LibraryModel::filteredTracks() const {
    QList<Track> result;
    result.reserve(m_filtered.size());
    for (int idx : m_filtered)
        result.append(m_allTracks[idx]);
    return result;
}

QList<Track> LibraryModel::tracksInFolder(const QString &folderPath) const {
    const QString cleaned = folderPath.isEmpty() ? QString() : cleanFolderPath(folderPath);
    QList<Track> result;
    for (const Track &t : m_allTracks) {
        if (matchesFolder(t, cleaned))
            result.append(t);
    }
    return result;
}

QHash<QString, Track> LibraryModel::cachedTracksByPath() const {
    QHash<QString, Track> cache;
    cache.reserve(m_allTracks.size());
    for (const Track &t : m_allTracks)
        cache.insert(t.path, t);
    return cache;
}

// ---------------- QueueModel ----------------

QueueModel::QueueModel(QObject *parent) : QAbstractListModel(parent) {}

int QueueModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_tracks.size();
}

QVariant QueueModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_tracks.size())
        return {};
    const Track &t = m_tracks[index.row()];
    switch (role) {
    case PathRole:
        return t.path;
    case TitleRole:
        return t.title;
    case ArtistRole:
        return t.artist;
    case AlbumRole:
        return t.album;
    case SubtitleRole:
        return subtitleFor(t);
    case DurationMsRole:
        return t.durationMs;
    case DurationTextRole:
        return formatDuration(t.durationMs);
    case CurrentRole:
        return index.row() == m_currentIndex;
    case CoverArtUrlRole:
        return t.coverArtPath.isEmpty() ? QUrl() : QUrl::fromLocalFile(t.coverArtPath);
    default:
        return {};
    }
}

QHash<int, QByteArray> QueueModel::roleNames() const {
    return {
        {PathRole, "path"},
        {TitleRole, "title"},
        {ArtistRole, "artist"},
        {AlbumRole, "album"},
        {SubtitleRole, "subtitle"},
        {DurationMsRole, "durationMs"},
        {DurationTextRole, "durationText"},
        {CurrentRole, "current"},
        {CoverArtUrlRole, "coverArtUrl"},
    };
}

Track QueueModel::trackAt(int index) const {
    if (index < 0 || index >= m_tracks.size())
        return {};
    return m_tracks[index];
}

void QueueModel::setQueue(const QList<Track> &tracks, int currentIndex) {
    beginResetModel();
    m_tracks = tracks;
    m_currentIndex = (currentIndex >= 0 && currentIndex < m_tracks.size()) ? currentIndex : -1;
    endResetModel();
    emit countChanged();
    emit currentIndexChanged();
}

void QueueModel::appendTracks(const QList<Track> &tracks) {
    if (tracks.isEmpty())
        return;
    const int first = m_tracks.size();
    const int last = first + tracks.size() - 1;
    beginInsertRows(QModelIndex(), first, last);
    m_tracks.append(tracks);
    endInsertRows();
    emit countChanged();
}

void QueueModel::insertTracks(int row, const QList<Track> &tracks) {
    if (tracks.isEmpty())
        return;
    const int insertionRow = std::clamp(row, 0, static_cast<int>(m_tracks.size()));
    beginInsertRows(QModelIndex(), insertionRow, insertionRow + tracks.size() - 1);
    for (int i = 0; i < tracks.size(); ++i)
        m_tracks.insert(insertionRow + i, tracks[i]);
    if (m_currentIndex >= insertionRow)
        m_currentIndex += tracks.size();
    endInsertRows();
    emit countChanged();
    emit currentIndexChanged();
}

void QueueModel::setCurrentIndex(int index) {
    const int next = (index >= 0 && index < m_tracks.size()) ? index : -1;
    if (m_currentIndex == next)
        return;
    const int prev = m_currentIndex;
    m_currentIndex = next;
    if (prev >= 0 && prev < m_tracks.size())
        emit dataChanged(this->index(prev), this->index(prev), {CurrentRole});
    if (next >= 0 && next < m_tracks.size())
        emit dataChanged(this->index(next), this->index(next), {CurrentRole});
    emit currentIndexChanged();
}

bool QueueModel::removeAt(int index) {
    if (index < 0 || index >= m_tracks.size())
        return false;
    beginRemoveRows(QModelIndex(), index, index);
    m_tracks.removeAt(index);
    if (m_tracks.isEmpty()) {
        m_currentIndex = -1;
    } else if (index < m_currentIndex) {
        --m_currentIndex;
    } else if (index == m_currentIndex && m_currentIndex >= m_tracks.size()) {
        m_currentIndex = m_tracks.size() - 1;
    }
    endRemoveRows();
    if (m_currentIndex >= 0)
        emit dataChanged(this->index(m_currentIndex), this->index(m_currentIndex), {CurrentRole});
    emit countChanged();
    emit currentIndexChanged();
    return true;
}

bool QueueModel::moveItem(int from, int to) {
    if (from < 0 || from >= m_tracks.size() || to < 0 || to >= m_tracks.size() || from == to)
        return false;
    const int dest = to > from ? to + 1 : to;
    if (!beginMoveRows(QModelIndex(), from, from, QModelIndex(), dest))
        return false;
    m_tracks.move(from, to);
    if (m_currentIndex == from) {
        m_currentIndex = to;
    } else if (from < m_currentIndex && to >= m_currentIndex) {
        --m_currentIndex;
    } else if (from > m_currentIndex && to <= m_currentIndex) {
        ++m_currentIndex;
    }
    endMoveRows();
    emit currentIndexChanged();
    return true;
}

void QueueModel::clear() {
    if (m_tracks.isEmpty())
        return;
    beginResetModel();
    m_tracks.clear();
    m_currentIndex = -1;
    endResetModel();
    emit countChanged();
    emit currentIndexChanged();
}

void QueueModel::updateTracks(const QHash<QString, Track> &byPath) {
    for (int i = 0; i < m_tracks.size(); ++i) {
        auto it = byPath.constFind(m_tracks[i].path);
        if (it != byPath.constEnd()) {
            m_tracks[i] = it.value();
            const QModelIndex idx = index(i);
            emit dataChanged(idx, idx);
        }
    }
}

QString QueueModel::subtitleFor(const Track &track) {
    return trackSubtitle(track);
}
