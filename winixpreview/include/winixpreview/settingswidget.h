// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QWidget>
#include <memory>

namespace WinixPreview {
// A settings draft shared by the standalone dialog and host settings pages.
// Editing and restoring defaults never writes preferences; applySettings() does.
class SettingsWidget final : public QWidget {
    Q_OBJECT
public:
    explicit SettingsWidget(QWidget *parent = nullptr);
    ~SettingsWidget() override;
    bool applySettings();
    void restoreDefaults();
    bool isModified() const;
Q_SIGNALS:
    void changed();
private:
    void updateModified();
    void reload();
    class Private;
    std::unique_ptr<Private> d;
};
}
