// SPDX-License-Identifier: GPL-2.0-or-later

#include "ribbonshare.h"
#include "ribbonwindow.h"
#include "ribbonnavigation.h"

#include <KAbstractFileItemActionPlugin>
#include <KActionCollection>
#include <KActionMenu>
#include <KFileItemListProperties>
#include <KLocalizedString>
#include <KPageWidget>
#include <KPageWidgetModel>
#include <KPluginFactory>
#include <KPluginMetaData>
#include <KPropertiesDialog>
#include <KProtocolManager>

#include <QFileInfo>
#include <QMenu>
#include <QMessageBox>
#include <QProcess>
#include <QStandardPaths>
#include <QWidget>

#include <algorithm>

namespace
{
using namespace Qt::StringLiterals;

constexpr auto actionPlugins = "kf6/kfileitemaction";

QString unavailable()
{
    return i18nc("ribbon unavailable command", "The corresponding KDE file action is unavailable.");
}

bool canSendFiles(const KFileItemList &selection)
{
    return !selection.isEmpty() && KFileItemListProperties(selection).isFile();
}

bool canShareFolder(const KFileItemList &selection, const KPluginMetaData &plugin)
{
    if (!plugin.isValid() || selection.size() != 1) {
        return false;
    }
    const auto &item = selection.first();
    // Match the native Samba properties plugin's local-directory/access checks.
    return item.url().isLocalFile() && item.isDir()
        && QFileInfo(item.url().toLocalFile()).permission(QFile::ReadUser | QFile::WriteUser);
}

bool canShowPermissions(const KFileItemList &selection)
{
    return !selection.isEmpty() && std::all_of(selection.cbegin(), selection.cend(), [](const KFileItem &item) {
        return KProtocolManager::supportsPermissions(item.url());
    });
}

void showAccessPage(const KFileItemList &selection, QWidget *window, bool sharing)
{
    auto *dialog = new KPropertiesDialog(selection, window);
    bool found = false;
    if (sharing) {
        auto *initialPage = dialog->currentPage();
        dialog->showFileSharingPage();
        found = dialog->currentPage() != initialPage;
    } else {
        // KIO exposes no permissions-page setter. Match its translated page title
        // using KIO's catalog, so this also works with non-English desktops.
        const auto title = i18nd("kio6", "&Permissions");
        auto *pages = dialog->findChild<KPageWidget *>();
        auto *model = pages ? qobject_cast<KPageWidgetModel *>(pages->model()) : nullptr;
        if (model) {
            for (int row = 0; row < model->rowCount(); ++row) {
                auto *page = model->item(model->index(row, 0));
                if (page && page->name() == title) {
                    dialog->setCurrentPage(page);
                    found = true;
                    break;
                }
            }
        }
    }
    if (!found) {
        delete dialog;
        QMessageBox::warning(window, sharing ? i18nc("ribbon command", "Share folder") : i18nc("ribbon command", "Permissions"),
                             sharing ? i18nc("ribbon error", "Folder sharing is unavailable for this selection.")
                                     : i18nc("ribbon error", "The permissions page is unavailable for this selection."));
        return;
    }
    dialog->setWindowModality(Qt::WindowModal);
    dialog->show();
}

class ShareMenu final : public KActionMenu
{
public:
    ShareMenu(RibbonWindow &ribbon, QWidget &window)
        : KActionMenu(i18nc("ribbon command", "Share"), &ribbon)
        , m_ribbon(ribbon)
        , m_window(window)
        , m_metadata(KPluginMetaData::findPluginById(QString::fromLatin1(actionPlugins), u"sharefileitemaction"_s))
        , m_popup(new QMenu(&window))
    {
        setIcon(Ribbon::icon("share"));
        setPopupMode(QToolButton::InstantPopup);
        setEnabled(false);
        if (!m_metadata.isValid()) {
            setToolTip(unavailable());
        }
        connect(&ribbon, &RibbonWindow::contextChanged, this, [this] {
            setEnabled(m_metadata.isValid() && canSendFiles(m_ribbon.context().selection));
        });
        connect(menu(), &QMenu::aboutToShow, this, [this] {
            menu()->clear();
            if (auto *share = providers()) {
                menu()->addActions(share->actions());
            }
        });
    }

    QMenu *providers()
    {
        const auto selection = m_ribbon.context().selection;
        if (!m_metadata.isValid() || !canSendFiles(selection)) {
            return nullptr;
        }
        if (!m_plugin) {
            m_plugin = KPluginFactory::instantiatePlugin<KAbstractFileItemActionPlugin>(m_metadata, this).plugin;
            if (!m_plugin) {
                return nullptr;
            }
            connect(m_plugin, &KAbstractFileItemActionPlugin::error, &m_window, [this](const QString &message) {
                QMessageBox::warning(&m_window, text(), message);
            });
        }
        const auto entries = m_plugin->actions(KFileItemListProperties(selection), m_popup);
        return entries.isEmpty() ? nullptr : entries.first()->menu();
    }

private:
    RibbonWindow &m_ribbon;
    QWidget &m_window;
    KPluginMetaData m_metadata;
    QMenu *m_popup;
    KAbstractFileItemActionPlugin *m_plugin = nullptr;
};
}

void Ribbon::registerShareActions(KActionCollection &actions, RibbonWindow &ribbon)
{
    auto *window = qobject_cast<QWidget *>(ribbon.parent());
    Q_ASSERT(window);

    auto *share = new ShareMenu(ribbon, *window);
    actions.addAction(u"ribbon_share"_s, share);
    const auto emailPlugin = KPluginMetaData::findPluginById(u"kf6/purpose"_s, u"emailplugin"_s);
    auto *email = actions.addAction(u"ribbon_email"_s);
    email->setText(i18nc("ribbon command", "Email"));
    email->setIcon(Ribbon::icon("email"));
    email->setEnabled(false);
    if (!emailPlugin.isValid()) {
        email->setToolTip(unavailable());
    }
    QObject::connect(share, &QAction::changed, email, [email, share, emailPlugin] {
        email->setEnabled(share->isEnabled() && emailPlugin.isValid());
    });
    QObject::connect(email, &QAction::triggered, &ribbon, [share, emailPlugin] {
        if (auto *menu = share->providers()) {
            for (auto *provider : menu->actions()) {
                const auto id = provider->property("pluginId").toString();
                if (id == emailPlugin.pluginId() || id.endsWith(u"/emailplugin.so")) {
                    provider->trigger();
                    return;
                }
            }
        }
    });

    auto *compress = actions.addAction(u"ribbon_compress"_s);
    compress->setText(i18nc("ribbon command", "Compress"));
    compress->setIcon(Ribbon::icon("zip"));
    compress->setEnabled(false);
    const auto ark = QStandardPaths::findExecutable(u"ark"_s);
    compress->setToolTip(ark.isEmpty() ? i18nc("ribbon unavailable command", "Install Ark to compress files and folders.")
                                     : i18nc("ribbon command", "Choose the archive name, format and compression options."));
    QObject::connect(&ribbon, &RibbonWindow::contextChanged, compress, [&ribbon, compress, ark] {
        const auto state = ribbon.context();
        compress->setEnabled(!ark.isEmpty() && state.location.isLocalFile() && !state.selection.isEmpty()
                             && KFileItemListProperties(state.selection).isLocal());
    });
    QObject::connect(compress, &QAction::triggered, &ribbon, [&ribbon, window, ark] {
        const auto state = ribbon.context();
        if (ark.isEmpty() || !state.location.isLocalFile() || state.selection.isEmpty()
            || !KFileItemListProperties(state.selection).isLocal()) {
            return;
        }
        // Use Ark's native Compress to Archive dialog before creating anything.
        QStringList arguments{u"--add"_s, u"--dialog"_s, u"--changetofirstpath"_s, u"--"_s};
        for (const auto &item : state.selection) {
            arguments.append(item.url().toLocalFile());
        }
        if (!QProcess::startDetached(ark, arguments, state.location.toLocalFile())) {
            QMessageBox::warning(window, i18nc("ribbon command", "Compress"), i18nc("ribbon error", "Could not start Ark."));
        }
    });

    const auto samba = KPluginMetaData::findPluginById(u"kf6/propertiesdialog"_s, u"sambausershareplugin"_s);
    // Retain the action IDs so existing toolbar customizations keep the renamed commands.
    auto *folder = actions.addAction(u"ribbon_specific_people"_s);
    folder->setText(i18nc("ribbon command", "Share folder"));
    folder->setIcon(Ribbon::icon("share-folder"));
    folder->setToolTip(samba.isValid() ? i18nc("ribbon command", "Configure network sharing for one local folder.")
                                     : i18nc("ribbon unavailable command", "Install KDE's folder-sharing plugin to share folders."));
    const auto syncFolder = [&ribbon, folder, samba] {
        folder->setEnabled(canShareFolder(ribbon.context().selection, samba));
    };
    QObject::connect(&ribbon, &RibbonWindow::contextChanged, folder, syncFolder);
    syncFolder();
    QObject::connect(folder, &QAction::triggered, &ribbon, [&ribbon, window, samba] {
        const auto selection = ribbon.context().selection;
        if (canShareFolder(selection, samba)) {
            showAccessPage(selection, window, true);
        }
    });

    auto *permissions = actions.addAction(u"ribbon_advanced_security"_s);
    permissions->setText(i18nc("ribbon command", "Permissions"));
    permissions->setIcon(Ribbon::icon("security"));
    permissions->setToolTip(i18nc("ribbon command", "View or change permissions for the selected files and folders."));
    const auto syncPermissions = [&ribbon, permissions] {
        permissions->setEnabled(canShowPermissions(ribbon.context().selection));
    };
    QObject::connect(&ribbon, &RibbonWindow::contextChanged, permissions, syncPermissions);
    syncPermissions();
    QObject::connect(permissions, &QAction::triggered, &ribbon, [&ribbon, window] {
        const auto selection = ribbon.context().selection;
        if (canShowPermissions(selection)) {
            showAccessPage(selection, window, false);
        }
    });
}
