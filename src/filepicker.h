#pragma once

#include <QObject>
#include <QString>

class QWindow;

// Abstract folder picker so platform integrations can be replaced by
// deterministic fakes in tests.
class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    ~FilePicker() override = default;

    virtual void pickFolder(const QString &title, QWindow *parentWindow = nullptr) = 0;

signals:
    void folderPicked(const QString &path);
    void cancelled();
    void failed(const QString &reason);
};

FilePicker *createDefaultFilePicker(QObject *parent = nullptr);
