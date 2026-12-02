#pragma once

#include <QObject>
#include <QString>

class QWindow;

// Abstract folder picker so production uses xdg-desktop-portal and tests can
// inject a deterministic fake without touching D-Bus.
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
