// SPDX-License-Identifier: GPL-2.0-or-later
#include "settingspage.h"
#include "../settings/informationbutton.h"
#include <KLocalizedString>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QProcess>
#include <QVBoxLayout>

FileChooserSettingsPage::FileChooserSettingsPage(QWidget *parent, bool embedded) : QWidget(parent)
{
    setObjectName(QStringLiteral("WinixFileChooserSettingsPage"));
    auto *layout = new QVBoxLayout(this);
    if (embedded) layout->setContentsMargins(0, 0, 0, 0);
    auto addOption = [&](const QString &name, const QString &label, const QString &helpText) {
        auto *row = new QHBoxLayout;
        auto *option = new QCheckBox(label, this);
        option->setObjectName(name);
        row->addWidget(option);
        auto *help = new WinixExplorer::InformationButton(helpText, option, this);
        help->setObjectName(name + QStringLiteral("Help"));
        help->setAccessibleName(i18nc("@info:accessibility", "About %1", label));
        row->addWidget(help);
        row->addStretch();
        layout->addLayout(row);
        return option;
    };
    m_enabled = addOption(QStringLiteral("enableWinixFileChooser"), i18n("Use Winix Explorer to choose files in compatible applications"),
        i18n("Use Winix Explorer when opening or saving files in browsers and other applications that use the desktop portal. Applications with their own file selection interface are unaffected. This option is off by default. Apply or OK saves your choice. Turning it off restores the previous settings while preserving later changes made elsewhere.\n\nReopening the browser alone does not reload the desktop portal. Automatic downloads show no file dialog unless the browser asks where to save files."));
    m_toolkits = addOption(QStringLiteral("routeWinixFileChooserToolkits"), i18n("Include more applications that use standard file dialogs"),
        i18n("Also route compatible standard GTK and Qt file dialogs through Winix Explorer. Virtual Machine Manager uses this for Browse Local. Existing applications keep their old environment and may need to be reopened; signing out and back in applies routing throughout the session. Custom file pickers are unaffected. This option is off by default. Turning it off restores the previous settings while preserving later changes made elsewhere."));
    auto *sessionNotice = new QLabel(i18n("Signing out and back in is recommended to apply changes to all applications. Some applications only need to be reopened."), this);
    sessionNotice->setObjectName(QStringLiteral("WinixFileChooserSessionNotice"));
    sessionNotice->setTextFormat(Qt::PlainText);
    sessionNotice->setWordWrap(true);
    layout->addWidget(sessionNotice);
    m_error = new QLabel(this); m_error->setWordWrap(true); m_error->hide();
    m_error->setObjectName(QStringLiteral("WinixFileChooserSettingsError"));
    layout->addWidget(m_error);
    m_savedNotice = new QLabel(this);
    m_savedNotice->setObjectName(QStringLiteral("WinixFileChooserSavedNotice"));
    m_savedNotice->setTextFormat(Qt::PlainText);
    m_savedNotice->setWordWrap(true);
    m_savedNotice->hide();
    layout->addWidget(m_savedNotice);
    if (!embedded) layout->addStretch();
    const QDir bin(QCoreApplication::applicationDirPath());
    for (const auto &candidate : {bin.filePath(QStringLiteral("winixexplorer-filechooser-integration")), bin.filePath(QStringLiteral("../libexec/winixexplorer-filechooser-integration"))}) {
        if (QFileInfo(candidate).isFile()) { m_helper = candidate; break; }
    }
    QJsonObject status;
    if (run({QStringLiteral("status")}, status)) {
        m_initialEnabled = status.value(QStringLiteral("enabled")).toBool();
        m_initialToolkits = status.value(QStringLiteral("toolkits")).toBool();
    }
    m_enabled->setChecked(m_initialEnabled);
    m_toolkits->setChecked(m_initialToolkits);
    m_toolkits->setEnabled(m_initialEnabled);
    connect(m_enabled, &QCheckBox::toggled, this, [this](bool checked) {
        m_toolkits->setEnabled(checked);
        if (!checked) m_toolkits->setChecked(false);
        m_error->hide(); m_savedNotice->hide(); Q_EMIT changed();
    });
    connect(m_toolkits, &QCheckBox::toggled, this, [this] { m_error->hide(); m_savedNotice->hide(); Q_EMIT changed(); });
}
bool FileChooserSettingsPage::run(const QStringList &arguments, QJsonObject &result)
{
    QProcess process;
    if (!m_helper.isEmpty()) process.start(QStringLiteral("python3"), QStringList{m_helper} + arguments);
    if (m_helper.isEmpty() || !process.waitForFinished(10000) || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (process.state() != QProcess::NotRunning) { process.kill(); process.waitForFinished(); }
        result = QJsonDocument::fromJson(process.readAllStandardOutput()).object();
        const QString error = result.value(QStringLiteral("error")).toString();
        m_error->setText(error.isEmpty() ? i18n("The Winix file chooser integration is unavailable. Install the complete Winix Explorer package and try again.") : error);
        m_error->show(); return false;
    }
    result = QJsonDocument::fromJson(process.readAllStandardOutput()).object();
    if (!result.value(QStringLiteral("ok")).toBool()) { m_error->setText(i18n("Could not read the file dialog settings.")); m_error->show(); return false; }
    return true;
}
bool FileChooserSettingsPage::applySettings()
{
    if (m_initialEnabled == m_enabled->isChecked() && m_initialToolkits == m_toolkits->isChecked()) return true;
    QStringList arguments{m_enabled->isChecked() ? QStringLiteral("enable") : QStringLiteral("disable")};
    if (m_enabled->isChecked() && m_toolkits->isChecked()) arguments.append(QStringLiteral("--toolkits"));
    QJsonObject result;
    if (!run(arguments, result)) return false;
    m_initialEnabled = m_enabled->isChecked(); m_initialToolkits = m_toolkits->isChecked();
    m_error->hide();
    m_savedNotice->setText(i18n("Settings saved."));
    m_savedNotice->show();
    return true;
}
void FileChooserSettingsPage::restoreDefaults() { m_enabled->setChecked(false); m_toolkits->setChecked(false); }
#include "moc_settingspage.cpp"
