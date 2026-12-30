#pragma once

#include <QKeyEvent>
#include <QObject>
#include <QString>
#include <QVariant>

// Routes keypad keys to stable Main.qml command identifiers. Kept QObject-only
// (no Q_OBJECT) so tests can install it on the application without moc.
//
// Keypad digits carry Qt::KeypadModifier and map to vi-style navigation;
// the top-row 1/2/3 switch panes (pane shortcuts were removed from QML so
// the Shortcut map cannot claim keypad digits sharing the same Qt::Key).
//
// Keypad 5 moves up (like 8 did before it became mute); keypad Enter
// activates. KeyPress repeat events are routed normally, so holding 5/2
// keeps moving the queue cursor.
class NumpadFilter : public QObject {
public:
    void setRoot(QObject *root) { m_root = root; }

    static QString commandFor(int key, bool keypad, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        // Key_Enter is the keypad's Enter key; it does not always carry
        // KeypadModifier, so it is matched before the keypad check.
        if (key == Qt::Key_Enter)
            return QStringLiteral("queue.item.activate");
        if (keypad && (modifiers & Qt::ShiftModifier)) {
            if (key == Qt::Key_1) return QStringLiteral("playback.seekBackward");
            if (key == Qt::Key_3) return QStringLiteral("playback.seekForward");
        }
        if (!keypad) {
            if (key == Qt::Key_1) return QStringLiteral("pane.focusFolders");
            if (key == Qt::Key_2) return QStringLiteral("pane.focusLibrary");
            if (key == Qt::Key_3) return QStringLiteral("pane.focusQueue");
            return {};
        }
        switch (key) {
        case Qt::Key_5: return QStringLiteral("queue.cursor.up");
        case Qt::Key_2: return QStringLiteral("queue.cursor.down");
        case Qt::Key_4: return QStringLiteral("queue.item.moveUp");
        case Qt::Key_6: return QStringLiteral("queue.item.moveDown");
        case Qt::Key_1: return QStringLiteral("queue.cursor.pageUp");
        case Qt::Key_3: return QStringLiteral("queue.cursor.pageDown");
        case Qt::Key_7: return QStringLiteral("volume.lower");
        case Qt::Key_8: return QStringLiteral("volume.mute");
        case Qt::Key_9: return QStringLiteral("volume.raise");
        case Qt::Key_Asterisk:
        case Qt::Key_multiply: return QStringLiteral("artist.enqueue");
        case Qt::Key_Slash: return QStringLiteral("artist.dequeue");
        case Qt::Key_Plus: return QStringLiteral("queue.enqueueOrDuplicate");
        case Qt::Key_Minus: return QStringLiteral("queue.dequeueOrRemove");
        case Qt::Key_0:
        case Qt::Key_Insert: return QStringLiteral("queue.completeAlbum");
        case Qt::Key_Delete:
        case Qt::Key_Period: return QStringLiteral("queue.clear");
        default: return {};
        }
    }

    bool blocked() const {
        QVariant result;
        if (m_root)
            QMetaObject::invokeMethod(m_root, "numpadBlocked",
                                      Q_RETURN_ARG(QVariant, result));
        return result.toBool();
    }

    bool eventFilter(QObject *watched, QEvent *event) override {
        Q_UNUSED(watched)
        if (!m_root)
            return false;
        if (event->type() == QEvent::ShortcutOverride) {
            // Keep QShortcutMap from claiming keypad keys we route ourselves.
            // Accepting the override tells the shortcut map to skip this key.
            auto *key = static_cast<QKeyEvent *>(event);
            const bool keypad = key->modifiers() & Qt::KeypadModifier;
            if (keypad && !commandFor(key->key(), keypad, key->modifiers()).isEmpty() && !blocked())
                key->accept();
            return false;
        }
        if (event->type() != QEvent::KeyPress)
            return false;
        auto *key = static_cast<QKeyEvent *>(event);
        const bool keypad = key->modifiers() & Qt::KeypadModifier;
        const QString command = commandFor(key->key(), keypad, key->modifiers());
        if (blocked())
            return false;
        if (!command.isEmpty()) {
            QMetaObject::invokeMethod(m_root, "numpadAction",
                                      Q_ARG(QVariant, QVariant(command)));
            return true;
        }
        // The Spanish º key is layout-specific and can't be represented
        // reliably by a QML Shortcut sequence.
        if (!keypad && key->key() == Qt::Key_masculine) {
            QMetaObject::invokeMethod(m_root, "focusSearch");
            return true;
        }
        return false;
    }

private:
    QObject *m_root = nullptr;
};
