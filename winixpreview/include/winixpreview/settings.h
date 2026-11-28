// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <winixpreview/options.h>
#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>

namespace WinixPreview {
// Shared by all adapters, independently of the host application's identity.
// Access on the application's main thread. Changes refresh all live widgets.
class Settings final : public QObject {
    Q_OBJECT
public:
    static Settings *instance();
    PreviewOptions options() const;
    qint64 previewSizeLimit() const;
    bool setOptions(const PreviewOptions &options);
    bool setOptions(const PreviewOptions &options, qint64 previewSizeLimit);
public Q_SLOTS:
    void reload();
Q_SIGNALS:
    void optionsChanged();
private:
    explicit Settings(QObject *parent);
    bool saveOptions(const PreviewOptions &options, std::optional<qint64> previewSizeLimit);
    void applyOptions(const PreviewOptions &options, qint64 previewSizeLimit);
    void watchFile();
    PreviewOptions m_options;
    qint64 m_previewSizeLimit;
    QFileSystemWatcher m_watcher;
    QTimer m_reload;
};
}
