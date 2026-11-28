// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QWidget>
#include <winixpreview/options.h>
#include <QJsonObject>
#include <QUrl>
#include <functional>
#include <memory>

class QAction;

namespace WinixPreview {
// File-manager adapters only need this widget and its setUrl()/clear() entry points.
class PreviewWidget final : public QWidget {
    Q_OBJECT
public:
    explicit PreviewWidget(QWidget *parent = nullptr);
    ~PreviewWidget() override;
    void setWorkerExecutable(const QString &path);
    void setVideoThumbnailPolicy(const VideoThumbnailPolicy &policy);
    // An embedding host can route Settings to its application settings page.
    // An empty handler restores the standalone dialog.
    void setSettingsHandler(std::function<void()> handler);
    // Optional embedding-host action, shown as an icon at the right of the header.
    // The host owns the action and controls its visibility; nullptr removes it.
    // Standalone has none.
    void setPaneSwitchAction(QAction *action);
public Q_SLOTS:
    void setUrl(const QUrl &url);
    void clear();
    void showSettings();
Q_SIGNALS:
    void previewReady(const QJsonObject &metadata);
    void previewFailed(const QString &message);
protected:
    void resizeEvent(QResizeEvent *event) override;
    void changeEvent(QEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void showEvent(QShowEvent *event) override;
private:
    void loadUrl(const QUrl &url);
    class Private;
    std::unique_ptr<Private> d;
};
}
