// SPDX-License-Identifier: GPL-3.0-or-later
#include <winixpreview/settings.h>
#include "../inputlimits.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSettings>

namespace WinixPreview {
namespace {
QSettings userSettings()
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope,
        QStringLiteral("Winix"), QStringLiteral("Preview"));
}

constexpr auto PreviewSizeLimitKey = "preview/sizeLimitBytes";

qint64 readPreviewSizeLimit(const QSettings &storage)
{
    const auto bytes = storage.value(QLatin1String(PreviewSizeLimitKey)).toString().toLongLong();
    return isPreviewSizeLimit(bytes) ? bytes : DefaultPreviewSizeLimit;
}
}
Settings *Settings::instance()
{
    static auto settings = new Settings(QCoreApplication::instance());
    return settings;
}
Settings::Settings(QObject *parent) : QObject(parent), m_previewSizeLimit(DefaultPreviewSizeLimit)
{
    m_reload.setSingleShot(true);
    m_reload.setInterval(40);
    connect(&m_reload, &QTimer::timeout, this, &Settings::reload);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, [this] { m_reload.start(); });
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { m_reload.start(); });
    reload();
}
PreviewOptions Settings::options() const
{
    return m_options;
}
qint64 Settings::previewSizeLimit() const
{
    return m_previewSizeLimit;
}
bool Settings::setOptions(const PreviewOptions &options)
{
    return saveOptions(options, std::nullopt);
}
bool Settings::setOptions(const PreviewOptions &options, qint64 previewSizeLimit)
{
    return isPreviewSizeLimit(previewSizeLimit) && saveOptions(options, previewSizeLimit);
}
bool Settings::saveOptions(const PreviewOptions &options, std::optional<qint64> previewSizeLimit)
{
    if (options.videoPreviewMode != VideoPreviewMode::SingleFrame
        && options.videoPreviewMode != VideoPreviewMode::FrameSequence
        && options.videoPreviewMode != VideoPreviewMode::Playback) {
        return false;
    }
    if (!options.imageBackgroundColor.isValid() || options.imageBackgroundColor.alpha() != 255) {
        return false;
    }
    auto storage = userSettings();
    storage.setFallbacksEnabled(false);
    storage.setValue(QStringLiteral("video/previewMode"), options.toJson().value("videoPreviewMode").toString());
    storage.setValue(QStringLiteral("media/autoPlay"), options.mediaAutoPlay);
    storage.setValue(QStringLiteral("images/backgroundEnabled"), options.imageBackgroundEnabled);
    storage.setValue(QStringLiteral("images/backgroundColor"), options.imageBackgroundColor.name(QColor::HexRgb));
    storage.setValue(QStringLiteral("excel/whiteBackground"), options.excelWhiteBackground);
    if (previewSizeLimit) {
        storage.setValue(QLatin1String(PreviewSizeLimitKey), *previewSizeLimit);
    }
    storage.sync();
    if (storage.status() != QSettings::NoError) {
        return false;
    }
    watchFile();
    applyOptions(options, readPreviewSizeLimit(storage));
    return true;
}
void Settings::reload()
{
    auto storage = userSettings();
    storage.setFallbacksEnabled(false);
    storage.sync();
    const auto stored = storage.value(QStringLiteral("video/previewMode"), QStringLiteral("playback"));
    auto options = PreviewOptions::fromJson({{"videoPreviewMode", stored.toString()}}).value_or(PreviewOptions{});
    options.mediaAutoPlay = storage.value(QStringLiteral("media/autoPlay"), false).toString() == QStringLiteral("true");
    const auto enabled = storage.value(QStringLiteral("images/backgroundEnabled"), false).toString();
    options.imageBackgroundEnabled = enabled == QStringLiteral("true");
    const auto color = PreviewOptions::fromJson({{"imageBackgroundColor",
        storage.value(QStringLiteral("images/backgroundColor"), QStringLiteral("#ffffff")).toString()}});
    options.imageBackgroundColor = color.value_or(PreviewOptions{}).imageBackgroundColor;
    options.excelWhiteBackground = storage.value(QStringLiteral("excel/whiteBackground"), true).toString()
        != QStringLiteral("false");
    watchFile();
    applyOptions(options, readPreviewSizeLimit(storage));
}
void Settings::applyOptions(const PreviewOptions &options, qint64 previewSizeLimit)
{
    if (m_options != options || m_previewSizeLimit != previewSizeLimit) {
        m_options = options;
        m_previewSizeLimit = previewSizeLimit;
        Q_EMIT optionsChanged();
    }
}
void Settings::watchFile()
{
    if (!m_watcher.files().isEmpty()) { m_watcher.removePaths(m_watcher.files()); }
    if (!m_watcher.directories().isEmpty()) { m_watcher.removePaths(m_watcher.directories()); }
    const QFileInfo file(userSettings().fileName());
    if (file.exists()) { m_watcher.addPath(file.filePath()); }
    auto directory = file.dir();
    while (!directory.exists() && !directory.isRoot()) {
        directory = QFileInfo(directory.absolutePath()).dir();
    }
    m_watcher.addPath(directory.absolutePath());
}
}
