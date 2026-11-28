// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QUrl>
#include <QVariant>
#include <QWidget>
#include <QtPlugin>

#include <functional>

class KFilePlacesModel;
class QIcon;
class QMenu;
namespace Solid
{
class Device;
}

namespace WinixExplorer
{
inline constexpr int SidebarIconRole = Qt::UserRole + 1;
inline constexpr int OriginalLabelRole = Qt::UserRole + 2;
inline constexpr int DriveLetterRole = Qt::UserRole + 3;

class LocationPage : public QWidget
{
public:
    using QWidget::QWidget;

    // Keep the stored values aligned with WinixExplorerView::Mode; append new modes.
    enum Mode { IconsView, DetailsView, CompactView, ExplorerDetailsView, TilesView, ContentView };
    enum class OpenTarget { CurrentTab, NewTab, NewWindow };
    using PlacesModelFactory = KFilePlacesModel *(*)(QObject *);

    struct Events {
        std::function<void()> activated;
        std::function<void(const QUrl &, OpenTarget)> open;
        std::function<void(const QModelIndex &)> teardown;
        std::function<void(int)> zoom;
        std::function<void(const QString &)> error;
    };

    struct Presentation {
        QIcon (*icon)(const QString &);
        int minimumZoom;
        int maximumZoom;
        int (*iconSize)(int);
        int (*zoomLevel)(const QSize &);
        bool (*hasNetworkWizard)();
        void (*openNetworkWizard)(QObject &);
    };

    virtual Mode mode() const = 0;
    virtual void setMode(Mode mode) = 0;
    virtual int zoomLevel() const = 0;
    virtual void setZoomLevel(int level) = 0;
    virtual int defaultZoomLevel() const = 0;
    virtual Qt::SortOrder sortOrder() const = 0;
    virtual void setSortOrder(Qt::SortOrder order) = 0;
    virtual void refresh() = 0;
};

class ThisPcPlugin
{
public:
    virtual ~ThisPcPlugin() = default;
    virtual LocationPage *createPage(KFilePlacesModel *places,
                                     LocationPage::PlacesModelFactory factory,
                                     const LocationPage::Presentation &presentation,
                                     const LocationPage::Events &events,
                                     QWidget *parent) = 0;

    virtual void watchPlaces(KFilePlacesModel *places, std::function<void()> labelsChanged) = 0;
    virtual QVariant deviceData(const Solid::Device &device, int role, const QVariant &original) const = 0;
    virtual QString driveIconName(const Solid::Device &device) const = 0;
    virtual bool isDeviceVisible(const Solid::Device &device) const = 0;
    virtual void watchDeviceVisibility(QObject *context, std::function<void()> changed) = 0;
    virtual void addPlaceActions(QMenu &menu, QWidget &parent, const QUrl &url,
                                 const Solid::Device &device, std::function<void(const QString &)> error) = 0;
    virtual void watchDisconnections(QObject *context, std::function<void(const QString &)> mount,
                                     std::function<void(const QUrl &)> shortcut) = 0;
};
}

#define WINIXEXPLORER_THIS_PC_IID "org.winix.ThisPc/1.0"
Q_DECLARE_INTERFACE(WinixExplorer::ThisPcPlugin, WINIXEXPLORER_THIS_PC_IID)
