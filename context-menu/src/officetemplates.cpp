// SPDX-License-Identifier: GPL-2.0-or-later

#include "officetemplates.h"
#include "contextmenuplugin.h"

#include <KDirNotify>
#include <KIO/FileUndoManager>
#include <KIO/JobUiDelegateFactory>
#include <KIO/StoredTransferJob>
#include <KLocalizedString>

#include <QDir>
#include <QFile>
#include <QIcon>
#include <QInputDialog>
#include <QMessageBox>

namespace ContextMenu
{
namespace
{
struct OfficeTemplate {
    const char *command;
    const char *extension;
    const char *iconName;
    KLocalizedString label;
};

const OfficeTemplate templates[] = {
    {"word document", ".docx", "application-vnd.ms-word.svg", ki18ndc("winixexplorer-context-menu", "Menu command", "Word Document (.docx)")},
    {"powerpoint presentation", ".pptx", "application-vnd.ms-powerpoint.svg", ki18ndc("winixexplorer-context-menu", "Menu command", "PowerPoint Presentation (.pptx)")},
    {"excel worksheet", ".xlsx", "application-vnd.ms-excel.svg", ki18ndc("winixexplorer-context-menu", "Menu command", "Excel Worksheet (.xlsx)")},
};

QString resourcePath(const OfficeTemplate &format)
{
    return QStringLiteral(":/winixexplorer/context-menu/templates/blank") + QLatin1String(format.extension);
}

void createOfficeFile(QObject &newFileMenu, const OfficeTemplate &format, const QString &label)
{
    const QString defaultName = i18ndc("winixexplorer-context-menu", "Default name for a new Office document", "New %1", label.section(QStringLiteral(" (."), 0, 0))
        + QLatin1String(format.extension);
    bool handled = false;
    if (QMetaObject::invokeMethod(&newFileMenu, "createFileFromTemplate", Qt::DirectConnection, Q_RETURN_ARG(bool, handled),
                                  Q_ARG(QString, resourcePath(format)), Q_ARG(QString, defaultName)) && handled) {
        return;
    }
    const QUrl folder = newFileMenu.property("workingDirectory").toUrl();
    auto *window = qobject_cast<QWidget *>(newFileMenu.parent());
    auto *dialog = new QInputDialog(window);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(label);
    dialog->setLabelText(i18nd("winixexplorer-context-menu", "File name:"));
    dialog->setWindowModality(Qt::WindowModal);
    QObject::connect(dialog, &QInputDialog::textValueSelected, &newFileMenu, [&newFileMenu, window, folder, format, label](const QString &input) {
        auto name = input.trimmed();
        if (name.isEmpty() || name == QLatin1String(".") || name == QLatin1String("..") || name.contains(u'/') || name.contains(QChar::Null)) {
            QMessageBox::warning(window, label, i18nd("winixexplorer-context-menu", "Enter a file name without a folder path."));
            return;
        }
        const QLatin1String extension(format.extension);
        if (!name.endsWith(extension, Qt::CaseInsensitive)) {
            name += extension;
        }

        QFile source(resourcePath(format));
        const auto data = source.open(QIODevice::ReadOnly) ? source.readAll() : QByteArray{};
        if (data.isEmpty() || source.error() != QFile::NoError) {
            QMessageBox::warning(window, label, i18nd("winixexplorer-context-menu", "The bundled template could not be read."));
            return;
        }
        QUrl destination = folder;
        const auto path = folder.path();
        destination.setPath(path.endsWith(u'/') ? path + name : path + u'/' + name);
        auto *job = KIO::storedPut(data, destination, -1);
        job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, window));
        KIO::FileUndoManager::self()->recordJob(KIO::FileUndoManager::Put, {}, destination, job);
        QObject::connect(job, &KJob::result, &newFileMenu, [&newFileMenu, folder, destination](KJob *result) {
            if (!result->error()) {
                org::kde::KDirNotify::emitFilesAdded(folder.adjusted(QUrl::StripTrailingSlash));
                QMetaObject::invokeMethod(&newFileMenu, "fileCreated", Qt::DirectConnection, Q_ARG(QUrl, destination));
            }
        });
    });
    dialog->open();
}
}

QList<QAction *> officeTemplateActions(QMenu &menu)
{
    auto *newFileMenu = menu.property(WinixExplorer::ContextMenu::newFileMenuProperty).value<QObject *>();
    if (!newFileMenu || !newFileMenu->property("workingDirectory").toUrl().isValid()) {
        return {};
    }
    for (const auto &format : templates) {
        if (!QFile::exists(resourcePath(format))) {
            return {};
        }
    }

    QList<QAction *> actions;
    for (const auto &format : templates) {
        const auto label = format.label.toString();
        const QIcon icon(QStringLiteral(":/winixexplorer/context-menu/icons/") + QLatin1String(format.iconName));
        auto *action = new QAction(icon, label, &menu);
        WinixExplorer::ContextMenu::mark(action, format.command);
        QObject::connect(action, &QAction::triggered, newFileMenu, [newFileMenu, format, label] {
            createOfficeFile(*newFileMenu, format, label);
        });
        actions.append(action);
    }
    return actions;
}
}
