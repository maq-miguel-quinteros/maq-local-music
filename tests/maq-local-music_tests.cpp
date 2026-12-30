#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "audioengine.h"
#include "backend.h"
#include "filepicker.h"
#include "numpadfilter.h"
#include "qtfilepicker.h"
#include "scanner.h"
#include "theme.h"
#include "translator.h"
#ifdef Q_OS_LINUX
#include "omarchythemeadapter.h"
#endif

namespace {

class FakeAudioEngine : public AudioEngine {
    Q_OBJECT

public:
    explicit FakeAudioEngine(QObject *parent = nullptr) : AudioEngine(parent) {}

    void playTrack(const QString &filePath) override {
        playedTracks << filePath;
        m_playing = true;
        emit playingChanged(true);
    }
    void play() override {
        m_playing = true;
        emit playingChanged(true);
    }
    void pause() override {
        m_playing = false;
        emit playingChanged(false);
    }
    void stop() override {
        ++stopCalls;
        m_playing = false;
        emit playingChanged(false);
    }
    void seek(qint64 positionMs) override {
        lastSeekMs = positionMs;
        emit positionChanged(positionMs);
    }
    void setVolume(double volume) override { lastVolume = volume; }
    void setMuted(bool muted) override { lastMuted = muted; }
    bool isPlaying() const override { return m_playing; }

    void triggerMediaEnded() { emit mediaEnded(); }
    void triggerPosition(qint64 posMs) { emit positionChanged(posMs); }
    void triggerVisualizerLevels(const QVariantList &levels) { emit visualizerLevelsChanged(levels); }

    QStringList playedTracks;
    int stopCalls = 0;
    qint64 lastSeekMs = -1;
    double lastVolume = -1.0;
    bool lastMuted = false;
    bool m_playing = false;
};

class FakeFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit FakeFilePicker(QObject *parent = nullptr) : FilePicker(parent) {}

    void pickFolder(const QString &title, QWindow *) override {
        lastTitle = title;
        ++pickCalls;
        if (!nextError.isEmpty()) {
            const QString err = nextError;
            nextError.clear();
            emit failed(err);
        } else if (!nextFolder.isEmpty()) {
            const QString folder = nextFolder;
            nextFolder.clear();
            emit folderPicked(folder);
        } else {
            emit cancelled();
        }
    }

    QString lastTitle;
    QString nextFolder;
    QString nextError;
    int pickCalls = 0;
};

QString fakeFfprobe(const QString &directory) {
    Q_UNUSED(directory);
    QString command = QCoreApplication::applicationDirPath() + "/maq-local-music_fake_ffprobe";
#ifdef Q_OS_WIN
    command += ".exe";
#endif
    return command;
}

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class MaqLocalMusicTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void resolvesAppBundledMediaTools() {
        const QString appDir = QCoreApplication::applicationDirPath();
        QString suffix;
#ifdef Q_OS_WIN
        suffix = QStringLiteral(".exe");
#endif
        const QString source = appDir + QStringLiteral("/maq-local-music_fake_ffprobe") + suffix;
        const QString destination = appDir + QStringLiteral("/ffprobe") + suffix;
        QVERIFY(QFile::exists(source));
        QVERIFY(QFile::remove(destination) || !QFile::exists(destination));
        QVERIFY(QFile::copy(source, destination));
        QCOMPARE(Backend::resolveMediaTool(QStringLiteral("ffprobe")), QDir::cleanPath(destination));
        QVERIFY(QFile::remove(destination));
    }

    void scannerParsesFallbackAndFfprobeMetadata() {
        QTemporaryDir fallbackDir;
        QVERIFY(fallbackDir.isValid());
        const QString fallbackRoot = fallbackDir.path();
        const QString fallbackPath = QDir(fallbackRoot).filePath(
            "Daft Punk/Discovery/01 - One More Time.flac");
        const Track fallback = LibraryScanner::fallbackTrackFromPath(
            fallbackPath, fallbackRoot);
        QCOMPARE(fallback.title, QString("One More Time"));
        QCOMPARE(fallback.trackNumber, 1);
        QCOMPARE(fallback.artist, QString("Daft Punk"));
        QCOMPARE(fallback.album, QString("Discovery"));

        const QByteArray json = R"({"format":{"duration":"320.25","bit_rate":"192000","tags":{"TITLE":"One More Time","ARTIST":"Daft Punk","ALBUM_ARTIST":"Daft Punk","ALBUM":"Discovery","TRACK":"1/14","LYRICS":"[00:01.20]First line\n[00:02.40]Second line"}},"streams":[{"codec_type":"audio","codec_name":"mp3","bit_rate":"192000","disposition":{"attached_pic":0}},{"codec_type":"video","codec_name":"mjpeg","disposition":{"attached_pic":1}}]})";
        const Track parsed = LibraryScanner::parseFfprobeOutput(fallback, json);
        QVERIFY(parsed.metadataLoaded);
        QCOMPARE(parsed.durationMs, qint64(320250));
        QCOMPARE(parsed.title, QString("One More Time"));
        QCOMPARE(parsed.artist, QString("Daft Punk"));
        QCOMPARE(parsed.albumArtist, QString("Daft Punk"));
        QCOMPARE(parsed.album, QString("Discovery"));
        QCOMPARE(parsed.trackNumber, 1);
        QCOMPARE(parsed.bitrateKbps, 192);
        QCOMPARE(parsed.codecName, QString("mp3"));
        QVERIFY(parsed.hasEmbeddedArtwork);
        QCOMPARE(parsed.lyrics, QString("[00:01.20]First line\n[00:02.40]Second line"));

        QTemporaryDir artworkDir;
        const QString albumFolder = artworkDir.path() + "/Artist/Record";
        QVERIFY(QDir().mkpath(albumFolder));
        QVERIFY(write(albumFolder + "/cover.png", "fake image data"));
        const Track withFolderCover = LibraryScanner::fallbackTrackFromPath(
            albumFolder + "/01 - Track.mp3", artworkDir.path());
        QCOMPARE(withFolderCover.coverArtPath, albumFolder + "/cover.png");
    }

    void libraryModelGroupsAndSummarizesAlbums() {
        Track first;
        first.path = "/music/Artist/Record/01.mp3";
        first.folder = "/music/Artist/Record";
        first.artist = "Artist";
        first.albumArtist = "Artist";
        first.album = "Record";
        first.title = "First";
        first.trackNumber = 1;
        first.year = 2020;
        first.durationMs = 60000;
        first.bitrateKbps = 160;
        first.codecName = "mp3";
        first.size = 100;
        first.coverArtPath = "/covers/record.jpg";

        Track second = first;
        second.path = "/music/Artist/Record/02.flac";
        second.title = "Second";
        second.trackNumber = 2;
        second.durationMs = 120000;
        second.bitrateKbps = 320;
        second.codecName = "flac";
        second.size = 200;
        second.coverArtPath.clear();

        Track other = first;
        other.path = "/music/Other/Album/01.wav";
        other.folder = "/music/Other/Album";
        other.artist = "Other";
        other.albumArtist = "Other";
        other.album = "Album";
        other.title = "Third";
        other.coverArtPath.clear();

        LibraryModel model;
        model.setTracks({first, second, other});
        QCOMPARE(model.rowCount(), 3);
        QCOMPARE(model.data(model.index(0), LibraryModel::AlbumTitleRole).toString(), QString("Record"));
        QVERIFY(model.data(model.index(0), LibraryModel::AlbumHeaderRole).toBool());
        QCOMPARE(model.data(model.index(0), LibraryModel::AlbumArtistRole).toString(), QString("Artist"));
        QCOMPARE(model.data(model.index(0), LibraryModel::AlbumTrackCountRole).toInt(), 2);
        QCOMPARE(model.data(model.index(0), LibraryModel::AlbumDurationTextRole).toString(), QString("3:00"));
        QCOMPARE(model.data(model.index(0), LibraryModel::AlbumBitrateKbpsRole).toInt(), 267);
        QCOMPARE(model.data(model.index(0), LibraryModel::AlbumFormatsRole).toString(), QString("FLAC · MP3"));
        QCOMPARE(model.data(model.index(0), LibraryModel::AlbumSizeBytesRole).toLongLong(), qint64(300));
        QCOMPARE(model.data(model.index(0), LibraryModel::AlbumCoverUrlRole).toUrl().toLocalFile(),
                 QString("/covers/record.jpg"));
        QCOMPARE(model.tracksForAlbumPath(first.path).size(), 2);
        QVERIFY(!model.data(model.index(1), LibraryModel::AlbumHeaderRole).toBool());
        QVERIFY(model.data(model.index(2), LibraryModel::AlbumHeaderRole).toBool());

        QueueModel queue;
        queue.setQueue({first, other}, 1);
        queue.insertTracks(1, {first, second});
        QCOMPARE(queue.count(), 4);
        QCOMPARE(queue.currentIndex(), 3);
        QCOMPARE(queue.trackAt(1).path, first.path);
        QCOMPARE(queue.trackAt(2).path, second.path);
        QCOMPARE(queue.data(queue.index(0), QueueModel::CoverArtUrlRole).toUrl().toLocalFile(),
                 QString("/covers/record.jpg"));
    }

    void libraryKeepsCompilationUnderOneAlbumHeader() {
        const auto makeTrack = [](const QString &folder, const QString &fileName,
                                  const QString &artist, const QString &album,
                                  int number) {
            Track track;
            track.folder = folder;
            track.path = folder + "/" + fileName;
            track.artist = artist;
            track.album = album;
            track.title = fileName;
            track.trackNumber = number;
            track.year = 2021;
            return track;
        };

        const QString folder = "/music/Various/Compilation";
        const Track first = makeTrack(folder, "01 - Alpha.mp3", "Alpha", "Shared Album", 1);
        const Track second = makeTrack(folder, "02 - Beta.mp3", "Beta", "Shared Album", 2);
        const Track third = makeTrack(folder, "03 - Gamma.mp3", "Gamma", "Shared Album", 3);
        const Track otherOne = makeTrack(folder, "a-01.mp3", "Delta", "Other Album", 1);
        const Track otherTwo = makeTrack(folder, "a-02.mp3", "Delta", "Other Album", 2);

        LibraryModel model;
        // Deliberately unsorted, and without albumArtist tags.
        model.setTracks({third, otherTwo, first, otherOne, second});
        QCOMPARE(model.rowCount(), 5);

        // One header for the compilation's three artists, in track order.
        QVERIFY(model.data(model.index(0), LibraryModel::AlbumHeaderRole).toBool());
        QCOMPARE(model.data(model.index(0), LibraryModel::AlbumTitleRole).toString(),
                 QString("Shared Album"));
        QCOMPARE(model.data(model.index(0), LibraryModel::AlbumTrackCountRole).toInt(), 3);
        QVERIFY(model.data(model.index(0), LibraryModel::AlbumVariousArtistsRole).toBool());
        QVERIFY(!model.data(model.index(3), LibraryModel::AlbumVariousArtistsRole).toBool());
        QVERIFY(!model.data(model.index(1), LibraryModel::AlbumHeaderRole).toBool());
        QVERIFY(!model.data(model.index(2), LibraryModel::AlbumHeaderRole).toBool());
        QCOMPARE(model.data(model.index(1), LibraryModel::TitleRole).toString(),
                 QString("02 - Beta.mp3"));
        QCOMPARE(model.data(model.index(2), LibraryModel::TitleRole).toString(),
                 QString("03 - Gamma.mp3"));

        // The second album of the same folder does not interleave with it.
        QVERIFY(model.data(model.index(3), LibraryModel::AlbumHeaderRole).toBool());
        QCOMPARE(model.data(model.index(3), LibraryModel::AlbumTitleRole).toString(),
                 QString("Other Album"));
        QVERIFY(!model.data(model.index(4), LibraryModel::AlbumHeaderRole).toBool());
        QCOMPARE(model.tracksForAlbumPath(second.path).size(), 3);
    }

    void librarySortsByFolderYearAndTrackNumber() {
        const auto makeTrack = [](const QString &folder, const QString &fileName,
                                  const QString &artist, const QString &album, int year,
                                  int number, const QString &title) {
            Track track;
            track.folder = folder;
            track.path = folder + "/" + fileName;
            track.artist = artist;
            track.albumArtist = artist;
            track.album = album;
            track.title = title;
            track.trackNumber = number;
            track.year = year;
            track.durationMs = 1000;
            return track;
        };

        const QString folderA = "/music/A Folder";
        const QString folderB = "/music/B Folder";
        const Track zedOne = makeTrack(folderA, "z-01.mp3", "Zed", "Later", 2020, 1, "Zed track one");
        const Track aaronTwo = makeTrack(folderA, "a-02.mp3", "Aaron", "Earlier", 2020, 2, "Aaron track two");
        const Track midOld = makeTrack(folderA, "m-01.mp3", "Mid", "Zzz", 2019, 1, "Old track");
        const Track looseA = makeTrack(folderA, "a-loose.mp3", "Zed", "NoNumber", 2020, 0, "Loose A");
        const Track looseB = makeTrack(folderA, "b-loose.mp3", "Aaron", "NoNumber", 2020, 0, "Loose B");
        const Track alphaB = makeTrack(folderB, "alpha.mp3", "Alpha", "Hits", 1990, 1, "Other folder");

        LibraryModel model;
        model.setTracks({zedOne, alphaB, looseB, midOld, aaronTwo, looseA});
        QCOMPARE(model.rowCount(), 6);

        // Folder A stays together before folder B, even though folder B has
        // the alphabetically first artist. Inside folder A, year wins over
        // album title and artist: 2019 comes before every 2020 track.
        QCOMPARE(model.data(model.index(0), LibraryModel::FolderRole).toString(), folderA);
        QCOMPARE(model.data(model.index(0), LibraryModel::TitleRole).toString(), QString("Old track"));

        // Track number wins over artist and album title, so Zed's track 1
        // precedes Aaron's track 2.
        QCOMPARE(model.data(model.index(1), LibraryModel::TitleRole).toString(), QString("Zed track one"));
        QCOMPARE(model.data(model.index(2), LibraryModel::TitleRole).toString(), QString("Aaron track two"));

        // Missing track numbers fall back to the file name, not the artist.
        QCOMPARE(model.data(model.index(3), LibraryModel::TitleRole).toString(), QString("Loose A"));
        QCOMPARE(model.data(model.index(4), LibraryModel::TitleRole).toString(), QString("Loose B"));
        QCOMPARE(model.data(model.index(5), LibraryModel::FolderRole).toString(), folderB);
        QCOMPARE(model.data(model.index(5), LibraryModel::TitleRole).toString(), QString("Other folder"));

        // Opening each folder keeps the same order inside it.
        model.setFilter(folderA, QString());
        QCOMPARE(model.filteredCount(), 5);
        QCOMPARE(model.data(model.index(0), LibraryModel::TitleRole).toString(), QString("Old track"));
        QCOMPARE(model.data(model.index(1), LibraryModel::TitleRole).toString(), QString("Zed track one"));
        QCOMPARE(model.data(model.index(2), LibraryModel::TitleRole).toString(), QString("Aaron track two"));
        QCOMPARE(model.data(model.index(3), LibraryModel::TitleRole).toString(), QString("Loose A"));
        QCOMPARE(model.data(model.index(4), LibraryModel::TitleRole).toString(), QString("Loose B"));

        model.setFilter(folderB, QString());
        QCOMPARE(model.filteredCount(), 1);
        QCOMPARE(model.data(model.index(0), LibraryModel::TitleRole).toString(), QString("Other folder"));
    }

    void folderTreeFiltersAndExpands() {
        QTemporaryDir dir;
        const QString musicRoot = dir.path() + "/Music";
        QVERIFY(QDir().mkpath(musicRoot + "/Solaris/Deep Blue"));
        QVERIFY(QDir().mkpath(musicRoot + "/Luna/Midnight"));
        QVERIFY(write(musicRoot + "/Solaris/Deep Blue/01 - Ocean.mp3", "dummy"));
        QVERIFY(write(musicRoot + "/Luna/Midnight/02 - Drive.flac", "dummy"));
        const QString ffprobe = fakeFfprobe(dir.path());

        auto *audio = new FakeAudioEngine;
        auto *picker = new FakeFilePicker;
        Backend backend(audio, picker, dir.path() + "/state.json", {musicRoot}, false, ffprobe);

        QVERIFY(!backend.mediaToolsNotice().contains("ffprobe not found"));
        QTRY_COMPARE(backend.totalTrackCount(), 2);
        QTRY_VERIFY(!backend.scanning());

        auto *folders = qobject_cast<FolderTreeModel *>(backend.folderModel());
        QVERIFY(folders);
        // Row 0: All Music, Row 1: Music (root, expanded), Row 2: Luna, Row 3: Solaris
        QCOMPARE(folders->rowCount(), 4);
        QVERIFY(folders->isRootAllAt(0));

        // Expand Luna (row 2) -> Midnight becomes visible
        backend.expandFolder(2);
        QCOMPARE(folders->rowCount(), 5);
        QCOMPARE(folders->data(folders->index(3), FolderTreeModel::NameRole).toString(), QString("Midnight"));

        // Selecting Midnight filters library to 1 track
        backend.selectFolderRow(3);
        QCOMPARE(backend.filteredTrackCount(), 1);
        auto *library = qobject_cast<LibraryModel *>(backend.libraryModel());
        QCOMPARE(library->data(library->index(0), LibraryModel::TitleRole).toString(), QString("Night Drive"));

        // Search narrows further and All Music restores both
        backend.selectFolderRow(0);
        QCOMPARE(backend.filteredTrackCount(), 2);
        backend.setSearchQuery("solaris");
        QCOMPARE(backend.filteredTrackCount(), 1);
        QCOMPARE(library->data(library->index(0), LibraryModel::TitleRole).toString(), QString("Ocean Waves"));

        // Collapse Luna hides Midnight again
        backend.collapseFolder(2);
        QCOMPARE(folders->rowCount(), 4);
    }

    void queuePlaybackControlsAndPersistence() {
        QTemporaryDir dir;
        const QString musicRoot = dir.path() + "/Music";
        QVERIFY(QDir().mkpath(musicRoot + "/Artist"));
        QVERIFY(write(musicRoot + "/Artist/01 - Ocean.mp3", "a"));
        QVERIFY(write(musicRoot + "/Artist/02 - Drive.mp3", "b"));
        const QString stateFile = dir.path() + "/state.json";
        const QString ffprobe = fakeFfprobe(dir.path());

        {
            auto *audio = new FakeAudioEngine;
            auto *picker = new FakeFilePicker;
            Backend backend(audio, picker, stateFile, {musicRoot}, false, ffprobe);
            QTRY_COMPARE(backend.totalTrackCount(), 2);
            QTRY_VERIFY(!backend.scanning());

            backend.playLibraryRow(0);
            QCOMPARE(backend.queueCount(), 2);
            QCOMPARE(backend.currentQueueIndex(), 0);
            QVERIFY(backend.playing());
            QCOMPARE(audio->playedTracks.size(), 1);
            QCOMPARE(backend.currentLyricsLines(), QStringList({"First line", "Second line"}));
            audio->triggerPosition(12500);
            QCOMPARE(backend.currentLyricIndex(), 1);

            // Previous after >3s restarts track instead of going back
            audio->triggerPosition(4500);
            backend.previousTrack();
            QCOMPARE(audio->lastSeekMs, qint64(0));
            QCOMPARE(backend.currentQueueIndex(), 0);

            // Next advances, repeat one replays current on end
            backend.nextTrack();
            QCOMPARE(backend.currentQueueIndex(), 1);
            QCOMPARE(backend.currentLyricsLines().first(), QString("sin letra en los metadatos"));
            backend.cycleRepeat(); // All
            backend.cycleRepeat(); // One
            QCOMPARE(backend.repeatMode(), int(Backend::RepeatOne));
            audio->triggerMediaEnded();
            QCOMPARE(backend.currentQueueIndex(), 1);

            // Reorder and mute persist across restart
            backend.moveQueueRow(1, 0);
            QCOMPARE(backend.currentQueueIndex(), 0);
            backend.toggleMute();
            QVERIFY(backend.muted());
        }

        // Reload state from QSaveFile
        auto *audio2 = new FakeAudioEngine;
        auto *picker2 = new FakeFilePicker;
        Backend restored(audio2, picker2, stateFile, {}, false, ffprobe);
        QCOMPARE(restored.queueCount(), 2);
        QCOMPARE(restored.currentQueueIndex(), 0);
        QVERIFY(restored.muted());
        QCOMPARE(restored.repeatMode(), int(Backend::RepeatOne));
        QCOMPARE(restored.currentTitle(), QString("Night Drive"));

        // Removing current item and clearing queue updates playback state cleanly
        restored.removeQueueRow(0);
        QCOMPARE(restored.queueCount(), 1);
        restored.clearQueue();
        QCOMPARE(restored.queueCount(), 0);
        QVERIFY(!restored.hasCurrentTrack());
    }

    void folderPickerAddsFolderAndSurfacesErrors() {
        QTemporaryDir dir;
        const QString added = dir.path() + "/PickedMusic";
        QVERIFY(QDir().mkpath(added));
        QVERIFY(write(added + "/song.mp3", "x"));

        auto *audio = new FakeAudioEngine;
        auto *picker = new FakeFilePicker;
        Backend backend(audio, picker, dir.path() + "/state.json", {}, false, fakeFfprobe(dir.path()));

        picker->nextError = "Portal unavailable";
        backend.chooseMusicFolder();
        QCOMPARE(backend.statusError(), QString("Portal unavailable"));

        picker->nextFolder = added;
        backend.chooseMusicFolder();
        QVERIFY(backend.statusError().isEmpty());
        QCOMPARE(backend.rootFolders(), QStringList{added});
        QTRY_COMPARE(backend.totalTrackCount(), 1);
    }

    void backendReportsMissingFfprobeWithoutBlockingDiscovery() {
        QTemporaryDir dir;
        const QString musicRoot = dir.path() + "/Music";
        const QString albumFolder = musicRoot + "/Artist/Album";
        QVERIFY(QDir().mkpath(albumFolder));
        QVERIFY(write(albumFolder + "/01 - Test Track.mp3", "audio"));
        auto *audio = new FakeAudioEngine;
        auto *picker = new FakeFilePicker;
        Backend backend(audio, picker, dir.path() + "/state.json", {}, false,
                        dir.path() + "/missing-ffprobe");

        QVERIFY(backend.mediaToolsNotice().isEmpty());
        backend.addRootFolder(musicRoot);
        QVERIFY(backend.mediaToolsNotice().contains("ffprobe not found"));
        QTRY_COMPARE(backend.totalTrackCount(), 1);
        QTRY_VERIFY(!backend.scanning());
        auto *library = qobject_cast<LibraryModel *>(backend.libraryModel());
        QVERIFY(library);
        QCOMPARE(library->trackAt(0).title, QString("Test Track"));
        QCOMPARE(library->trackAt(0).artist, QString("Artist"));
        QCOMPARE(library->trackAt(0).album, QString("Album"));
    }

    void themeFallsBack() {
        Theme theme;
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

#ifdef Q_OS_LINUX
    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        OmarchyThemeAdapter adapter(dir.path());
        Theme theme;
        connect(&adapter, &OmarchyThemeAdapter::changed, &theme, &Theme::applySystemTheme);
        theme.applySystemTheme(adapter.colors(), adapter.light(), adapter.radius());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        OmarchyThemeAdapter adapter(dir.path(), nullptr, command, events.fullServerName());
        Theme theme;
        connect(&adapter, &OmarchyThemeAdapter::changed, &theme, &Theme::applySystemTheme);
        theme.applySystemTheme(adapter.colors(), adapter.light(), adapter.radius());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        OmarchyThemeAdapter adapter(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        Theme theme;
        connect(&adapter, &OmarchyThemeAdapter::changed, &theme, &Theme::applySystemTheme);
        theme.applySystemTheme(adapter.colors(), adapter.light(), adapter.radius());
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }
#endif

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void qtFilePickerCanBeCancelled() {
        QtFilePicker picker;
        QSignalSpy cancelled(&picker, &FilePicker::cancelled);
        picker.pickFolder(QStringLiteral("Choose a folder"));

        QFileDialog *dialog = nullptr;
        QTRY_VERIFY(([&] {
            for (QWidget *widget : QApplication::topLevelWidgets()) {
                if (auto *fileDialog = qobject_cast<QFileDialog *>(widget)) {
                    dialog = fileDialog;
                    return true;
                }
            }
            return false;
        })());
        dialog->reject();
        QTRY_COMPARE(cancelled.size(), 1);
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language, theme, and music folder so the test never depends on the desktop's.
        QTemporaryDir dir;
        const QString musicRoot = dir.path() + "/Music";
        QVERIFY(QDir().mkpath(musicRoot + "/Band"));
        QVERIFY(write(musicRoot + "/Band/01 - Ocean.mp3", "a"));
        QVERIFY(write(musicRoot + "/Band/02 - Drive.mp3", "b"));

        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme;
        auto *audio = new FakeAudioEngine;
        auto *picker = new FakeFilePicker;
        Backend backend(audio, picker, dir.path() + "/state.json", {musicRoot}, false, fakeFfprobe(dir.path()));
        QTRY_COMPARE(backend.totalTrackCount(), 2);
        QTRY_VERIFY(!backend.scanning());

        // Same routing main.cpp installs: the filter also owns "/".
        NumpadFilter numpad;
        qApp->installEventFilter(&numpad);

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        numpad.setRoot(window);

        // Space starts playing the library
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(backend.playing());
        QCOMPARE(backend.queueCount(), 2);
        QVERIFY(item(window->contentItem(), "queueAlbumCover_0"));
        auto *nowPlayingCover = item(window->contentItem(), "nowPlayingCover");
        QVERIFY(nowPlayingCover);
        QCOMPARE(nowPlayingCover->width(), qreal(144));
        QCOMPARE(nowPlayingCover->height(), qreal(144));
        auto *volumeControl = item(window->contentItem(), "volumeSlider");
        QVERIFY(volumeControl);
        QCOMPARE(volumeControl->property("orientation").toInt(), int(Qt::Vertical));
        auto *volumeLabel = item(window->contentItem(), "volumeLabel");
        QVERIFY(volumeLabel);
        QCOMPARE(volumeLabel->property("text").toString(), QString("VOL"));
        QVERIFY(std::abs(volumeLabel->mapToScene(QPointF(0, 0)).y()
                         - nowPlayingCover->mapToScene(QPointF(0, 0)).y()) <= 1.0);
        const double volumeBeforeMute = backend.volume();
        auto *muteButton = item(window->contentItem(), "muteButton");
        QVERIFY(muteButton);
        auto *muteGlyph = item(window->contentItem(), "muteGlyph");
        QVERIFY(muteGlyph);
        const qreal volumeCenterX = volumeControl->mapToScene(
            QPointF(volumeControl->width() / 2, volumeControl->height() / 2)).x();
        QVERIFY(std::abs(volumeLabel->mapToScene(QPointF(volumeLabel->width() / 2, 0)).x() - volumeCenterX) <= 1.0);
        QVERIFY(std::abs(muteButton->mapToScene(QPointF(muteButton->width() / 2, muteButton->height() / 2)).x()
                         - volumeCenterX) <= 1.0);
        QVERIFY(std::abs(muteGlyph->mapToScene(QPointF(muteGlyph->width() / 2, muteGlyph->height() / 2)).x()
                         - volumeCenterX) <= 1.0);
        QPoint mutePoint = muteButton->mapToScene(QPointF(muteButton->width() / 2, muteButton->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, mutePoint);
        QVERIFY(backend.muted());
        QCOMPARE(backend.volume(), volumeBeforeMute);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, mutePoint);
        QVERIFY(!backend.muted());
        QCOMPARE(backend.volume(), volumeBeforeMute);

        // The wheel over the volume column changes the level; all the way down
        // the glyph takes the muted look and scrolling back up restores it.
        auto *volumeStack = item(window->contentItem(), "volumeControlStack");
        QVERIFY(volumeStack);
        const QPoint volumeWheelsPoint = volumeStack->mapToScene(
            QPointF(volumeStack->width() / 2, volumeStack->height() / 2)).toPoint();
        const auto wheel = [&](int angleDeltaY) {
            QWheelEvent event(QPointF(volumeWheelsPoint), QPointF(volumeWheelsPoint),
                              QPoint(0, 0), QPoint(0, angleDeltaY),
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window, &event);
        };
        for (int i = 0; i < 25; ++i)
            wheel(-120);
        QTRY_VERIFY(backend.volume() < 0.01);
        QTRY_VERIFY(muteGlyph->property("mutedLook").toBool());
        for (int i = 0; i < 10; ++i)
            wheel(120);
        QTRY_VERIFY(backend.volume() > 0.4);
        QTRY_VERIFY(!muteGlyph->property("mutedLook").toBool());
        auto *spectrumBar = item(window->contentItem(), "spectrumBar_0");
        QVERIFY(spectrumBar);
        QVERIFY(spectrumBar->width() > 8.0);
        audio->triggerVisualizerLevels(QVariantList{0.8, 0.1, 0.2, 0.3, 0.4, 0.5,
                                                    0.6, 0.7, 0.8, 0.9, 0.5, 0.2});
        QTRY_VERIFY(spectrumBar->height() > 30);
        const qreal coverBottom = nowPlayingCover->mapToScene(
            QPointF(0, nowPlayingCover->height())).y();
        const qreal spectrumBottom = spectrumBar->mapToScene(
            QPointF(0, spectrumBar->height())).y();
        QVERIFY(std::abs(spectrumBottom - coverBottom) <= 1.0);

        auto *folderPane = item(window->contentItem(), "folderPane");
        auto *libraryPane = item(window->contentItem(), "libraryPane");
        auto *queuePane = item(window->contentItem(), "queuePane");
        QVERIFY(folderPane && libraryPane && queuePane);
        const qreal totalPaneWidth = folderPane->width() + libraryPane->width() + queuePane->width();
        QVERIFY(std::abs(folderPane->width() / totalPaneWidth - 0.25) < 0.01);
        QVERIFY(std::abs(libraryPane->width() / totalPaneWidth - 0.50) < 0.01);
        QVERIFY(std::abs(queuePane->width() / totalPaneWidth - 0.25) < 0.01);

        auto *playPause = item(window->contentItem(), "playPauseButton");
        QVERIFY(playPause);
        const qreal playerCenterX = playPause->mapToScene(
            QPointF(playPause->width() / 2, playPause->height() / 2)).x();
        QVERIFY(std::abs(playerCenterX - window->width() / 2.0) <= 1.0);

        // Drag a library header to reorder the table columns.
        auto *trackNumberHeader = item(window->contentItem(), "libraryColumn_trackNumber");
        auto *artistHeader = item(window->contentItem(), "libraryColumn_artist");
        QVERIFY(trackNumberHeader);
        QVERIFY(artistHeader);
        const QPoint headerStart = trackNumberHeader->mapToScene(
            QPointF(trackNumberHeader->width() / 2, trackNumberHeader->height() / 2)).toPoint();
        const QPoint headerEnd = artistHeader->mapToScene(
            QPointF(artistHeader->width() / 2, artistHeader->height() / 2)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, headerStart);
        QTest::mouseMove(window, headerEnd, 50);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, headerEnd);
        QTRY_COMPARE(backend.libraryColumnOrder(), QString("artist,trackNumber,title,album,year"));

        // Drag the artist column handle to widen the column and persist it.
        artistHeader = item(window->contentItem(), "libraryColumn_artist");
        auto *artistResizeHandle = item(window->contentItem(), "resizeLibraryColumn_artist");
        QVERIFY(artistResizeHandle);
        const qreal artistWidthBefore = artistHeader->width();
        const QPoint resizeStart = artistResizeHandle->mapToScene(
            QPointF(artistResizeHandle->width() / 2, artistResizeHandle->height() / 2)).toPoint();
        const QPoint resizeEnd = resizeStart + QPoint(40, 0);
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, resizeStart);
        QTest::mouseMove(window, resizeEnd, 50);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, resizeEnd);
        QTRY_VERIFY(artistHeader->width() >= artistWidthBefore + 35);
        const int persistedArtistWidth = QJsonDocument::fromJson(backend.libraryColumnWidths().toUtf8())
                                            .object().value("artist").toInt();
        QVERIFY(persistedArtistWidth >= artistWidthBefore + 35);

        // Drag the first library track into the playback queue.
        auto *libraryTrack = item(window->contentItem(), "libraryTrackRow_0");
        auto *libraryScrollBar = item(window->contentItem(), "libraryScrollBar");
        auto *queueList = item(window->contentItem(), "queueList");
        auto *queueDropArea = item(window->contentItem(), "queueDropArea");
        QVERIFY(libraryTrack);
        QVERIFY(libraryScrollBar);
        QCOMPARE(libraryScrollBar->property("orientation").toInt(), int(Qt::Vertical));
        QVERIFY(libraryScrollBar->width() >= 8);
        // Only two tracks fit here, and the bar must still be visible.
        QVERIFY(libraryScrollBar->property("visible").toBool());
        QVERIFY(queueList);
        QVERIFY(queueDropArea);
        const QPoint trackStart = libraryTrack->mapToScene(
            QPointF(libraryTrack->width() / 2, libraryTrack->height() / 2)).toPoint();
        const QPoint queueEnd = queueList->mapToScene(QPointF(queueList->width() / 2, 52)).toPoint();
        const QString insertedTrackPath = qobject_cast<LibraryModel *>(backend.libraryModel())->trackAt(0).path;
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, trackStart);
        QTest::mouseMove(window, queueEnd, 100);
        QVERIFY2(queueDropArea->property("containsDraggedTrack").toBool(), "The queue did not accept the library drag");
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, queueEnd);
        QTRY_COMPARE(backend.queueCount(), 3);
        QCOMPARE(qobject_cast<QueueModel *>(backend.queueModel())->trackAt(1).path, insertedTrackPath);

        auto *title = item(window->contentItem(), "nowPlayingTitle");
        QVERIFY(title);
        QCOMPARE(title->property("text").toString(), backend.currentTitle());

        // C advances, X goes back, Space toggles playback without committing
        // a folder cursor, and Z/V control shuffle/repeat.
        auto *nextButtonForAnimation = item(window->contentItem(), "nextButton");
        auto *previousButtonForAnimation = item(window->contentItem(), "prevButton");
        auto *playPauseForAnimation = item(window->contentItem(), "playPauseButton");
        QVERIFY(nextButtonForAnimation && previousButtonForAnimation && playPauseForAnimation);
        QSignalSpy nextScaleChanges(nextButtonForAnimation, &QQuickItem::scaleChanged);
        QTest::keyClick(window, Qt::Key_C);
        QCOMPARE(backend.currentQueueIndex(), 1);
        QTRY_VERIFY(nextScaleChanges.count() > 0);
        const QPoint previousButtonPoint = previousButtonForAnimation->mapToScene(
            QPointF(previousButtonForAnimation->width() / 2, previousButtonForAnimation->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, previousButtonPoint);
        QCOMPARE(backend.currentQueueIndex(), 0);
        const QPoint nextButtonPoint = nextButtonForAnimation->mapToScene(
            QPointF(nextButtonForAnimation->width() / 2, nextButtonForAnimation->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, nextButtonPoint);
        QCOMPARE(backend.currentQueueIndex(), 1);
        QSignalSpy previousScaleChanges(previousButtonForAnimation, &QQuickItem::scaleChanged);
        QTest::keyClick(window, Qt::Key_X);
        QCOMPARE(backend.currentQueueIndex(), 0);
        QTRY_VERIFY(previousScaleChanges.count() > 0);
        QTest::keyClick(window, Qt::Key_C);
        QCOMPARE(backend.currentQueueIndex(), 1);
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(!backend.playing());
        QTest::keyClick(window, 'M');
        QVERIFY(backend.muted());
        const bool shuffleBefore = backend.shuffle();
        QTest::keyClick(window, Qt::Key_Z);
        QCOMPARE(backend.shuffle(), !shuffleBefore);
        const int repeatBefore = backend.repeatMode();
        QTest::keyClick(window, Qt::Key_V);
        QCOMPARE(backend.repeatMode(), (repeatBefore + 1) % 3);
        const int trackBeforeQ = backend.currentQueueIndex();
        QTest::keyClick(window, Qt::Key_Q);
        QCOMPARE(backend.currentQueueIndex(), trackBeforeQ);
        QTest::keyClick(window, Qt::Key_Z);
        QCOMPARE(backend.shuffle(), shuffleBefore);

        // The Spanish º key and Ctrl+F focus search; mapped shortcuts don't
        // fire while typing.
        QTest::keyClick(window, Qt::Key_masculine);
        auto *search = item(window->contentItem(), "searchField");
        QVERIFY(search);
        QTRY_VERIFY(search->property("activeFocus").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!search->property("activeFocus").toBool());
        QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
        QTRY_VERIFY(search->property("activeFocus").toBool());
        QTest::keyClick(window, Qt::Key_Escape);

        // The Play button caption reads on the accent: black on the fallback yellow.
        auto *button = item(window->contentItem(), "playPauseButton");
        QVERIFY(button);
        QCOMPARE(button->property("contentItem").value<QQuickItem *>()->property("color").value<QColor>(),
                 theme.accentForeground());

        // Transport controls show what they do as drawn icons, not words.
        const QList<QPair<QString, QString>> transportIcons{
            {"shuffleButton", "shuffle"}, {"prevButton", "prev"}, {"nextButton", "next"},
            {"repeatButton", "repeat"}, {"clearQueueButton", "clear"}};
        for (const auto &[buttonName, iconKind] : transportIcons) {
            auto *transportButton = item(window->contentItem(), buttonName);
            QVERIFY2(transportButton, qPrintable(buttonName));
            auto *icon = transportButton->property("contentItem").value<QQuickItem *>();
            QVERIFY2(icon, qPrintable(buttonName));
            QCOMPARE(icon->property("kind").toString(), iconKind);
            QVERIFY2(icon->width() >= 38 && icon->height() >= 36,
                     qPrintable(buttonName + " icon is too small: "
                                + QString::number(icon->width()) + "x" + QString::number(icon->height())
                                + " in button " + QString::number(transportButton->width())
                                + "x" + QString::number(transportButton->height())));
        }
        QCOMPARE(button->property("contentItem").value<QQuickItem *>()->property("kind").toString(),
                 QString("play"));
        QVERIFY(button->property("contentItem").value<QQuickItem *>()->width() >= 50);

        // Hovering an icon button lights its glyph with the accent colour.
        auto *shuffle = item(window->contentItem(), "shuffleButton");
        QVERIFY(shuffle);
        const QPoint shufflePoint = shuffle->mapToScene(
            QPointF(shuffle->width() / 2, shuffle->height() / 2)).toPoint();
        QTest::mouseMove(window, shufflePoint, 100);
        QTRY_VERIFY(shuffle->property("hovered").toBool());
        QTRY_COMPARE(shuffle->property("contentItem").value<QQuickItem *>()->property("color").value<QColor>(),
                     theme.accent());

        auto *appLogo = item(window->contentItem(), "appLogo");
        QVERIFY(appLogo);
        QCOMPARE(appLogo->width(), qreal(40));
        QCOMPARE(appLogo->height(), qreal(40));
        QVERIFY(appLogo->property("source").toUrl().toString().endsWith("maq-local-music.svg"));

        auto *queueTitle = item(window->contentItem(), "queueTitle");
        QVERIFY(queueTitle);
        QCOMPARE(queueTitle->property("text").toString(), QString("Playback"));

        auto *help = window->findChild<QObject *>("help");
        QVERIFY(help);
        auto *helpButton = item(window->contentItem(), "helpButton");
        QVERIFY(helpButton);
        auto *queueListForHelp = item(window->contentItem(), "queueList");
        QVERIFY(queueListForHelp);
        QVERIFY(helpButton->mapToScene(QPointF(0, 0)).y()
                < queueListForHelp->mapToScene(QPointF(0, 0)).y());
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        // Double-clicking an album header replaces the queue. Dragging it to the
        // top of the queue inserts its tracks there while keeping the current song.
        auto *albumHeader = item(window->contentItem(), "albumHeaderMouse_0");
        QVERIFY(albumHeader);
        const QString firstAlbumTrack = qobject_cast<LibraryModel *>(backend.libraryModel())->trackAt(0).path;
        QVERIFY(!firstAlbumTrack.isEmpty());
        const QPoint albumPoint = albumHeader->mapToScene(
            QPointF(albumHeader->width() / 2, albumHeader->height() / 2)).toPoint();
        QTest::mouseDClick(window, Qt::LeftButton, Qt::NoModifier, albumPoint);
        QTRY_COMPARE(backend.queueCount(), 1);
        QCOMPARE(backend.currentPath(), firstAlbumTrack);

        queueList = item(window->contentItem(), "queueList");
        queueDropArea = item(window->contentItem(), "queueDropArea");
        const QPoint albumDropPoint = queueList->mapToScene(QPointF(queueList->width() / 2, 5)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, albumPoint);
        QTest::mouseMove(window, albumDropPoint, 100);
        QVERIFY(queueDropArea->property("containsDraggedTrack").toBool());
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, albumDropPoint);
        QTRY_COMPARE(backend.queueCount(), 2);
        QCOMPARE(backend.currentQueueIndex(), 1);
        QCOMPARE(backend.currentPath(), firstAlbumTrack);
        QCOMPARE(qobject_cast<QueueModel *>(backend.queueModel())->trackAt(0).path, firstAlbumTrack);

        // Queue rows can be dragged into a new order while the current track stays current.
        const QString secondTrackPath = qobject_cast<LibraryModel *>(backend.libraryModel())->trackAt(1).path;
        backend.playLibraryRow(0);
        backend.enqueueTrackPath(secondTrackPath);
        auto *queueRowToMove = item(window->contentItem(), "queueRowMouse_1");
        QVERIFY(queueRowToMove);
        const QPoint queueRowStart = queueRowToMove->mapToScene(
            QPointF(queueRowToMove->width() / 2, queueRowToMove->height() / 2)).toPoint();
        const QPoint queueTop = queueList->mapToScene(QPointF(queueList->width() / 2, 5)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, queueRowStart);
        QTest::mouseMove(window, queueTop, 100);
        QVERIFY(queueDropArea->property("containsDraggedTrack").toBool());
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, queueTop);
        QTRY_COMPARE(qobject_cast<QueueModel *>(backend.queueModel())->trackAt(0).path, secondTrackPath);
        QCOMPARE(backend.currentQueueIndex(), 1);
        QCOMPARE(backend.currentPath(), firstAlbumTrack);

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        qApp->removeEventFilter(&numpad);
        QCoreApplication::removeTranslator(&translator);
    }

    void libraryMultiSelectAndDragSelection() {
        QTemporaryDir dir;
        const QString musicRoot = dir.path() + "/Music";
        QVERIFY(QDir().mkpath(musicRoot + "/Band"));
        QVERIFY(write(musicRoot + "/Band/01 - Ocean.mp3", "a"));
        QVERIFY(write(musicRoot + "/Band/02 - Drive.mp3", "b"));
        QVERIFY(write(musicRoot + "/Band/03 - Tide.mp3", "c"));

        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme;
        auto *audio = new FakeAudioEngine;
        auto *picker = new FakeFilePicker;
        Backend backend(audio, picker, dir.path() + "/state.json", {musicRoot}, false, fakeFfprobe(dir.path()));
        QTRY_COMPARE(backend.totalTrackCount(), 3);
        QTRY_VERIFY(!backend.scanning());

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *library = qobject_cast<LibraryModel *>(backend.libraryModel());
        QVERIFY(library);
        const QString path0 = library->trackAt(0).path;
        const QString path1 = library->trackAt(1).path;
        const QString path2 = library->trackAt(2).path;
        auto *queue = qobject_cast<QueueModel *>(backend.queueModel());
        QVERIFY(queue);

        for (int row = 0; row < 3; ++row)
            QVERIFY(item(window->contentItem(), "libraryTrackRow_" + QString::number(row)));
        const auto rowCenter = [&](int row) {
            auto *rowItem = item(window->contentItem(), "libraryTrackRow_" + QString::number(row));
            return rowItem->mapToScene(
                QPointF(rowItem->width() / 2, rowItem->height() / 2)).toPoint();
        };

        // Ctrl+click toggles rows in and out of the selection; enqueueSelection
        // enqueues every selected path in library order.
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rowCenter(0));
        QTest::mouseClick(window, Qt::LeftButton, Qt::ControlModifier, rowCenter(2));
        auto *delegate0 = item(window->contentItem(), "libraryTrack_0");
        auto *delegate2 = item(window->contentItem(), "libraryTrack_2");
        QVERIFY(delegate0 && delegate2);
        QVERIFY(delegate0->property("isSelectedRow").toBool());
        QVERIFY(delegate2->property("isSelectedRow").toBool());
        QVERIFY(QMetaObject::invokeMethod(window, "enqueueSelection"));
        QTRY_COMPARE(backend.queueCount(), 2);
        QCOMPARE(queue->trackAt(0).path, path0);
        QCOMPARE(queue->trackAt(1).path, path2);

        // Ctrl+click on a selected row removes it again. Tracks already in
        // the queue are skipped, so clear between enqueue checks.
        QTest::mouseClick(window, Qt::LeftButton, Qt::ControlModifier, rowCenter(2));
        QVERIFY(!delegate2->property("isSelectedRow").toBool());
        backend.clearQueue();
        QMetaObject::invokeMethod(window, "enqueueSelection");
        QTRY_COMPARE(backend.queueCount(), 1);
        QCOMPARE(queue->trackAt(0).path, path0);

        // Shift+click selects the whole range from the anchor.
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rowCenter(0));
        QTest::mouseClick(window, Qt::LeftButton, Qt::ShiftModifier, rowCenter(2));
        QVERIFY(delegate0->property("isSelectedRow").toBool());
        QVERIFY(delegate2->property("isSelectedRow").toBool());
        backend.clearQueue();
        QMetaObject::invokeMethod(window, "enqueueSelection");
        QTRY_COMPARE(backend.queueCount(), 3);
        QCOMPARE(queue->trackAt(0).path, path0);
        QCOMPARE(queue->trackAt(1).path, path1);
        QCOMPARE(queue->trackAt(2).path, path2);

        // Shift+Up shrinks the row range back toward the anchor.
        QTest::keyClick(window, Qt::Key_Up, Qt::ShiftModifier);
        backend.clearQueue();
        QMetaObject::invokeMethod(window, "enqueueSelection");
        QTRY_COMPARE(backend.queueCount(), 2);
        QCOMPARE(queue->trackAt(0).path, path0);
        QCOMPARE(queue->trackAt(1).path, path1);
        QTest::keyClick(window, Qt::Key_Up, Qt::ShiftModifier);
        backend.clearQueue();
        QMetaObject::invokeMethod(window, "enqueueSelection");
        QTRY_COMPARE(backend.queueCount(), 1);
        QCOMPARE(queue->trackAt(0).path, path0);

        // A non-contiguous selection {0, 2} dragged from a selected row lands
        // in the queue in library order, not click order.
        backend.clearQueue();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rowCenter(0));
        QTest::mouseClick(window, Qt::LeftButton, Qt::ControlModifier, rowCenter(2));
        auto *queueList = item(window->contentItem(), "queueList");
        auto *queueDropArea = item(window->contentItem(), "queueDropArea");
        QVERIFY(queueList && queueDropArea);
        const QPoint dragStart = rowCenter(2);
        const QPoint queueTop = queueList->mapToScene(QPointF(queueList->width() / 2, 5)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, dragStart);
        QTest::mouseMove(window, queueTop, 100);
        QVERIFY(queueDropArea->property("containsDraggedTrack").toBool());
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, queueTop);
        QTRY_COMPARE(backend.queueCount(), 2);
        QCOMPARE(queue->trackAt(0).path, path0);
        QCOMPARE(queue->trackAt(1).path, path2);

        // Escape clears the selection; 'A' falls back to the current row.
        QTest::keyClick(window, Qt::Key_Escape);
        backend.clearQueue();
        QMetaObject::invokeMethod(window, "enqueueSelection");
        QTRY_COMPARE(backend.queueCount(), 1);
        QCOMPARE(queue->trackAt(0).path, path2);

        // The first track's own row selects just that track, even though it
        // shares its model row with the album header above it.
        backend.clearQueue();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rowCenter(1));
        QMetaObject::invokeMethod(window, "enqueueSelection");
        QTRY_COMPARE(backend.queueCount(), 1);
        QCOMPARE(queue->trackAt(0).path, path1);

        // Clicking an album header selects the whole album, and Ctrl+click
        // combines albums. Rows: 0 is the one-track first album, 1-2 the
        // two-track second album.
        backend.clearQueue();
        auto *header1 = item(window->contentItem(), "albumHeaderMouse_1");
        auto *header0 = item(window->contentItem(), "albumHeaderMouse_0");
        QVERIFY(header0 && header1);
        const auto headerCenter = [&](QQuickItem *header) {
            return header->mapToScene(
                QPointF(header->width() / 2, header->height() / 2)).toPoint();
        };
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, headerCenter(header1));
        QMetaObject::invokeMethod(window, "enqueueSelection");
        QTRY_COMPARE(backend.queueCount(), 2);
        QCOMPARE(queue->trackAt(0).path, path1);
        QCOMPARE(queue->trackAt(1).path, path2);

        // Ctrl+click on the other album's header adds it to the selection, so
        // 'A' now enqueues all three tracks.
        QTest::mouseClick(window, Qt::LeftButton, Qt::ControlModifier, headerCenter(header0));
        backend.clearQueue();
        QMetaObject::invokeMethod(window, "enqueueSelection");
        QTRY_COMPARE(backend.queueCount(), 3);
        QCOMPARE(queue->trackAt(0).path, path0);
        QCOMPARE(queue->trackAt(1).path, path1);
        QCOMPARE(queue->trackAt(2).path, path2);

        // Ctrl+click again removes that album from the selection.
        QTest::mouseClick(window, Qt::LeftButton, Qt::ControlModifier, headerCenter(header0));
        backend.clearQueue();
        QMetaObject::invokeMethod(window, "enqueueSelection");
        QTRY_COMPARE(backend.queueCount(), 2);
        QCOMPARE(queue->trackAt(0).path, path1);
        QCOMPARE(queue->trackAt(1).path, path2);

        // Shift+click between two album headers selects every album between.
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, headerCenter(header0));
        QTest::mouseClick(window, Qt::LeftButton, Qt::ShiftModifier, headerCenter(header1));
        backend.clearQueue();
        QMetaObject::invokeMethod(window, "enqueueSelection");
        QTRY_COMPARE(backend.queueCount(), 3);
        QCOMPARE(queue->trackAt(0).path, path0);
        QCOMPARE(queue->trackAt(1).path, path1);
        QCOMPARE(queue->trackAt(2).path, path2);

        // Dragging a selected album header carries the whole selection.
        backend.clearQueue();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, headerCenter(header0));
        QTest::mouseClick(window, Qt::LeftButton, Qt::ControlModifier, headerCenter(header1));
        queueList = item(window->contentItem(), "queueList");
        queueDropArea = item(window->contentItem(), "queueDropArea");
        const QPoint albumDragStart = headerCenter(header1);
        const QPoint albumQueueTop = queueList->mapToScene(QPointF(queueList->width() / 2, 5)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, albumDragStart);
        QTest::mouseMove(window, albumQueueTop, 100);
        QVERIFY(queueDropArea->property("containsDraggedTrack").toBool());
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, albumQueueTop);
        QTRY_COMPARE(backend.queueCount(), 3);
        QCOMPARE(queue->trackAt(0).path, path0);
        QCOMPARE(queue->trackAt(1).path, path1);
        QCOMPARE(queue->trackAt(2).path, path2);

        // Enqueueing a track that is already queued is a no-op.
        backend.clearQueue();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rowCenter(0));
        QMetaObject::invokeMethod(window, "enqueueSelection");
        QTRY_COMPARE(backend.queueCount(), 1);
        QMetaObject::invokeMethod(window, "enqueueSelection");
        QTRY_COMPARE(backend.queueCount(), 1);

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    void libraryScrollsWithMouseWheel() {
        QTemporaryDir dir;
        const QString musicRoot = dir.path() + "/Music";
        QVERIFY(QDir().mkpath(musicRoot + "/Band"));
        for (int i = 1; i <= 40; ++i)
            QVERIFY(write(musicRoot + "/Band/" + QString("%1 - Track.mp3").arg(i, 2, 10, QLatin1Char('0')),
                          QString::number(i).toUtf8()));

        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme;
        auto *audio = new FakeAudioEngine;
        auto *picker = new FakeFilePicker;
        Backend backend(audio, picker, dir.path() + "/state.json", {musicRoot}, false, fakeFfprobe(dir.path()));
        QTRY_COMPARE(backend.totalTrackCount(), 40);
        QTRY_VERIFY(!backend.scanning());

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *libraryList = item(window->contentItem(), "libraryList");
        QVERIFY(libraryList);
        QTRY_VERIFY(libraryList->property("contentHeight").toReal()
                   > libraryList->property("height").toReal() + 100);

        // Wheel-down over the list moves the content and the scrollbar stays
        // visible instead of fading out at rest.
        const QPoint listCenter = libraryList->mapToScene(
            QPointF(libraryList->width() / 2, libraryList->height() / 2)).toPoint();
        for (int i = 0; i < 5; ++i) {
            QWheelEvent event(QPointF(listCenter), QPointF(listCenter),
                              QPoint(0, 0), QPoint(0, -120),
                              Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window, &event);
        }
        QTRY_VERIFY(libraryList->property("contentY").toReal() > 0);

        auto *scrollBar = item(window->contentItem(), "libraryScrollBar");
        QVERIFY(scrollBar);
        auto *scrollContent = qobject_cast<QQuickItem *>(
            scrollBar->property("contentItem").value<QObject *>());
        QVERIFY(scrollContent);
        QVERIFY(scrollContent->opacity() > 0.0);

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    void folderExpandKeepsChildrenInView() {
        // Deep tree so the folder list is taller than its pane: 10 artists
        // with 5 album folders each -> ~62 rows once expanded.
        QTemporaryDir dir;
        const QString musicRoot = dir.path() + "/Music";
        for (int a = 0; a < 10; ++a) {
            for (int b = 0; b < 5; ++b) {
                const QString album = QStringLiteral("%1/Artist%2/Album%3")
                                          .arg(musicRoot).arg(a).arg(b);
                QVERIFY(QDir().mkpath(album));
                QVERIFY(write(album + "/track.mp3", "x"));
            }
        }

        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme;
        auto *audio = new FakeAudioEngine;
        auto *picker = new FakeFilePicker;
        Backend backend(audio, picker, dir.path() + "/state.json", {musicRoot},
                        false, fakeFfprobe(dir.path()));
        QTRY_COMPARE(backend.totalTrackCount(), 50);
        QTRY_VERIFY(!backend.scanning());

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));

        auto *folders = qobject_cast<FolderTreeModel *>(backend.folderModel());
        QVERIFY(folders);

        // Expand everything so the list is scrollable.
        for (int row = 0; row < folders->rowCount(); ++row) {
            if (folders->hasChildrenAt(row) && !folders->isExpandedAt(row))
                backend.expandFolder(row);
        }
        QTRY_VERIFY(folders->rowCount() > 40);

        auto *folderList = item(window->contentItem(), "folderList");
        QVERIFY(folderList);
        QTRY_VERIFY(folderList->property("contentHeight").toReal()
                   > folderList->property("height").toReal() + 100);

        // Collapse Artist3 (find its row by name) so it can be re-expanded,
        // then park it near the top of the viewport.
        int artistRow = -1;
        for (int row = 0; row < folders->rowCount(); ++row) {
            if (folders->data(folders->index(row), FolderTreeModel::NameRole).toString()
                == QStringLiteral("Artist3")) {
                artistRow = row;
                break;
            }
        }
        QVERIFY(artistRow > 0);
        backend.collapseFolder(artistRow);
        QTRY_VERIFY(folders->rowCount() < 62);

        // Position the collapsed artist near the top of the visible area.
        // Rows are 36px + 2px spacing apart.
        const qreal rowPitch = 38.0;
        folderList->setProperty("contentY", artistRow * rowPitch);
        QTest::qWait(100);

        // Same sequence the arrow MouseArea runs.
        backend.selectFolderRow(artistRow);
        backend.toggleFolderExpanded(artistRow);
        QTest::qWait(600); // let any scroll animation settle

        const qreal contentY = folderList->property("contentY").toReal();
        const qreal viewH = folderList->property("height").toReal();
        const qreal parentTop = artistRow * rowPitch;
        const qreal firstChildTop = (artistRow + 1) * rowPitch;
        qDebug() << "FOLDERTEST contentY" << contentY << "viewH" << viewH
                 << "parentTop" << parentTop << "childTop" << firstChildTop
                 << "count" << folders->rowCount();

        // The expanded parent and its first children must be inside the view.
        QVERIFY2(contentY <= parentTop + 36,
                 qPrintable(QString("contentY %1 hides parent at %2")
                                .arg(contentY).arg(parentTop)));
        QVERIFY2(contentY + viewH > firstChildTop,
                 qPrintable(QString("contentY %1 + viewH %2 ends before child at %3")
                                .arg(contentY).arg(viewH).arg(firstChildTop)));

        QCoreApplication::removeTranslator(&translator);
    }

    void folderTreeKeyboardNavigation() {
        // Music/Band/{AlbumA,AlbumB} plus leaf Music/Other.
        QTemporaryDir dir;
        const QString musicRoot = dir.path() + "/Music";
        QVERIFY(QDir().mkpath(musicRoot + "/Band/AlbumA"));
        QVERIFY(QDir().mkpath(musicRoot + "/Band/AlbumB"));
        QVERIFY(QDir().mkpath(musicRoot + "/Other"));
        QVERIFY(write(musicRoot + "/Band/AlbumA/t1.mp3", "a"));
        QVERIFY(write(musicRoot + "/Band/AlbumB/t2.mp3", "b"));
        QVERIFY(write(musicRoot + "/Other/t3.mp3", "c"));

        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme;
        auto *audio = new FakeAudioEngine;
        auto *picker = new FakeFilePicker;
        Backend backend(audio, picker, dir.path() + "/state.json", {musicRoot},
                        false, fakeFfprobe(dir.path()));
        QTRY_COMPARE(backend.totalTrackCount(), 3);
        QTRY_VERIFY(!backend.scanning());

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        window->setProperty("activePane", 0);

        auto *folders = qobject_cast<FolderTreeModel *>(backend.folderModel());
        QVERIFY(folders);
        // Rows: All Music, Music, Band, Other (Band collapsed).
        QTRY_COMPARE(folders->rowCount(), 4);

        auto rowNamed = [&](const QString &name) {
            for (int row = 0; row < folders->rowCount(); ++row) {
                if (folders->data(folders->index(row), FolderTreeModel::NameRole).toString() == name)
                    return row;
            }
            return -1;
        };
        const int bandRow = rowNamed(QStringLiteral("Band"));
        const int otherRow = rowNamed(QStringLiteral("Other"));
        QVERIFY(bandRow > 0);
        QVERIFY(otherRow > bandRow);

        backend.selectFolderRow(bandRow);
        QTRY_COMPARE(folders->selectedRow(), bandRow);
        auto *folderList = item(window->contentItem(), "folderList");
        QVERIFY(folderList);
        QTRY_COMPARE(folderList->property("currentIndex").toInt(), bandRow);

        // D on a collapsed folder expands it; the cursor stays put and
        // the committed selection is untouched (preview mode).
        QTest::keyClick(window, Qt::Key_D);
        QTRY_COMPARE(folders->rowCount(), 6);
        QCOMPARE(folders->selectedRow(), bandRow);
        QCOMPARE(folderList->property("currentIndex").toInt(), bandRow);
        QVERIFY(folders->isExpandedAt(bandRow));

        // D again moves the cursor into the first child, still uncommitted.
        QTest::keyClick(window, Qt::Key_D);
        QTRY_COMPARE(folderList->property("currentIndex").toInt(), bandRow + 1);
        QCOMPARE(folders->data(folders->index(bandRow + 1), FolderTreeModel::NameRole)
                     .toString(),
                 QStringLiteral("AlbumA"));
        QCOMPARE(folders->selectedRow(), bandRow);

        // D on a leaf does nothing.
        QTest::keyClick(window, Qt::Key_D);
        QTest::qWait(100);
        QCOMPARE(folderList->property("currentIndex").toInt(), bandRow + 1);

        // E commits the folder under the cursor.
        QTest::keyClick(window, Qt::Key_E);
        QTRY_COMPARE(folders->selectedRow(), bandRow + 1);

        // A on a leaf moves the cursor to the parent without committing.
        QTest::keyClick(window, Qt::Key_A);
        QTRY_COMPARE(folderList->property("currentIndex").toInt(), bandRow);
        QCOMPARE(folders->selectedRow(), bandRow + 1);

        // A on the expanded folder collapses it.
        QTest::keyClick(window, Qt::Key_A);
        QTRY_COMPARE(folders->rowCount(), 4);
        QCOMPARE(folderList->property("currentIndex").toInt(), bandRow);
        QVERIFY(!folders->isExpandedAt(bandRow));

        // A again moves the cursor to the parent folder.
        QTest::keyClick(window, Qt::Key_A);
        QTRY_COMPARE(folderList->property("currentIndex").toInt(), 1); // Music root row

        // W/S move the folder cursor vertically.
        QTest::keyClick(window, Qt::Key_S);
        QTRY_COMPARE(folderList->property("currentIndex").toInt(), 2);
        QTest::keyClick(window, Qt::Key_W);
        QTRY_COMPARE(folderList->property("currentIndex").toInt(), 1);

        // WASD works from any pane: it switches to folders first.
        window->setProperty("activePane", 1);
        QTest::keyClick(window, Qt::Key_S);
        QTRY_COMPARE(window->property("activePane").toInt(), 0);
        QTRY_COMPARE(folderList->property("currentIndex").toInt(), 2);

        QCoreApplication::removeTranslator(&translator);
    }

    void numpadNavigation() {
        QTemporaryDir dir;
        const QString musicRoot = dir.path() + "/Music";
        QVERIFY(QDir().mkpath(musicRoot + "/Band"));
        QVERIFY(write(musicRoot + "/Band/01 - Ocean.mp3", "a"));
        QVERIFY(write(musicRoot + "/Band/02 - Drive.mp3", "b"));
        QVERIFY(write(musicRoot + "/Band/03 - Rush.mp3", "c"));

        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme;
        auto *audio = new FakeAudioEngine;
        auto *picker = new FakeFilePicker;
        Backend backend(audio, picker, dir.path() + "/state.json", {musicRoot},
                        false, fakeFfprobe(dir.path()));
        QTRY_COMPARE(backend.totalTrackCount(), 3);
        QTRY_VERIFY(!backend.scanning());

        // Same routing main.cpp installs for real keypad presses: on the
        // application, ahead of the Shortcut map.
        NumpadFilter numpad;
        qApp->installEventFilter(&numpad);

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));
        numpad.setRoot(window);

        // Commit a folder so the library has rows, then focus it.
        auto *folders = qobject_cast<FolderTreeModel *>(backend.folderModel());
        QVERIFY(folders);
        int bandRow = -1;
        for (int row = 0; row < folders->rowCount(); ++row) {
            if (folders->data(folders->index(row), FolderTreeModel::NameRole).toString()
                == QStringLiteral("Band")) {
                bandRow = row;
                break;
            }
        }
        QVERIFY(bandRow > 0);
        backend.selectFolderRow(bandRow);
        window->setProperty("activePane", 1);

        auto *libraryList = item(window->contentItem(), "libraryList");
        QVERIFY(libraryList);
        QTRY_VERIFY(libraryList->property("count").toInt() == 3);
        libraryList->setProperty("currentIndex", 0);

        // Numpad + enqueues the library track; - dequeues it again.
        QTest::keyClick(window, Qt::Key_Plus, Qt::KeypadModifier);
        QTRY_COMPARE(backend.queueCount(), 1);
        QTest::keyClick(window, Qt::Key_Minus, Qt::KeypadModifier);
        QTRY_COMPARE(backend.queueCount(), 0);

        // The keypad owns the queue pane: digits move its cursor and switch
        // the active pane to it, no matter which pane was active before.
        backend.enqueueLibraryRow(0);
        backend.enqueueLibraryRow(1);
        backend.enqueueLibraryRow(2);
        QTRY_COMPARE(backend.queueCount(), 3);
        window->setProperty("activePane", 1);
        auto *queueList = item(window->contentItem(), "queueList");
        QVERIFY(queueList);
        queueList->setProperty("currentIndex", 0);
        QTest::keyClick(window, Qt::Key_2, Qt::KeypadModifier);
        QTRY_COMPARE(queueList->property("currentIndex").toInt(), 1);
        QCOMPARE(window->property("activePane").toInt(), 2);
        // Numpad 5 also moves up (numpad Enter is the activate key).
        QTest::keyClick(window, Qt::Key_5, Qt::KeypadModifier);
        QTRY_COMPARE(queueList->property("currentIndex").toInt(), 0);
        // Repeated keypresses from holding 2/5 keep moving the queue cursor.
        queueList->setProperty("currentIndex", 1);
        QKeyEvent keypadUpRepeat(QEvent::KeyPress, Qt::Key_5, Qt::KeypadModifier,
                                 QString(), true);
        QKeyEvent keypadDownRepeat(QEvent::KeyPress, Qt::Key_2, Qt::KeypadModifier,
                                   QString(), true);
        QCoreApplication::sendEvent(window, &keypadUpRepeat);
        QTRY_COMPARE(queueList->property("currentIndex").toInt(), 0);
        QCoreApplication::sendEvent(window, &keypadDownRepeat);
        QTRY_COMPARE(queueList->property("currentIndex").toInt(), 1);
        QCoreApplication::sendEvent(window, &keypadUpRepeat);
        QTRY_COMPARE(queueList->property("currentIndex").toInt(), 0);

        // 6/4 move the item and the cursor follows it.
        auto *queueModel = qobject_cast<QueueModel *>(backend.queueModel());
        QVERIFY(queueModel);
        const QString path0 = queueModel->trackAt(0).path;
        const QString path1 = queueModel->trackAt(1).path;
        QTest::keyClick(window, Qt::Key_6, Qt::KeypadModifier);
        QTRY_COMPARE(queueList->property("currentIndex").toInt(), 1);
        QCOMPARE(queueModel->trackAt(1).path, path0);
        QCOMPARE(queueModel->trackAt(0).path, path1);

        // Numpad + duplicates the queue row right after it; - removes that
        // instance again.
        const int countBeforeDup = backend.queueCount();
        QTest::keyClick(window, Qt::Key_Plus, Qt::KeypadModifier);
        QTRY_COMPARE(backend.queueCount(), countBeforeDup + 1);
        QCOMPARE(queueModel->trackAt(2).path, path0);
        QTest::keyClick(window, Qt::Key_Minus, Qt::KeypadModifier);
        QTRY_COMPARE(backend.queueCount(), countBeforeDup);

        // Library dequeue removes every queue instance of the track.
        auto *libModel = qobject_cast<LibraryModel *>(backend.libraryModel());
        QVERIFY(libModel);
        backend.enqueueLibraryRow(0);
        backend.enqueueLibraryRow(0);
        window->setProperty("activePane", 1);
        auto *libList = item(window->contentItem(), "libraryList");
        QVERIFY(libList);
        libList->setProperty("currentIndex", 0);
        QMetaObject::invokeMethod(window, "dequeueLibrarySelection");
        QTest::qWait(1600);
        QCOMPARE(backend.queueRowForPath(libModel->trackAt(0).path), -1);

        // Keypad Insert completes the queue track's album (already complete
        // here, so nothing is added); keypad Delete clears the queue like
        // the trash button. QTest::keyClick drops these keys, send directly.
        const int countBeforeKeys = backend.queueCount();
        QKeyEvent keypadInsert(QEvent::KeyPress, Qt::Key_Insert, Qt::KeypadModifier);
        QCoreApplication::sendEvent(window, &keypadInsert);
        QTest::qWait(100);
        QCOMPARE(backend.queueCount(), countBeforeKeys);
        QKeyEvent keypadDelete(QEvent::KeyPress, Qt::Key_Delete, Qt::KeypadModifier);
        QCoreApplication::sendEvent(window, &keypadDelete);
        QTRY_COMPARE(backend.queueCount(), 0);

        // Keypad Insert/0 completes the album of the current queue track:
        // Drive and Rush share the "Midnight" album, so queueing Drive and
        // pressing it appends Rush without repeating Drive.
        backend.enqueueLibraryRow(1);
        QTRY_COMPARE(backend.queueCount(), 1);
        queueList->setProperty("currentIndex", 0);
        const QString rushPath = libModel->trackAt(2).path;
        QKeyEvent keypadZero(QEvent::KeyPress, Qt::Key_0, Qt::KeypadModifier);
        QCoreApplication::sendEvent(window, &keypadZero);
        QTRY_COMPARE(backend.queueCount(), 2);
        QCOMPARE(queueModel->trackAt(1).path, rushPath);
        // A second press finds the album complete and adds nothing.
        QCoreApplication::sendEvent(window, &keypadZero);
        QTest::qWait(200);
        QCOMPARE(backend.queueCount(), 2);

        // Keypad Enter plays the cursor row, then toggles pause/resume.
        QKeyEvent keypadEnter(QEvent::KeyPress, Qt::Key_Enter, Qt::KeypadModifier);
        QCoreApplication::sendEvent(window, &keypadEnter);
        QTRY_VERIFY(backend.playing());
        QCoreApplication::sendEvent(window, &keypadEnter);
        QTRY_VERIFY(!backend.playing());
        QCoreApplication::sendEvent(window, &keypadEnter);
        QTRY_VERIFY(backend.playing());

        audio->triggerPosition(20000);
        QTest::keyClick(window, Qt::Key_1, Qt::KeypadModifier | Qt::ShiftModifier);
        QTRY_COMPARE(backend.positionMs(), qint64(15000));
        QTest::keyClick(window, Qt::Key_3, Qt::KeypadModifier | Qt::ShiftModifier);
        QTRY_COMPARE(backend.positionMs(), qint64(20000));

        // Shift+1/3 seek in five-second steps; keypad 9/7 raise and lower
        // the volume; 8 mutes and unmutes,
        // restoring the volume from before the mute.
        const double volumeBefore = backend.volume();
        QTest::keyClick(window, Qt::Key_9, Qt::KeypadModifier);
        QTRY_VERIFY(qAbs(backend.volume() - (volumeBefore + 0.05)) < 0.001);
        QTest::keyClick(window, Qt::Key_7, Qt::KeypadModifier);
        QTRY_VERIFY(qAbs(backend.volume() - volumeBefore) < 0.001);
        QTest::keyClick(window, Qt::Key_8, Qt::KeypadModifier);
        QTRY_VERIFY(backend.muted());
        QTest::keyClick(window, Qt::Key_8, Qt::KeypadModifier);
        QTRY_VERIFY(!backend.muted());
        QVERIFY(qAbs(backend.volume() - volumeBefore) < 0.001);

        // Numpad * enqueues every album of the artist under the library
        // cursor, in library order. Drive and Rush share Luna's Midnight
        // album; Ocean is Solaris.
        backend.clearQueue();
        QTRY_COMPARE(backend.queueCount(), 0);
        libList->setProperty("currentIndex", 1);
        QTest::keyClick(window, Qt::Key_Asterisk, Qt::KeypadModifier);
        QTRY_COMPARE(backend.queueCount(), 2);
        QCOMPARE(queueModel->trackAt(0).path, libModel->trackAt(1).path);
        QCOMPARE(queueModel->trackAt(1).path, libModel->trackAt(2).path);
        libList->setProperty("currentIndex", 0);
        QTest::keyClick(window, Qt::Key_Asterisk, Qt::KeypadModifier);
        QTRY_COMPARE(backend.queueCount(), 3);
        QCOMPARE(queueModel->trackAt(2).path, libModel->trackAt(0).path);

        // Numpad / dequeues every queued track of the cursor's artist,
        // leaving other artists alone. Solaris goes first, then Luna.
        QTest::keyClick(window, Qt::Key_Slash, Qt::KeypadModifier);
        QTest::qWait(1600);
        QTRY_COMPARE(backend.queueCount(), 2);
        QCOMPARE(queueModel->trackAt(0).path, libModel->trackAt(1).path);
        libList->setProperty("currentIndex", 1);
        QTest::keyClick(window, Qt::Key_Slash, Qt::KeypadModifier);
        QTest::qWait(1600);
        QTRY_COMPARE(backend.queueCount(), 0);

        qApp->removeEventFilter(&numpad);
        QCoreApplication::removeTranslator(&translator);
    }

    void libraryPageNavigationAndQueueScroll() {
        QTemporaryDir dir;
        const QString musicRoot = dir.path() + "/Music";
        QVERIFY(QDir().mkpath(musicRoot + "/Alpha"));
        QVERIFY(QDir().mkpath(musicRoot + "/Beta"));
        // fakeFfprobe tags *Ocean* files as album "Deep Blue" and the rest
        // as "Midnight", so the two folders become two album groups.
        QVERIFY(write(musicRoot + "/Alpha/01 - Ocean One.mp3", "a"));
        QVERIFY(write(musicRoot + "/Alpha/02 - Ocean Two.mp3", "b"));
        QVERIFY(write(musicRoot + "/Beta/01 - Night.mp3", "c"));
        QVERIFY(write(musicRoot + "/Beta/02 - Other.mp3", "d"));

        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme;
        auto *audio = new FakeAudioEngine;
        auto *picker = new FakeFilePicker;
        Backend backend(audio, picker, dir.path() + "/state.json", {musicRoot},
                        false, fakeFfprobe(dir.path()));
        QTRY_COMPARE(backend.totalTrackCount(), 4);
        QTRY_VERIFY(!backend.scanning());

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *library = qobject_cast<LibraryModel *>(backend.libraryModel());
        QVERIFY(library);
        QTRY_COMPARE(library->rowCount(), 4);
        auto *libraryList = item(window->contentItem(), "libraryList");
        QVERIFY(libraryList);
        const auto current = [&] { return libraryList->property("currentIndex").toInt(); };

        // Album group boundaries from the model itself.
        int firstGroupLast = -1, secondGroupFirst = -1;
        for (int row = 0; row < 4; ++row) {
            if (library->albumHeaderAtRow(row) && secondGroupFirst < 0 && row > 0)
                secondGroupFirst = row;
        }
        QVERIFY(secondGroupFirst > 0);
        firstGroupLast = secondGroupFirst - 1;

        libraryList->setProperty("currentIndex", 0);
        // PageDown: last track of the current album, then first of the next.
        QMetaObject::invokeMethod(window, "libraryPageDown");
        QTRY_COMPARE(current(), firstGroupLast);
        QTest::keyClick(window, Qt::Key_PageDown);
        QTRY_COMPARE(current(), secondGroupFirst);
        QTest::keyClick(window, Qt::Key_PageDown);
        QTRY_COMPARE(current(), 3);
        // Already at the last album's end: stays put.
        QTest::keyClick(window, Qt::Key_PageDown);
        QTest::qWait(100);
        QCOMPARE(current(), 3);

        // PageUp mirrors it: first of current album, then last of previous.
        QTest::keyClick(window, Qt::Key_PageUp);
        QTRY_COMPARE(current(), secondGroupFirst);
        QTest::keyClick(window, Qt::Key_PageUp);
        QTRY_COMPARE(current(), firstGroupLast);
        QTest::keyClick(window, Qt::Key_PageUp);
        QTRY_COMPARE(current(), 0);
        QTest::keyClick(window, Qt::Key_PageUp);
        QTest::qWait(100);
        QCOMPARE(current(), 0);

        // Home/End jump to the library extremes.
        QTest::keyClick(window, Qt::Key_End);
        QTRY_COMPARE(current(), 3);
        QTest::keyClick(window, Qt::Key_Home);
        QTRY_COMPARE(current(), 0);

        // Appending enough tracks to overflow the queue scrolls it to the
        // last row (or fits entirely, in which case there is nothing to do).
        auto *queue = qobject_cast<QueueModel *>(backend.queueModel());
        QVERIFY(queue);
        auto *queueList = item(window->contentItem(), "queueList");
        QVERIFY(queueList);
        for (int i = 0; i < 4; ++i)
            backend.enqueueAllFiltered();
        QTRY_COMPARE(backend.queueCount(), 16);
        QTRY_VERIFY(queueList->property("contentY").toReal() > 0
                    || queueList->property("contentHeight").toReal()
                           <= queueList->property("height").toReal());

        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(MaqLocalMusicTests)
#include "maq-local-music_tests.moc"
