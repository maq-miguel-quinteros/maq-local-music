#pragma once

#include <QMetaType>
#include <QString>

struct Track {
    QString path;
    QString folder;
    QString title;
    QString artist;
    QString albumArtist;
    QString album;
    QString lyrics;
    QString codecName;
    QString coverArtPath;
    int trackNumber = 0;
    int year = 0;
    int bitrateKbps = 0;
    bool hasEmbeddedArtwork = false;
    qint64 durationMs = 0;
    qint64 modifiedMs = 0;
    qint64 size = 0;
    bool metadataLoaded = false;

    bool operator==(const Track &other) const {
        return path == other.path && folder == other.folder && title == other.title
            && artist == other.artist && albumArtist == other.albumArtist
            && album == other.album && lyrics == other.lyrics && codecName == other.codecName
            && coverArtPath == other.coverArtPath && trackNumber == other.trackNumber
            && year == other.year && bitrateKbps == other.bitrateKbps
            && hasEmbeddedArtwork == other.hasEmbeddedArtwork
            && durationMs == other.durationMs && modifiedMs == other.modifiedMs
            && size == other.size && metadataLoaded == other.metadataLoaded;
    }
};

Q_DECLARE_METATYPE(Track)

inline QString formatDuration(qint64 ms) {
    if (ms <= 0)
        return QStringLiteral("0:00");
    const qint64 totalSeconds = ms / 1000;
    const qint64 hours = totalSeconds / 3600;
    const qint64 minutes = (totalSeconds % 3600) / 60;
    const qint64 seconds = totalSeconds % 60;
    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QLatin1Char('0'))
            .arg(seconds, 2, 10, QLatin1Char('0'));
    }
    return QStringLiteral("%1:%2")
        .arg(minutes)
        .arg(seconds, 2, 10, QLatin1Char('0'));
}
