#include "scanner.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QPointer>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QtConcurrent/QtConcurrentRun>

namespace {

const QSet<QString> &audioExtensions() {
    static const QSet<QString> exts{
        QStringLiteral("mp3"),  QStringLiteral("flac"), QStringLiteral("ogg"), QStringLiteral("opus"),
        QStringLiteral("m4a"),  QStringLiteral("aac"),  QStringLiteral("wav"), QStringLiteral("wma"),
        QStringLiteral("aiff"), QStringLiteral("aif"),  QStringLiteral("wv"),  QStringLiteral("ape"),
        QStringLiteral("alac"), QStringLiteral("oga"),
    };
    return exts;
}

QString tagValue(const QJsonObject &tags, std::initializer_list<const char *> keys) {
    for (const char *key : keys) {
        const QString k = QLatin1String(key);
        for (auto it = tags.begin(); it != tags.end(); ++it) {
            if (it.key().compare(k, Qt::CaseInsensitive) == 0) {
                const QString value = it.value().toString().trimmed();
                if (!value.isEmpty())
                    return value;
            }
        }
    }
    return {};
}

int parseTrackNumber(const QString &raw) {
    if (raw.isEmpty())
        return 0;
    const QString head = raw.section(QLatin1Char('/'), 0, 0).trimmed();
    bool ok = false;
    const int n = head.toInt(&ok);
    return ok && n > 0 ? n : 0;
}

Track probeWithFfprobe(const Track &base, const QString &ffprobePath, const std::atomic_bool *cancelled) {
    if (ffprobePath.isEmpty() || (cancelled && cancelled->load()))
        return base;

    QProcess proc;
    proc.start(ffprobePath, {
        QStringLiteral("-v"), QStringLiteral("quiet"),
        QStringLiteral("-print_format"), QStringLiteral("json"),
        QStringLiteral("-show_format"),
        base.path
    });

    if (!proc.waitForStarted(1500))
        return base;

    while (proc.state() != QProcess::NotRunning) {
        if (cancelled && cancelled->load()) {
            proc.kill();
            proc.waitForFinished(300);
            return base;
        }
        proc.waitForFinished(80);
    }

    if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0)
        return base;

    return LibraryScanner::parseFfprobeOutput(base, proc.readAllStandardOutput());
}

} // namespace

LibraryScanner::LibraryScanner(QObject *parent) : QObject(parent) {}

LibraryScanner::~LibraryScanner() {
    cancel();
}

void LibraryScanner::cancel() {
    if (m_cancelled)
        m_cancelled->store(true);
}

bool LibraryScanner::isAudioFile(const QString &fileName) {
    const QString ext = QFileInfo(fileName).suffix().toLower();
    return audioExtensions().contains(ext);
}

Track LibraryScanner::fallbackTrackFromPath(const QString &filePath, const QString &rootPath) {
    const QFileInfo info(filePath);
    Track t;
    t.path = QDir::cleanPath(info.absoluteFilePath());
    t.folder = QDir::cleanPath(info.absolutePath());
    t.size = info.size();
    t.modifiedMs = info.lastModified().toMSecsSinceEpoch();

    QString title = info.completeBaseName();
    static const QRegularExpression prefixRe(QStringLiteral("^(\\d{1,3})\\s*[.\\-_]+\\s*(.+)$"));
    const QRegularExpressionMatch m = prefixRe.match(title);
    if (m.hasMatch()) {
        t.trackNumber = m.captured(1).toInt();
        title = m.captured(2).trimmed();
    }
    t.title = title.isEmpty() ? info.fileName() : title;

    const QString cleanRoot = QDir::cleanPath(rootPath);
    if (t.folder.startsWith(cleanRoot + QLatin1Char('/'))) {
        const QString relDir = t.folder.mid(cleanRoot.size() + 1);
        const QStringList parts = relDir.split(QLatin1Char('/'), Qt::SkipEmptyParts);
        if (parts.size() >= 2) {
            t.artist = parts.at(parts.size() - 2);
            t.album = parts.last();
        } else if (parts.size() == 1) {
            t.album = parts.first();
        }
    }
    return t;
}

Track LibraryScanner::parseFfprobeOutput(const Track &base, const QByteArray &json) {
    Track result = base;
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return result;

    const QJsonObject format = doc.object().value(QStringLiteral("format")).toObject();
    const QString durationStr = format.value(QStringLiteral("duration")).toString();
    if (!durationStr.isEmpty()) {
        bool ok = false;
        const double seconds = durationStr.toDouble(&ok);
        if (ok && seconds > 0.0)
            result.durationMs = static_cast<qint64>(seconds * 1000.0);
    }

    const QJsonObject tags = format.value(QStringLiteral("tags")).toObject();
    if (const QString title = tagValue(tags, {"title"}); !title.isEmpty())
        result.title = title;
    if (const QString artist = tagValue(tags, {"artist", "album_artist", "performer"}); !artist.isEmpty())
        result.artist = artist;
    if (const QString album = tagValue(tags, {"album"}); !album.isEmpty())
        result.album = album;
    if (const int trackNum = parseTrackNumber(tagValue(tags, {"track", "tracknumber"})); trackNum > 0)
        result.trackNumber = trackNum;

    result.metadataLoaded = true;
    return result;
}

void LibraryScanner::startScan(const QStringList &roots, const QHash<QString, Track> &cachedByPath,
                               const QString &ffprobeExecutable) {
    cancel();
    const quint64 generation = ++m_generation;
    auto cancelled = std::make_shared<std::atomic_bool>(false);
    m_cancelled = cancelled;

    const QString ffprobe = ffprobeExecutable.isEmpty()
        ? QStandardPaths::findExecutable(QStringLiteral("ffprobe"))
        : ffprobeExecutable;

    QPointer<LibraryScanner> guard(this);
    Q_UNUSED(QtConcurrent::run([guard, generation, roots, cachedByPath, ffprobe, cancelled]() {
        QList<Track> discovered;
        QSet<QString> seenFiles;
        QSet<QString> seenDirs;

        for (const QString &rawRoot : roots) {
            if (cancelled->load())
                return;
            const QFileInfo rootInfo(rawRoot);
            if (!rootInfo.exists() || !rootInfo.isDir())
                continue;

            const QString cleanRoot = QDir::cleanPath(rootInfo.absoluteFilePath());
            QStringList dirStack{cleanRoot};
            while (!dirStack.isEmpty()) {
                if (cancelled->load())
                    return;
                const QString currentDir = dirStack.takeLast();
                const QString canonical = QFileInfo(currentDir).canonicalFilePath();
                if (canonical.isEmpty() || seenDirs.contains(canonical))
                    continue;
                seenDirs.insert(canonical);

                QDir dir(currentDir);
                const QFileInfoList entries = dir.entryInfoList(
                    QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable,
                    QDir::Name | QDir::IgnoreCase);
                for (const QFileInfo &info : entries) {
                    if (cancelled->load())
                        return;
                    if (info.isDir()) {
                        dirStack.append(info.absoluteFilePath());
                        continue;
                    }
                    if (!LibraryScanner::isAudioFile(info.fileName()))
                        continue;
                    const QString cleanPath = QDir::cleanPath(info.absoluteFilePath());
                    if (seenFiles.contains(cleanPath))
                        continue;
                    seenFiles.insert(cleanPath);

                    const qint64 mtime = info.lastModified().toMSecsSinceEpoch();
                    const qint64 size = info.size();
                    auto cachedIt = cachedByPath.constFind(cleanPath);
                    if (cachedIt != cachedByPath.constEnd() && cachedIt->size == size
                        && cachedIt->modifiedMs == mtime && cachedIt->metadataLoaded) {
                        discovered.append(*cachedIt);
                    } else {
                        discovered.append(LibraryScanner::fallbackTrackFromPath(cleanPath, cleanRoot));
                    }
                }
            }
        }

        if (cancelled->load())
            return;

        if (guard) {
            QMetaObject::invokeMethod(guard, [guard, generation, discovered]() {
                if (guard)
                    emit guard->discoveryReady(generation, discovered);
            }, Qt::QueuedConnection);
        }

        QList<Track> toProbe;
        for (const Track &t : discovered) {
            if (!t.metadataLoaded)
                toProbe.append(t);
        }

        const int total = toProbe.size();
        if (total > 0 && !ffprobe.isEmpty()) {
            QList<Track> batch;
            batch.reserve(12);
            for (int i = 0; i < total; ++i) {
                if (cancelled->load())
                    return;
                Track probed = probeWithFfprobe(toProbe[i], ffprobe, cancelled.get());
                if (cancelled->load())
                    return;
                if (probed.metadataLoaded)
                    batch.append(probed);

                const int done = i + 1;
                if (batch.size() >= 12 || done == total) {
                    const QList<Track> sendBatch = batch;
                    batch.clear();
                    if (guard) {
                        QMetaObject::invokeMethod(guard, [guard, generation, sendBatch, done, total]() {
                            if (guard)
                                emit guard->metadataBatch(generation, sendBatch, done, total);
                        }, Qt::QueuedConnection);
                    }
                }
            }
        }

        if (!cancelled->load() && guard) {
            QMetaObject::invokeMethod(guard, [guard, generation]() {
                if (guard)
                    emit guard->scanFinished(generation);
            }, Qt::QueuedConnection);
        }
    }));
}
