// SPDX-License-Identifier: GPL-3.0-or-later
#include "settingsdialog.h"
#include <winixpreview/settingswidget.h>
#include <QDialogButtonBox>
#include <QVBoxLayout>

namespace WinixPreview {
SettingsDialog::SettingsDialog(QWidget *parent) : QDialog(parent)
{
    setObjectName(QStringLiteral("previewSettingsDialog"));
    setWindowTitle(tr("Winix Preview Settings"));
    setAttribute(Qt::WA_DeleteOnClose);
    auto layout = new QVBoxLayout(this);
    auto settings = new SettingsWidget(this);
    settings->layout()->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(settings);
    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, this, [this, settings] {
        if (settings->applySettings()) { accept(); }
    });
    resize(460, sizeHint().height());
}
}
