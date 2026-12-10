#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

// Abstract audio playback interface so production lazily creates Qt Multimedia
// only on first playback and tests can run offscreen with no audio daemon.
class AudioEngine : public QObject {
    Q_OBJECT

public:
    explicit AudioEngine(QObject *parent = nullptr) : QObject(parent) {}
    ~AudioEngine() override = default;

    virtual void playTrack(const QString &filePath) = 0;
    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void stop() = 0;
    virtual void seek(qint64 positionMs) = 0;
    virtual void setVolume(double volume) = 0;
    virtual void setMuted(bool muted) = 0;
    virtual bool isPlaying() const = 0;

signals:
    void playingChanged(bool playing);
    void positionChanged(qint64 positionMs);
    void durationChanged(qint64 durationMs);
    void mediaEnded();
    void errorOccurred(const QString &message);
    void visualizerLevelsChanged(const QVariantList &levels);
};
