#include "qtaudioengine.h"

#include <QAudioBuffer>
#include <QAudioBufferOutput>
#include <QAudioOutput>
#include <QAudioFormat>
#include <QMediaPlayer>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <complex>

namespace {
constexpr int fftSize = 512;
constexpr int visualizerBandCount = 12;
}

QtAudioEngine::QtAudioEngine(QObject *parent)
    : AudioEngine(parent), m_visualizerLevels(visualizerBandCount, 0.0f) {}

QtAudioEngine::~QtAudioEngine() = default;

void QtAudioEngine::ensurePlayer() {
    if (m_player)
        return;

    m_audio = new QAudioOutput(this);
    m_audio->setVolume(static_cast<float>(m_volume));
    m_audio->setMuted(m_muted);

    m_player = new QMediaPlayer(this);
    m_player->setAudioOutput(m_audio);
    m_bufferOutput = new QAudioBufferOutput(this);
    m_player->setAudioBufferOutput(m_bufferOutput);

    connect(m_bufferOutput, &QAudioBufferOutput::audioBufferReceived, this,
            &QtAudioEngine::processAudioBuffer);

    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        const bool nowPlaying = state == QMediaPlayer::PlayingState;
        if (m_playing != nowPlaying) {
            m_playing = nowPlaying;
            emit playingChanged(m_playing);
            if (!m_playing) {
                m_visualizerLevels.fill(0.0f);
                publishVisualizerLevels();
            }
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

void QtAudioEngine::processAudioBuffer(const QAudioBuffer &buffer) {
    const QAudioFormat format = buffer.format();
    const int frames = static_cast<int>(buffer.frameCount());
    const int channels = format.channelCount();
    const int bytesPerSample = format.bytesPerSample();
    if (!buffer.isValid() || frames <= 0 || channels <= 0 || bytesPerSample <= 0) {
        m_visualizerLevels.fill(0.0f);
        publishVisualizerLevels();
        return;
    }

    const auto *bytes = buffer.constData<char>();
    QVector<std::complex<double>> spectrum(fftSize);
    const int samples = std::min(frames, fftSize);
    for (int i = 0; i < samples; ++i) {
        double mono = 0.0;
        for (int channel = 0; channel < channels; ++channel) {
            const qsizetype offset = (static_cast<qsizetype>(i) * channels + channel) * bytesPerSample;
            mono += format.normalizedSampleValue(bytes + offset);
        }
        mono /= channels;
        const double window = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / (fftSize - 1));
        spectrum[i] = std::complex<double>(mono * window, 0.0);
    }

    for (int i = 1, j = 0; i < fftSize; ++i) {
        int bit = fftSize >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(spectrum[i], spectrum[j]);
    }
    for (int length = 2; length <= fftSize; length <<= 1) {
        const double angle = -2.0 * M_PI / length;
        const std::complex<double> step(std::cos(angle), std::sin(angle));
        for (int start = 0; start < fftSize; start += length) {
            std::complex<double> twiddle(1.0, 0.0);
            for (int offset = 0; offset < length / 2; ++offset) {
                const auto even = spectrum[start + offset];
                const auto odd = spectrum[start + offset + length / 2] * twiddle;
                spectrum[start + offset] = even + odd;
                spectrum[start + offset + length / 2] = even - odd;
                twiddle *= step;
            }
        }
    }

    for (int band = 0; band < visualizerBandCount; ++band) {
        const double range = static_cast<double>(fftSize / 2 - 2);
        const int low = 2 + static_cast<int>(std::floor(range * band / visualizerBandCount));
        const int high = std::max(low + 1, 2 + static_cast<int>(std::floor(range * (band + 1) / visualizerBandCount)));
        double power = 0.0;
        int count = 0;
        for (int bin = low; bin < std::min(high, fftSize / 2); ++bin) {
            const double magnitude = std::abs(spectrum[bin]) * 2.0 / fftSize;
            power += magnitude * magnitude;
            ++count;
        }
        const double rms = count > 0 ? std::sqrt(power / count) : 0.0;
        const double decibels = 20.0 * std::log10(std::max(rms, 1e-6));
        const float target = static_cast<float>(std::clamp((decibels + 60.0) / 60.0, 0.0, 1.0));
        const float previous = m_visualizerLevels.value(band, 0.0f);
        m_visualizerLevels[band] = target > previous ? previous * 0.35f + target * 0.65f
                                                     : previous * 0.82f + target * 0.18f;
    }
    publishVisualizerLevels();
}

void QtAudioEngine::publishVisualizerLevels() {
    QVariantList values;
    values.reserve(m_visualizerLevels.size());
    for (float value : m_visualizerLevels)
        values.append(value);
    emit visualizerLevelsChanged(values);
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
