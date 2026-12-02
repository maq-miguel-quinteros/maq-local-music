// Portal file picker follows Omacut's portal pattern (MIT, David Heinemeier Hansson).
#include "portalfilepicker.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QUrl>
#include <QWindow>

namespace {

constexpr auto kPortalService = "org.freedesktop.portal.Desktop";
constexpr auto kPortalPath = "/org/freedesktop/portal/desktop";
constexpr auto kFileChooserInterface = "org.freedesktop.portal.FileChooser";
constexpr auto kRequestInterface = "org.freedesktop.portal.Request";

QString senderToken(const QDBusConnection &bus) {
    QString name = bus.baseService();
    if (name.startsWith(QLatin1Char(':')))
        name.remove(0, 1);
    name.replace(QLatin1Char('.'), QLatin1Char('_'));
    return name;
}

} // namespace

PortalFilePicker::PortalFilePicker(QObject *parent)
    : FilePicker(parent),
      m_serviceWatcher(kPortalService, QDBusConnection::sessionBus(),
                       QDBusServiceWatcher::WatchForUnregistration | QDBusServiceWatcher::WatchForOwnerChange,
                       this) {
    connect(&m_serviceWatcher, &QDBusServiceWatcher::serviceUnregistered, this,
            &PortalFilePicker::onPortalServiceChanged);
    connect(&m_serviceWatcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            &PortalFilePicker::onPortalServiceChanged);
}

PortalFilePicker::~PortalFilePicker() {
    clearPending();
}

void PortalFilePicker::pickFolder(const QString &title, QWindow *parentWindow) {
    clearPending();

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        emit failed(tr("D-Bus session bus is unavailable"));
        return;
    }

    const QString token = QStringLiteral("maq_local_music_%1").arg(++m_counter);
    const QString predictedPath =
        QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(senderToken(bus), token);
    subscribe(predictedPath);

    QVariantMap options;
    options.insert(QStringLiteral("handle_token"), token);
    options.insert(QStringLiteral("directory"), true);
    options.insert(QStringLiteral("modal"), true);

    QString parentId;
    if (parentWindow)
        parentId = QString();

    QDBusMessage message = QDBusMessage::createMethodCall(
        kPortalService, kPortalPath, kFileChooserInterface, QStringLiteral("OpenFile"));
    message << parentId << title << options;

    m_callWatcher = new QDBusPendingCallWatcher(bus.asyncCall(message), this);
    connect(m_callWatcher, &QDBusPendingCallWatcher::finished, this, &PortalFilePicker::onOpenFileFinished);
}

void PortalFilePicker::onOpenFileFinished(QDBusPendingCallWatcher *watcher) {
    if (watcher != m_callWatcher) {
        watcher->deleteLater();
        return;
    }
    m_callWatcher = nullptr;
    QDBusPendingReply<QDBusObjectPath> reply = *watcher;
    watcher->deleteLater();

    if (reply.isError()) {
        clearPending();
        emit failed(tr("Could not open folder chooser: %1").arg(reply.error().message()));
        return;
    }

    const QString actualPath = reply.value().path();
    if (!actualPath.isEmpty() && actualPath != m_requestPath)
        subscribe(actualPath);
}

void PortalFilePicker::onPortalResponse(uint response, const QVariantMap &results) {
    clearPending();
    if (response != 0) {
        emit cancelled();
        return;
    }

    const QStringList uris = results.value(QStringLiteral("uris")).toStringList();
    if (uris.isEmpty()) {
        emit cancelled();
        return;
    }

    const QString path = QUrl(uris.constFirst()).toLocalFile();
    if (path.isEmpty()) {
        emit failed(tr("Selected folder is not a local path"));
        return;
    }

    emit folderPicked(path);
}

void PortalFilePicker::onPortalServiceChanged() {
    if (m_requestPath.isEmpty() && !m_callWatcher)
        return;
    clearPending();
    emit failed(tr("Folder chooser portal closed unexpectedly"));
}

void PortalFilePicker::clearPending() {
    if (m_callWatcher) {
        m_callWatcher->disconnect(this);
        m_callWatcher->deleteLater();
        m_callWatcher = nullptr;
    }
    if (!m_requestPath.isEmpty()) {
        QDBusConnection::sessionBus().disconnect(
            kPortalService, m_requestPath, kRequestInterface, QStringLiteral("Response"),
            this, SLOT(onPortalResponse(uint,QVariantMap)));
        m_requestPath.clear();
    }
}

void PortalFilePicker::subscribe(const QString &requestPath) {
    if (!m_requestPath.isEmpty()) {
        QDBusConnection::sessionBus().disconnect(
            kPortalService, m_requestPath, kRequestInterface, QStringLiteral("Response"),
            this, SLOT(onPortalResponse(uint,QVariantMap)));
    }
    m_requestPath = requestPath;
    QDBusConnection::sessionBus().connect(
        kPortalService, m_requestPath, kRequestInterface, QStringLiteral("Response"),
        this, SLOT(onPortalResponse(uint,QVariantMap)));
}
