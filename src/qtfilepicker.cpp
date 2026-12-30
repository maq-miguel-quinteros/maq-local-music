#include "qtfilepicker.h"

#include <QFileDialog>
#include <QWindow>

QtFilePicker::QtFilePicker(QObject *parent) : FilePicker(parent) {}

void QtFilePicker::pickFolder(const QString &title, QWindow *parentWindow) {
    if (m_dialog) {
        auto *previous = m_dialog.data();
        m_dialog = nullptr;
        previous->close();
        previous->deleteLater();
    }

    auto *dialog = new QFileDialog;
    m_dialog = dialog;
    dialog->setWindowTitle(title);
    dialog->setFileMode(QFileDialog::Directory);
    dialog->setOption(QFileDialog::ShowDirsOnly);
    dialog->setAcceptMode(QFileDialog::AcceptOpen);
    dialog->setWindowModality(parentWindow ? Qt::WindowModal : Qt::ApplicationModal);
    dialog->winId();
    if (parentWindow && dialog->windowHandle())
        dialog->windowHandle()->setTransientParent(parentWindow);

    connect(dialog, &QFileDialog::accepted, this, [this, dialog] {
        if (m_dialog != dialog)
            return;
        m_dialog = nullptr;
        const QStringList selected = dialog->selectedFiles();
        dialog->deleteLater();
        if (selected.isEmpty())
            emit cancelled();
        else
            emit folderPicked(selected.constFirst());
    });
    connect(dialog, &QFileDialog::rejected, this, [this, dialog] {
        if (m_dialog != dialog)
            return;
        m_dialog = nullptr;
        dialog->deleteLater();
        emit cancelled();
    });
    dialog->open();
}
