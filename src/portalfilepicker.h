// Portal file picker follows Omacut's portal pattern (MIT, David Heinemeier Hansson).
#pragma once

#include "filepicker.h"

#include <QDBusObjectPath>
#include <QDBusServiceWatcher>
#include <QVariantMap>

class QDBusPendingCallWatcher;

// Picks folders through org.freedesktop.portal.FileChooser over D-Bus and
// cleans up cleanly if the portal disappears or restarts mid-dialog.
class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr);
    ~PortalFilePicker() override;

    void pickFolder(const QString &title, QWindow *parentWindow = nullptr) override;

private slots:
    void onOpenFileFinished(QDBusPendingCallWatcher *watcher);
    void onPortalResponse(uint response, const QVariantMap &results);
    void onPortalServiceChanged();

private:
    void clearPending();
    void subscribe(const QString &requestPath);

    QDBusServiceWatcher m_serviceWatcher;
    QDBusPendingCallWatcher *m_callWatcher = nullptr;
    QString m_requestPath;
    quint64 m_counter = 0;
};
