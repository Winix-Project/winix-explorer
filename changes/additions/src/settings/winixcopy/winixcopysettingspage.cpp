// SPDX-License-Identifier: GPL-2.0-or-later
#include "winixcopysettingspage.h"

#include <KContextualHelpButton>
#include <KLocalizedString>

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QFileDialog>
#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QJsonDocument>
#include <QLabel>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QVBoxLayout>

namespace
{
QString defaultLogDirectory()
{
    QString directory = qEnvironmentVariable("WINIXCOPY_LOG_DIRECTORY");
    if (!QDir::isAbsolutePath(directory)) {
        directory = qEnvironmentVariable("WINIXEXPLORER_DESKTOP_STATE_HOME", qEnvironmentVariable("XDG_STATE_HOME"));
        if (!QDir::isAbsolutePath(directory)) directory = QDir::homePath() + QStringLiteral("/.local/state");
        directory += QStringLiteral("/winixcopy/logs");
    }
    return QDir::cleanPath(directory);
}
QString configPath()
{
    const QString desktopConfig = qEnvironmentVariable("WINIXEXPLORER_DESKTOP_CONFIG_HOME");
    return (desktopConfig.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) : desktopConfig)
        + QStringLiteral("/winixcopyrc");
}
}

QString WinixCopySettingsPage::executable()
{
    const QString prefix = qEnvironmentVariable("WINIXCOPY_PREFIX");
    if (!prefix.isEmpty()) {
        const QFileInfo program(prefix + QStringLiteral("/bin/winix-copy"));
        return program.isFile() && program.isExecutable() ? program.absoluteFilePath() : QString();
    }
    const QString program = QStandardPaths::findExecutable(QStringLiteral("winix-copy"));
    if (!program.isEmpty()) {
        return program;
    }
    const QFileInfo localProgram(QDir::homePath() + QStringLiteral("/.local/bin/winix-copy"));
    return localProgram.isFile() && localProgram.isExecutable() ? localProgram.absoluteFilePath() : QString();
}

WinixCopySettingsPage::WinixCopySettingsPage(QWidget *parent)
    : QWidget(parent)
    , m_enabled(new QCheckBox(i18nc("@option:check", "Enable Winix Copy"), this))
    , m_error(new QLabel(this))
{
    setObjectName(QStringLiteral("WinixCopySettingsPage"));
    m_enabled->setObjectName(QStringLiteral("enableWinixCopy"));
    const bool installed = !executable().isEmpty();
    const QSettings settings(configPath(), QSettings::IniFormat);
    m_initialEnabled = installed && settings.value(QStringLiteral("Integration/Enabled"), true).toBool();
    m_enabled->setChecked(m_initialEnabled);
    m_enabled->setEnabled(installed);

    auto *layout = new QVBoxLayout(this);
    auto *row = new QHBoxLayout;
    row->addWidget(m_enabled);
    const auto description = installed
        ? i18nc("@info", "Show file-operation progress in Winix Copy. This setting applies to all applications using Winix Copy.")
        : i18nc("@info", "Install Winix Copy to enable it.");
    auto *help = new KContextualHelpButton(description, m_enabled, this);
    help->setObjectName(QStringLiteral("enableWinixCopyHelp"));
    help->setAccessibleName(i18nc("@info:accessibility", "About Winix Copy"));
    row->addWidget(help);
    row->addStretch();
    layout->addLayout(row);
    m_autoClose = new QCheckBox(i18nc("@option:check", "Close automatically when finished"), this);
    m_autoClose->setObjectName(QStringLiteral("autoCloseWinixCopy"));
    m_initialAutoClose = settings.value(QStringLiteral("Window/AutoClose"), true).toBool();
    m_autoClose->setChecked(m_initialAutoClose);
    m_autoClose->setEnabled(installed);
    auto *autoCloseRow = new QHBoxLayout;
    autoCloseRow->addWidget(m_autoClose);
    const auto autoCloseDescription = i18nc("@info", "Dismiss successful operations after a short delay. Turn this off to keep completed operations open with green progress indicators until you close them.");
    auto *autoCloseHelp = new KContextualHelpButton(autoCloseDescription, m_autoClose, this);
    autoCloseHelp->setObjectName(QStringLiteral("WinixCopyAutoCloseHelp"));
    autoCloseHelp->setAccessibleName(i18nc("@info:accessibility", "About automatic closing"));
    autoCloseRow->addWidget(autoCloseHelp);
    autoCloseRow->addStretch();
    layout->addLayout(autoCloseRow);
    connect(m_autoClose, &QCheckBox::toggled, this, [this](bool checked) {
        m_windowDirty = checked != m_initialAutoClose || m_windowsTitleBar->isChecked() != m_initialWindowsTitleBar;
        m_error->hide();
        Q_EMIT changed();
    });
    m_windowsTitleBar = new QCheckBox(i18nc("@option:check", "Use Winix-style"), this);
    m_windowsTitleBar->setObjectName(QStringLiteral("windowsStyleTitleBarWinixCopy"));
    m_initialWindowsTitleBar = settings.value(QStringLiteral("Window/WindowsStyleTitleBar"), true).toBool();
    m_windowsTitleBar->setChecked(m_initialWindowsTitleBar);
    m_windowsTitleBar->setEnabled(installed);
    auto *titleRow = new QHBoxLayout;
    titleRow->addWidget(m_windowsTitleBar);
    auto *titleHelp = new KContextualHelpButton(
        i18nc("@info", "Keep Winix Copy's compact Winix-style title bar. Uncheck this to use your desktop's title bar. "
              "Maximizing remains available when logs or the amount of content require a resizable window. "
              "The desktop controls how unavailable buttons appear. On Wayland, the native maximize button can remain available after manual resizing; "
              "an unsupported maximize request returns to the normal size. Changes apply when you click Apply or OK."), m_windowsTitleBar, this);
    titleHelp->setObjectName(QStringLiteral("WinixCopyTitleBarHelp"));
    titleHelp->setAccessibleName(i18nc("@info:accessibility", "About the Winix-style title bar"));
    titleRow->addWidget(titleHelp);
    titleRow->addStretch();
    layout->addLayout(titleRow);
    connect(m_windowsTitleBar, &QCheckBox::toggled, this, [this] {
        m_windowDirty = m_autoClose->isChecked() != m_initialAutoClose || m_windowsTitleBar->isChecked() != m_initialWindowsTitleBar;
        m_error->hide();
        Q_EMIT changed();
    });
    auto *logs = new QWidget(this);
    logs->setObjectName(QStringLiteral("WinixCopyLogSettings"));
    logs->setEnabled(installed);
    auto *form = new QFormLayout(logs);
    form->setContentsMargins(0, 0, 0, 0);
    auto *recordingRow = new QWidget(logs);
    auto *recordingLayout = new QHBoxLayout(recordingRow);
    recordingLayout->setContentsMargins(0, 0, 0, 0);
    m_logsEnabled = new QCheckBox(i18nc("@option:check", "Enable logs"), logs);
    m_logsEnabled->setObjectName(QStringLiteral("enableWinixCopyLogs"));
    m_logsEnabled->setChecked(settings.value(QStringLiteral("Logs/Enabled"), true).toBool());
    recordingLayout->addWidget(m_logsEnabled);
    const auto logDescription = i18nc("@info", "Recording and folder changes apply to new operations. Existing operations finish their logs in the original folder. Cleanup runs when Winix Copy starts and every minute while it is running, even when recording is disabled. Old logs stay in their original folders and remain subject to cleanup.");
    auto *logHelp = new KContextualHelpButton(logDescription, m_logsEnabled, recordingRow);
    logHelp->setObjectName(QStringLiteral("WinixCopyLogsHelp"));
    logHelp->setAccessibleName(i18nc("@info:accessibility", "About logs"));
    recordingLayout->addWidget(logHelp);
    recordingLayout->addStretch();
    form->addRow(i18nc("@title:group", "Logs:"), recordingRow);
    auto *folderRow = new QWidget(logs);
    auto *folderLayout = new QHBoxLayout(folderRow);
    folderLayout->setContentsMargins(0, 0, 0, 0);
    m_logDirectory = new QLineEdit(settings.value(QStringLiteral("Logs/Directory"), defaultLogDirectory()).toString(), folderRow);
    m_logDirectory->setObjectName(QStringLiteral("WinixCopyLogDirectory"));
    m_logDirectory->setMinimumWidth(200);
    auto *browse = new QPushButton(i18nc("@action:button", "Browse…"), folderRow);
    browse->setObjectName(QStringLiteral("browseWinixCopyLogDirectory"));
    auto *resetFolder = new QPushButton(i18nc("@action:button", "Default"), folderRow);
    resetFolder->setObjectName(QStringLiteral("defaultWinixCopyLogDirectory"));
    auto *folderLabel = new QLabel(i18nc("@label:textbox", "Log folder:"), folderRow);
    folderLabel->setBuddy(m_logDirectory);
    folderLayout->addWidget(folderLabel);
    folderLayout->addWidget(m_logDirectory, 1);
    folderLayout->addWidget(browse);
    folderLayout->addWidget(resetFolder);
    form->addRow(QString(), folderRow);
    auto *retentionRow = new QWidget(logs);
    auto *retentionLayout = new QHBoxLayout(retentionRow);
    retentionLayout->setContentsMargins(0, 0, 0, 0);
    m_autoDelete = new QCheckBox(i18nc("@option:check", "Automatically delete logs after:"), retentionRow);
    m_autoDelete->setObjectName(QStringLiteral("autoDeleteWinixCopyLogs"));
    m_autoDelete->setChecked(settings.value(QStringLiteral("Logs/AutoDelete"), true).toBool());
    m_retentionValue = new QSpinBox(retentionRow);
    m_retentionValue->setObjectName(QStringLiteral("WinixCopyLogRetentionValue"));
    m_retentionValue->setAccessibleName(i18nc("@info:accessibility", "Log retention value"));
    m_retentionValue->setRange(1, 36500);
    m_retentionUnit = new QComboBox(retentionRow);
    m_retentionUnit->setObjectName(QStringLiteral("WinixCopyLogRetentionUnit"));
    m_retentionUnit->setAccessibleName(i18nc("@info:accessibility", "Log retention unit"));
    m_retentionUnit->addItem(i18nc("@item:inlistbox time unit", "Days"), QStringLiteral("days"));
    m_retentionUnit->addItem(i18nc("@item:inlistbox time unit", "Hours"), QStringLiteral("hours"));
    m_retentionUnit->addItem(i18nc("@item:inlistbox time unit", "Minutes"), QStringLiteral("minutes"));
    const bool hasUnits = settings.contains(QStringLiteral("Logs/RetentionValue")) || settings.contains(QStringLiteral("Logs/RetentionUnit"));
    bool validNumber = false;
    const int retention = settings.value(hasUnits ? QStringLiteral("Logs/RetentionValue") : QStringLiteral("Logs/RetentionDays"),
                                         hasUnits ? QVariant() : QVariant(14)).toString().toInt(&validNumber);
    const int unit = m_retentionUnit->findData(hasUnits ? settings.value(QStringLiteral("Logs/RetentionUnit")).toString() : QStringLiteral("days"));
    const bool validRetention = validNumber && retention >= 1 && retention <= 36500 && unit >= 0;
    m_retentionValue->setValue(validRetention ? retention : 14);
    m_retentionUnit->setCurrentIndex(validRetention ? unit : 0);
    m_retentionValue->setEnabled(m_autoDelete->isChecked());
    m_retentionUnit->setEnabled(m_autoDelete->isChecked());
    const auto retentionHelp = i18nc("@info:tooltip", "Retention starts when an operation ends. Cleanup checks every minute. Turn off automatic deletion to keep logs indefinitely.");
    m_retentionValue->setToolTip(retentionHelp);
    m_retentionUnit->setToolTip(retentionHelp);
    retentionLayout->addWidget(m_autoDelete);
    retentionLayout->addWidget(m_retentionValue);
    retentionLayout->addWidget(m_retentionUnit);
    retentionLayout->addStretch();
    form->addRow(QString(), retentionRow);
    layout->addWidget(logs);
    m_initialLogs = logPreferences();
    const auto logsChanged = [this] {
        m_logsDirty = logPreferences() != m_initialLogs;
        m_error->hide();
        Q_EMIT changed();
    };
    connect(m_logsEnabled, &QCheckBox::toggled, this, logsChanged);
    connect(m_autoDelete, &QCheckBox::toggled, m_retentionValue, &QSpinBox::setEnabled);
    connect(m_autoDelete, &QCheckBox::toggled, m_retentionUnit, &QComboBox::setEnabled);
    connect(m_autoDelete, &QCheckBox::toggled, this, logsChanged);
    connect(m_retentionValue, &QSpinBox::valueChanged, this, logsChanged);
    connect(m_retentionUnit, &QComboBox::currentIndexChanged, this, logsChanged);
    connect(m_logDirectory, &QLineEdit::textChanged, this, logsChanged);
    connect(resetFolder, &QPushButton::clicked, this, [this] { m_logDirectory->setText(defaultLogDirectory()); });
    connect(browse, &QPushButton::clicked, this, [this] {
        const auto folder = QFileDialog::getExistingDirectory(this, i18nc("@title:window", "Choose Log Folder"), m_logDirectory->text());
        if (!folder.isEmpty()) m_logDirectory->setText(folder);
    });
    m_error->setObjectName(QStringLiteral("WinixCopySettingsError"));
    m_error->setTextFormat(Qt::PlainText);
    m_error->setWordWrap(true);
    m_error->hide();
    layout->addWidget(m_error);
    layout->addStretch();

    connect(m_enabled, &QCheckBox::toggled, this, [this](bool enabled) {
        m_dirty = enabled != m_initialEnabled;
        m_error->hide();
        Q_EMIT changed();
    });
}

QJsonObject WinixCopySettingsPage::logPreferences() const
{
    return {{QStringLiteral("enabled"), m_logsEnabled->isChecked()}, {QStringLiteral("directory"), m_logDirectory->text()},
            {QStringLiteral("autoDelete"), m_autoDelete->isChecked()}, {QStringLiteral("retentionValue"), m_retentionValue->value()},
            {QStringLiteral("retentionUnit"), m_retentionUnit->currentData().toString()}};
}

bool WinixCopySettingsPage::applySettings()
{
    const QSettings settings(configPath(), QSettings::IniFormat);
    if (!m_logsDirty && !m_windowDirty && !m_dirty && (settings.contains(QStringLiteral("Integration/Enabled")) || !m_enabled->isEnabled())) {
        return true;
    }

    const QString program = executable();
    if (program.isEmpty()) {
        m_error->setText(i18nc("@info", "Winix Copy is no longer installed. Reopen Settings after installing it."));
        m_error->show();
        return false;
    }

    // WinixCopy owns its integration and live D-Bus state. Use its public command
    // instead of writing a second preference in the development profile.
    auto environment = QProcessEnvironment::systemEnvironment();
    for (const auto *name : {"CONFIG", "DATA", "CACHE"}) {
        const QString desktop = environment.value(QStringLiteral("WINIXEXPLORER_DESKTOP_%1_HOME").arg(QLatin1String(name)));
        if (!desktop.isEmpty()) {
            environment.insert(QStringLiteral("XDG_%1_HOME").arg(QLatin1String(name)), desktop);
        }
    }
    QProcess process;
    process.setProcessEnvironment(environment);
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    connect(&process, &QProcess::finished, &loop, &QEventLoop::quit);
    connect(&process, &QProcess::errorOccurred, &loop, &QEventLoop::quit);
    connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    QStringList arguments;
    if (m_dirty || !settings.contains(QStringLiteral("Integration/Enabled"))) {
        arguments << (m_enabled->isChecked() ? QStringLiteral("--enable") : QStringLiteral("--disable"));
    }
    if (m_logsDirty) arguments << QStringLiteral("--configure-logs") << QString::fromUtf8(QJsonDocument(logPreferences()).toJson(QJsonDocument::Compact));
    if (m_windowDirty) arguments << QStringLiteral("--configure-window")
        << QString::fromUtf8(QJsonDocument(QJsonObject{{QStringLiteral("autoClose"), m_autoClose->isChecked()}, {QStringLiteral("windowsStyleTitleBar"), m_windowsTitleBar->isChecked()}}).toJson(QJsonDocument::Compact));
    arguments << QStringLiteral("--background");
    process.start(program, arguments);
    process.closeWriteChannel();
    timeout.start(15000);
    // Keep repainting while the integration helper runs, but prevent another
    // Apply/OK/Cancel from reentering this settings transaction.
    loop.exec(QEventLoop::ExcludeUserInputEvents);
    const bool timedOut = !timeout.isActive();
    timeout.stop();
    if (process.state() != QProcess::NotRunning) {
        process.kill();
        process.waitForFinished(1000);
    }
    if (timedOut || process.error() == QProcess::FailedToStart || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const QString detail = QString::fromLocal8Bit(process.readAllStandardError()).trimmed().left(1000);
        m_error->setText(timedOut ? i18nc("@info", "Winix Copy did not respond in time. Try again.")
                                 : i18nc("@info", "Could not change the Winix Copy setting. %1", detail.isEmpty() ? process.errorString() : detail));
        m_error->show();
        return false;
    }
    m_initialEnabled = m_enabled->isChecked();
    m_dirty = false;
    m_initialLogs = logPreferences();
    m_logsDirty = false;
    m_initialWindowsTitleBar = m_windowsTitleBar->isChecked();
    m_initialAutoClose = m_autoClose->isChecked();
    m_windowDirty = false;
    m_error->hide();
    return true;
}

void WinixCopySettingsPage::restoreDefaults()
{
    m_enabled->setChecked(!executable().isEmpty());
    // Defaults is an explicit choice even if the checkbox already matches it;
    // WinixCopy may have changed its preference since this page was opened.
    m_dirty = m_enabled->isEnabled();
    m_windowsTitleBar->setChecked(true);
    m_autoClose->setChecked(true);
    m_windowDirty = m_autoClose->isEnabled();
    m_logsEnabled->setChecked(true);
    m_logDirectory->setText(defaultLogDirectory());
    m_autoDelete->setChecked(true);
    m_retentionValue->setValue(14);
    m_retentionUnit->setCurrentIndex(0);
    m_logsDirty = m_enabled->isEnabled();
    Q_EMIT changed();
}

#include "moc_winixcopysettingspage.cpp"
