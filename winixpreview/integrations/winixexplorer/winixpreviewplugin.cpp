// SPDX-License-Identifier: GPL-3.0-or-later

#include "previewpanelplugin.h"
#include "previewpaneswitchplugin.h"
#include "previewsettingsplugin.h"

#include <KConfigGroup>
#include <KIO/PreviewJob>
#include <KPluginMetaData>
#include <KSharedConfig>
#include <QMap>
#include <QMimeDatabase>
#include <winixpreview/previewwidget.h>
#include <winixpreview/settingswidget.h>

namespace
{
WinixPreview::VideoThumbnailPolicy videoThumbnailPolicy(const QString &mimeType)
{
    const KConfigGroup config(KSharedConfig::openConfig(), QStringLiteral("PreviewSettings"));
    const auto enabled = config.readEntry("Plugins", KIO::PreviewJob::defaultPlugins());
    QMap<QString, QString> providers;
    for (const auto &plugin : KIO::PreviewJob::availableThumbnailerPlugins()) {
        if (enabled.contains(plugin.pluginId())) {
            for (const auto &mime : plugin.mimeTypes()) {
                providers.insert(mime, plugin.pluginId());
            }
        }
    }

    const auto mime = QMimeDatabase().mimeTypeForName(mimeType);
    auto keys = QStringList{mime.name()};
    keys.append(mime.allAncestors());
    keys.append(mime.name().section(QLatin1Char('/'), 0, 0) + QStringLiteral("/*"));
    QString provider;
    for (const auto &key : keys) {
        const auto entry = providers.constFind(key);
        if (entry != providers.cend()) {
            provider = entry.value();
            break;
        }
    }

    WinixPreview::VideoThumbnailPolicy policy;
    if (provider == QStringLiteral("totem")) {
        policy.selection = WinixPreview::VideoFrameSelection::Totem;
    } else if (provider == QStringLiteral("ffmpegthumbs")) {
        policy.selection = WinixPreview::VideoFrameSelection::FFmpegThumbs;
        const KConfigGroup video(KSharedConfig::openConfig(QStringLiteral("ffmpegthumbsrc")), QStringLiteral("General"));
        const auto positions = video.readEntry("sequenceSeekPercentages", QList<int>{20, 35, 50, 65, 80});
        policy.seekPercentage = qBound(0, positions.isEmpty() ? 20 : positions.first(), 95);
    }
    return policy;
}
}

class WinixPreviewPlugin final : public QObject, public WinixExplorer::PreviewPanelPlugin, public WinixExplorer::PreviewSettingsPlugin, public WinixExplorer::PreviewPaneSwitchPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID WINIXEXPLORER_PREVIEW_PANEL_IID FILE "winixpreview.json")
    Q_INTERFACES(WinixExplorer::PreviewPanelPlugin WinixExplorer::PreviewSettingsPlugin WinixExplorer::PreviewPaneSwitchPlugin)

public:
    void setPaneSwitchAction(QWidget *preview, QAction *action) override
    {
        static_cast<WinixPreview::PreviewWidget *>(preview)->setPaneSwitchAction(action);
    }

    QWidget *createSettingsWidget(QWidget *parent, std::function<void()> changed) override
    {
        auto *settings = new WinixPreview::SettingsWidget(parent);
        connect(settings, &WinixPreview::SettingsWidget::changed, settings, std::move(changed));
        return settings;
    }

    QIcon settingsIcon() const override
    {
        return QIcon(QStringLiteral(":/winixpreview/settings.svg"));
    }

    bool applySettings(QWidget *widget) override
    {
        return static_cast<WinixPreview::SettingsWidget *>(widget)->applySettings();
    }

    void restoreDefaults(QWidget *widget) override
    {
        static_cast<WinixPreview::SettingsWidget *>(widget)->restoreDefaults();
    }

    void setSettingsHandler(QWidget *preview, std::function<void()> handler) override
    {
        static_cast<WinixPreview::PreviewWidget *>(preview)->setSettingsHandler(std::move(handler));
    }

    QWidget *createWidget(QWidget *parent) override
    {
        return new WinixPreview::PreviewWidget(parent);
    }

    void setSelection(QWidget *widget, const QUrl &url, const QString &mimeType) override
    {
        auto *preview = static_cast<WinixPreview::PreviewWidget *>(widget);
        if (url.isEmpty()) {
            preview->clear();
            return;
        }
        preview->setVideoThumbnailPolicy(videoThumbnailPolicy(mimeType));
        preview->setUrl(url);
    }
};

#include "winixpreviewplugin.moc"
