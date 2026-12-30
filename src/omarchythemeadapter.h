#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QHash>
#include <QLocalSocket>
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVariantMap>

class OmarchyThemeAdapter : public QObject {
    Q_OBJECT

public:
    struct Palette {
        QHash<QString, QColor> colors;
        bool light = false;
    };

    explicit OmarchyThemeAdapter(const QString &currentDirectory = {}, QObject *parent = nullptr,
                                 const QString &hyprctl = {}, const QString &hyprlandEvents = {});
    ~OmarchyThemeAdapter() override;

    QVariantMap colors() const;
    bool light() const { return m_light; }
    int radius() const { return m_radius; }
    static Palette readThemeColors(const QString &path);

signals:
    void changed(const QVariantMap &colors, bool light, int radius);

private:
    void reload();
    void refreshRounding();
    void notifyChanged();

    QString m_directory;
    QHash<QString, QColor> m_colors;
    bool m_light = false;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 0;
    bool m_roundingAgain = false;
    QProcess m_roundingProcess;
    QTimer m_roundingTimeout;
    QLocalSocket m_events;
    QTimer m_reconnect;
};
