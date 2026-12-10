#pragma once

#include "audioengine.h"

class QAudioOutput;
class QAudioBuffer;
class QAudioBufferOutput;
class QMediaPlayer;

#include <QVector>

// Lazily creates QMediaPlayer and QAudioOutput on first playback so startup
// never pays Qt Multimedia's GPU/FFmpeg probing cost before audio is needed.
class QtAudioEngine : public AudioEngine {
    Q_OBJECT

public:
    explicit QtAudioEngine(QObject *parent = nullptr);
    ~QtAudioEngine() override;

    void playTrack(const QString &filePath) override;
    void play() override;
    void pause() override;
    void stop() override;
    void seek(qint64 positionMs) override;
    void setVolume(double volume) override;
    void setMuted(bool muted) override;
    bool isPlaying() const override;

private:
    void ensurePlayer();
    void processAudioBuffer(const QAudioBuffer &buffer);
    void publishVisualizerLevels();

    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audio = nullptr;
    QAudioBufferOutput *m_bufferOutput = nullptr;
    double m_volume = 0.85;
    bool m_muted = false;
    bool m_playing = false;
    QVector<float> m_visualizerLevels;
};
