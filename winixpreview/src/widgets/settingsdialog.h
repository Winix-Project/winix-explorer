// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QDialog>

namespace WinixPreview {
class SettingsDialog final : public QDialog {
public:
    explicit SettingsDialog(QWidget *parent = nullptr);
};
}
