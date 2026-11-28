// SPDX-License-Identifier: GPL-2.0-or-later

#include "plugins/thispcplugin.h"
#include "plugins/thispcappearance.h"
#include <KLocalizedString>
#include "storage/driveencryptionstate.h"
#include "storage/driveletters.h"
#include "storage/networklocations.h"
#include "views/driveletterdialog.h"
#include "views/thispcmenuactions.h"
#include "views/thispcview.h"

#include <KFilePlacesModel>
#include <QDir>
#include <QTimer>
#include <Solid/Block>
#include <Solid/DeviceNotifier>
#include <Solid/GenericInterface>
#include <Solid/OpticalDisc>
#include <Solid/StorageAccess>
#include <Solid/StorageVolume>

#include <utility>

namespace
{
class PlacesDeviceWatcher final : public QObject
{
    Q_OBJECT
public:
    PlacesDeviceWatcher(KFilePlacesModel *places, std::function<void()> refresh, std::function<void()> labelsChanged)
        : QObject(places)
        , m_places(places)
        , m_refresh(std::move(refresh))
        , m_labelsChanged(std::move(labelsChanged))
    {
    }

    void update()
    {
        const auto watch = [this](const Solid::Device &device) {
            const auto *generic = device.as<Solid::GenericInterface>();
            if (generic) {
                connect(generic, &Solid::GenericInterface::propertyChanged, this, &PlacesDeviceWatcher::propertiesChanged, Qt::UniqueConnection);
            }
            return generic;
        };

        QList<Solid::Device> cleartextDevices;
        for (int row = 0; row < m_places->rowCount(); ++row) {
            const auto device = m_places->deviceForIndex(m_places->index(row, 0));
            if (!device.is<Solid::Block>()) {
                continue;
            }
            const auto *generic = watch(device);
            const auto *access = device.as<Solid::StorageAccess>();
            if (!access || !access->isEncrypted()) {
                continue;
            }
            const auto path = DriveEncryption::cleartextDevicePath(generic);
            if (!path.isEmpty() && path != QLatin1String("/")) {
                const Solid::Device cleartext(path);
                if (watch(cleartext)) {
                    cleartextDevices.append(cleartext);
                }
            }
        }
        m_cleartextDevices.swap(cleartextDevices);
    }

private:
    void propertiesChanged(const QMap<QString, int> &changes)
    {
        if (changes.contains(QStringLiteral("IdLabel")) || changes.contains(QStringLiteral("IdUUID")) || changes.contains(QStringLiteral("UUID"))
            || changes.contains(QStringLiteral("Type")) || changes.contains(QStringLiteral("IdUsage")) || changes.contains(QStringLiteral("HintIgnore"))) {
            m_refresh();
        }
        const bool encryptionChanged = changes.contains(DriveEncryption::cleartextDeviceProperty)
            || changes.contains(QStringLiteral("CryptoBackingDevice"));
        if (encryptionChanged) {
            update();
        }
        if (encryptionChanged || changes.contains(DriveEncryption::versionProperty) || changes.contains(QStringLiteral("MountPoints"))) {
            m_labelsChanged();
        }
    }

    KFilePlacesModel *m_places;
    const std::function<void()> m_refresh;
    const std::function<void()> m_labelsChanged;
    QList<Solid::Device> m_cleartextDevices;
};
}

class ThisPcPlugin final : public QObject, public WinixExplorer::ThisPcPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID WINIXEXPLORER_THIS_PC_IID FILE "thispc.json")
    Q_INTERFACES(WinixExplorer::ThisPcPlugin)

public:
    WinixExplorer::LocationPage *createPage(KFilePlacesModel *places,
                                          WinixExplorer::LocationPage::PlacesModelFactory factory,
                                          const WinixExplorer::LocationPage::Presentation &presentation,
                                          const WinixExplorer::LocationPage::Events &events,
                                          QWidget *parent) override
    {
        auto *page = new ThisPcView(places, factory, presentation, parent);
        connect(page, &ThisPcView::activated, parent, events.activated);
        connect(page, &ThisPcView::openRequested, parent, events.open);
        connect(page, &ThisPcView::storageTeardownRequested, parent, events.teardown);
        connect(page, &ThisPcView::zoomRequested, parent, events.zoom);
        connect(page, &ThisPcView::errorMessage, parent, [report = events.error](const QString &message) {
            // The host renders rich text in its message bar.
            report(QStringLiteral("<qt>%1</qt>").arg(message.toHtmlEscaped().replace(u'\n', QStringLiteral("<br>"))));
        });
        return page;
    }

    void watchPlaces(KFilePlacesModel *places, std::function<void()> labelsChanged) override
    {
        auto &letters = DriveLetters::instance();
        auto *timer = new QTimer(places);
        timer->setSingleShot(true);
        connect(timer, &QTimer::timeout, places, [places, &letters] {
            letters.refresh(*places);
        });
        const auto refresh = [timer] {
            timer->start(0);
        };
        connect(places, &KFilePlacesModel::reloaded, places, refresh);
        connect(places, &QAbstractItemModel::rowsInserted, places, refresh);
        connect(places, &QAbstractItemModel::rowsRemoved, places, refresh);
        connect(places, &QAbstractItemModel::dataChanged, places, [refresh](const QModelIndex &, const QModelIndex &, const QList<int> &roles) {
            if (roles.isEmpty() || roles.contains(KFilePlacesModel::UrlRole)) {
                refresh();
            }
        });
        connect(&letters, &DriveLetters::storageChanged, places, refresh);
        connect(&letters, &DriveLetters::changed, places, labelsChanged);
        auto *watcher = new PlacesDeviceWatcher(places, refresh, std::move(labelsChanged));
        connect(places, &KFilePlacesModel::reloaded, watcher, &PlacesDeviceWatcher::update);
        connect(Solid::DeviceNotifier::instance(), &Solid::DeviceNotifier::deviceAdded, watcher, &PlacesDeviceWatcher::update);
        watcher->update();
        refresh();
    }

    QVariant deviceData(const Solid::Device &device, int role, const QVariant &original) const override
    {
        const auto &letters = DriveLetters::instance();
        const auto label = letters.forDevice(device);
        switch (role) {
        case Qt::DisplayRole:
            return letters.displayName(original.toString(), label);
        case WinixExplorer::DriveLetterRole:
            return letters.letter(label.id);
        case Qt::ToolTipRole: {
            const auto text = original.toString();
            if (label.devicePath.isEmpty() || text.contains(label.devicePath)) {
                return original;
            }
            return text.isEmpty() ? label.devicePath : text + QLatin1Char('\n') + label.devicePath;
        }
        default:
            return original;
        }
    }

    QString driveIconName(const Solid::Device &device) const override
    {
        const auto *access = device.as<Solid::StorageAccess>();
        if (!access) {
            return {};
        }
        const bool mounted = access->isAccessible();
        if (mounted && access->filePath() == QDir::rootPath()) {
            return QStringLiteral("drive-harddisk-root");
        }
        if (!device.is<Solid::StorageVolume>() || !device.is<Solid::Block>() || device.is<Solid::OpticalDisc>()) {
            return {};
        }
        switch (DriveEncryption::state(device)) {
        case DriveEncryption::State::Unencrypted:
            return mounted ? QStringLiteral("drive-harddisk") : QStringLiteral("drive-unmounted");
        case DriveEncryption::State::Locked:
            return QStringLiteral("encrpyted-locked-drive");
        case DriveEncryption::State::Unlocked:
            return QStringLiteral("encrpyted-unlocked-drive");
        }
        Q_UNREACHABLE();
    }

    bool isDeviceVisible(const Solid::Device &device) const override
    {
        return !RegisteredVolumes::isDetachedMapping(device);
    }

    void watchDeviceVisibility(QObject *context, std::function<void()> changed) override
    {
        connect(&RegisteredVolumes::instance(), &RegisteredVolumes::changed, context, std::move(changed));
    }

    void addPlaceActions(QMenu &menu, QWidget &parent, const QUrl &url,
                         const Solid::Device &device, std::function<void(const QString &)> error) override
    {
        const auto label = DriveLetters::instance().forDevice(device);
        DriveLetterDialog::addAction(menu, parent, label.id, std::move(error));
        if (url == QUrl(QStringLiteral("thispc:/"))) {
            ThisPc::addThisPcStartAction(menu, parent, WinixExplorer::ThisPcAppearance::name(), WinixExplorer::ThisPcAppearance::icon());
            ThisPc::addPartitionManagerAction(menu, parent);
            ThisPc::addPropertiesAction(menu, parent);
        }
    }

    void watchDisconnections(QObject *context, std::function<void(const QString &)> mount,
                             std::function<void(const QUrl &)> shortcut) override
    {
        connect(&RegisteredVolumes::instance(), &RegisteredVolumes::sourceDisconnected, context, mount);
        connect(&NetworkLocations::instance(), &NetworkLocations::disconnected, context, std::move(mount));
        connect(&NetworkLocations::instance(), &NetworkLocations::shortcutDisconnected, context, std::move(shortcut));
    }
};

#include "thispcplugin.moc"
