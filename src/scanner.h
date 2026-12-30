#pragma once

#include "track.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QStringList>
#include <atomic>
#include <memory>

class LibraryScanner : public QObject {
    Q_OBJECT

public:
    explicit LibraryScanner(QObject *parent = nullptr);
    ~LibraryScanner() override;

    void startScan(const QStringList &roots, const QHash<QString, Track> &cachedByPath,
                   const QString &ffprobeExecutable = {}, const QString &artworkDirectory = {},
                   const QString &ffmpegExecutable = {});
    void cancel();

    static bool isAudioFile(const QString &fileName);
    static Track fallbackTrackFromPath(const QString &filePath, const QString &rootPath);
    static Track parseFfprobeOutput(const Track &base, const QByteArray &json);

signals:
    void discoveryReady(quint64 generation, const QList<Track> &tracks);
    void metadataBatch(quint64 generation, const QList<Track> &tracks, int done, int total);
    void scanFinished(quint64 generation);

private:
    quint64 m_generation = 0;
    std::shared_ptr<std::atomic_bool> m_cancelled;
};
