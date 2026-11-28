// SPDX-License-Identifier: GPL-2.0-or-later

#include "thispclocation.h"
#include "plugins/thispcplugin.h"

#include <KPluginMetaData>
#include <KProtocolInfo>
#include <QDir>
#include <QPluginLoader>

ThisPc::Appearance::Appearance()
    : m_watcher(KConfigWatcher::create(KSharedConfig::openConfig()))
    , m_name(ThisPc::name())
    , m_icon(WinixExplorer::ThisPcAppearance::iconSource())
{
    connect(m_watcher.data(), &KConfigWatcher::configChanged, this, [this](const KConfigGroup &group) {
        if (group.name() == QLatin1String("This PC")) {
            refresh();
        }
    });
}

ThisPc::Appearance *ThisPc::Appearance::instance()
{
    static Appearance appearance;
    return &appearance;
}

void ThisPc::Appearance::refresh()
{
    const auto name = ThisPc::name();
    const auto icon = WinixExplorer::ThisPcAppearance::iconSource();
    if (m_name != name || m_icon != icon) {
        Q_EMIT aboutToChange();
        m_name = name;
        m_icon = icon;
        Q_EMIT changed();
    }
}

WinixExplorer::ThisPcPlugin *ThisPc::plugin()
{
    static auto *const instance = []() -> WinixExplorer::ThisPcPlugin * {
        const auto metadata = KPluginMetaData::findPluginById(QStringLiteral("winixexplorer"), QStringLiteral("thispc"));
        if (!metadata.isValid() || KProtocolInfo::protocolClass(url().scheme()) != QLatin1String(":local")) {
            return nullptr;
        }
        QPluginLoader loader(metadata.fileName());
        auto *plugin = qobject_cast<WinixExplorer::ThisPcPlugin *>(loader.instance());
        if (!plugin) {
            qWarning() << "Could not load This PC:" << loader.errorString();
        }
        return plugin;
    }();
    return instance;
}

QUrl ThisPc::resolve(const QUrl &location)
{
    if (location.scheme() == url().scheme() && !plugin()) {
        return QUrl::fromLocalFile(QDir::homePath());
    }
    return location;
}

#include "moc_thispclocation.cpp"
