#include "qtaudioengine.h"

#include <QAudioOutput>
#include <QMediaPlayer>
#include <QUrl>
#include <algorithm>

QtAudioEngine::QtAudioEngine(QObject *parent) : AudioEngine(parent) {}

QtAudioEngine::~QtAudioEngine() = default;

void QtAudioEngine::ensurePlayer() {
    if (m_player)
        return;

    m_audio = new QAudioOutput(this);
    m_audio->setVolume(static_cast<float>(m_volume));
    m_audio->setMuted(m_muted);

    m_player = new QMediaPlayer(this);
    m_player->setAudioOutput(m_audio);

    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        const bool nowPlaying = state == QMediaPlayer::PlayingState;
        if (m_playing != nowPlaying) {
            m_playing = nowPlaying;
            emit playingChanged(m_playing);
        }
    });
    connect(m_player, &QMediaPlayer::positionChanged, this, &AudioEngine::positionChanged);
    connect(m_player, &QMediaPlayer::durationChanged, this, &AudioEngine::durationChanged);
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::EndOfMedia)
            emit mediaEnded();
    });
    connect(m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error, const QString &errorString) {
        if (!errorString.isEmpty())
            emit errorOccurred(errorString);
    });
}

void QtAudioEngine::playTrack(const QString &filePath) {
    ensurePlayer();
    m_player->setSource(QUrl::fromLocalFile(filePath));
    m_player->play();
}

void QtAudioEngine::play() {
    if (!m_player)
        return;
    m_player->play();
}

void QtAudioEngine::pause() {
    if (!m_player)
        return;
    m_player->pause();
}

void QtAudioEngine::stop() {
    if (!m_player)
        return;
    m_player->stop();
}

void QtAudioEngine::seek(qint64 positionMs) {
    if (!m_player)
        return;
    m_player->setPosition(std::max<qint64>(0, positionMs));
}

void QtAudioEngine::setVolume(double volume) {
    m_volume = std::clamp(volume, 0.0, 1.0);
    if (m_audio)
        m_audio->setVolume(static_cast<float>(m_volume));
}

void QtAudioEngine::setMuted(bool muted) {
    m_muted = muted;
    if (m_audio)
        m_audio->setMuted(muted);
}

bool QtAudioEngine::isPlaying() const {
    return m_playing;
}
