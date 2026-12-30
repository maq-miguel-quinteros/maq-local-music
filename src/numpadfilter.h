#pragma once

#include <QKeyEvent>
#include <QObject>
#include <QVariant>

// Routes digit keys to Main.qml's numpadAction(int). Kept QObject-only (no
// Q_OBJECT) so tests can install it on the application without moc.
//
// Keypad digits carry Qt::KeypadModifier and map to vi-style navigation;
// the top-row 1/2/3 switch panes (pane shortcuts were removed from QML so
// the Shortcut map cannot claim keypad digits sharing the same Qt::Key).
//
// Action codes must match the QML switch:
//   0=up 1=down 2=left 3=right 4=activate 5=pageUp 6=pageDown
//   7=home 8=end 9=enqueue 10=dequeue 11/12/13=focus pane 0/1/2
//   16=swallow (reserved) 17=clearQueue (keypad Delete; some keyboards
//   deliver it as keypad Period when NumLock is on)
//   18=completeAlbum (keypad Insert; some keyboards deliver it as keypad 0)
//   19/20=volume up/down (keypad 9/7) 21=mute toggle (keypad 8)
//   22=enqueue artist (keypad *) 23=dequeue artist (keypad /)
//   24/25=seek back/forward 5 seconds (Shift+keypad 1/3)
// Keypad 5 moves up (like 8 did before it became mute); keypad Enter
// activates. KeyPress repeat events are routed normally, so holding 5/2
// keeps moving the queue cursor.
class NumpadFilter : public QObject {
public:
    void setRoot(QObject *root) { m_root = root; }

    static int actionFor(int key, bool keypad, Qt::KeyboardModifiers modifiers = Qt::NoModifier) {
        // Key_Enter is the keypad's Enter key; it does not always carry
        // KeypadModifier, so it is matched before the keypad check.
        if (key == Qt::Key_Enter)
            return 4;
        if (keypad && (modifiers & Qt::ShiftModifier)) {
            if (key == Qt::Key_1) return 24;
            if (key == Qt::Key_3) return 25;
        }
        if (!keypad) {
            if (key == Qt::Key_1) return 11;
            if (key == Qt::Key_2) return 12;
            if (key == Qt::Key_3) return 13;
            return -1;
        }
        switch (key) {
        case Qt::Key_5: return 0;
        case Qt::Key_2: return 1;
        case Qt::Key_4: return 2;
        case Qt::Key_6: return 3;
        case Qt::Key_1: return 5;
        case Qt::Key_3: return 6;
        case Qt::Key_7: return 20;
        case Qt::Key_8: return 21;
        case Qt::Key_9: return 19;
        case Qt::Key_Asterisk:
        case Qt::Key_multiply: return 22;
        case Qt::Key_Slash: return 23;
        case Qt::Key_Plus: return 9;
        case Qt::Key_Minus: return 10;
        case Qt::Key_0:
        case Qt::Key_Insert: return 18;
        case Qt::Key_Delete:
        case Qt::Key_Period: return 17;
        default: return -1;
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
            if (keypad && actionFor(key->key(), keypad, key->modifiers()) >= 0 && !blocked())
                key->accept();
            return false;
        }
        if (event->type() != QEvent::KeyPress)
            return false;
        auto *key = static_cast<QKeyEvent *>(event);
        const bool keypad = key->modifiers() & Qt::KeypadModifier;
        const int action = actionFor(key->key(), keypad, key->modifiers());
        if (blocked())
            return false;
        if (action >= 0) {
            QMetaObject::invokeMethod(m_root, "numpadAction",
                                      Q_ARG(QVariant, QVariant(action)));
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
