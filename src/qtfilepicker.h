#pragma once

#include "filepicker.h"

#include <QPointer>

class QFileDialog;

// Uses Qt's native directory chooser on platforms without the Linux portal.
class QtFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit QtFilePicker(QObject *parent = nullptr);
    void pickFolder(const QString &title, QWindow *parentWindow = nullptr) override;

private:
    QPointer<QFileDialog> m_dialog;
};
