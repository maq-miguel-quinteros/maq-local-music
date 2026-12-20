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
//   16=swallow: keypad Insert/Delete are eaten so the QML album shortcuts
//   cannot claim them while they wait for a dedicated function.
// Keypad 5 moves up (like 8); keypad Enter activates.
class NumpadFilter : public QObject {
public:
    void setRoot(QObject *root) { m_root = root; }

    static int actionFor(int key, bool keypad) {
        // Key_Enter is the keypad's Enter key; it does not always carry
        // KeypadModifier, so it is matched before the keypad check.
        if (key == Qt::Key_Enter)
            return 4;
        if (!keypad) {
            if (key == Qt::Key_1) return 11;
            if (key == Qt::Key_2) return 12;
            if (key == Qt::Key_3) return 13;
            return -1;
        }
        switch (key) {
        case Qt::Key_8:
        case Qt::Key_5: return 0;
        case Qt::Key_2: return 1;
        case Qt::Key_4: return 2;
        case Qt::Key_6: return 3;
        case Qt::Key_1: return 5;
        case Qt::Key_3: return 6;
        case Qt::Key_7: return 7;
        case Qt::Key_9: return 8;
        case Qt::Key_Plus: return 9;
        case Qt::Key_Minus: return 10;
        case Qt::Key_Insert:
        case Qt::Key_Delete: return 16;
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
        if (!m_root || event->type() != QEvent::KeyPress)
            return false;
        auto *key = static_cast<QKeyEvent *>(event);
        const bool keypad = key->modifiers() & Qt::KeypadModifier;
        const int action = actionFor(key->key(), keypad);
        if (action < 0 || blocked())
            return false;
        QMetaObject::invokeMethod(m_root, "numpadAction",
                                  Q_ARG(QVariant, QVariant(action)));
        return true;
    }

private:
    QObject *m_root = nullptr;
};
