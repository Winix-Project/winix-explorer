// SPDX-License-Identifier: GPL-2.0-or-later
#include "defaultsettingspage.h"
#include "desktopintegration.h"

#include "../informationbutton.h"
#include <KLocalizedString>
#include <QCheckBox>
#include <QCoreApplication>
#include <QEventLoop>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTimer>
#include <QVBoxLayout>


DefaultSettingsPage::DefaultSettingsPage(QWidget *parent, const QString &program, bool embedded)
    : QWidget(parent)
    , m_program(program.isEmpty() ? QCoreApplication::applicationFilePath() : program)
{
    setObjectName(QStringLiteral("WinixDefaultsSettingsPage"));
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
    m_default = addOption(QStringLiteral("makeWinixDefault"), i18nc("@option:check", "Make Winix Explorer the default file manager"),
        i18nc("@info", "Open folders from other applications with Winix Explorer. Apply or OK saves this choice. Turning it off restores the previous setting if Winix Explorer is still the default."));
    m_metaE = addOption(QStringLiteral("openWinixWithMetaE"), i18nc("@option:check", "Open Winix Explorer with Meta+E"),
        i18nc("@info", "Assign Meta+E to Winix Explorer, independently of the default file manager. Meta is the key usually marked with a Windows logo. Apply or OK saves this choice. Turning it off restores the previous shortcut unless it has since been changed elsewhere."));
    m_initialDefault = WinixExplorer::DesktopIntegration::enabled("DefaultFileManager");
    m_initialMetaE = WinixExplorer::DesktopIntegration::enabled("MetaE");
    m_default->setChecked(m_initialDefault);
    m_metaE->setChecked(m_initialMetaE);
    m_error = new QLabel(this);
    m_error->setObjectName(QStringLiteral("WinixDefaultsSettingsError"));
    m_error->setWordWrap(true);
    m_error->hide();
    layout->addWidget(m_error);
    if (!embedded) layout->addStretch();
    for (auto *option : {m_default, m_metaE}) connect(option, &QCheckBox::toggled, this, [this] { m_error->hide(); Q_EMIT changed(); });
}

bool DefaultSettingsPage::applySettings()
{
    m_error->hide();
    auto apply = [&](QCheckBox *option, bool &initial, const QString &key) {
        if (option->isChecked() == initial) return true;
        auto environment = QProcessEnvironment::systemEnvironment();
        for (const auto *name : {"CONFIG", "DATA", "CACHE", "STATE"}) {
            const QString suffix = QStringLiteral("%1_HOME").arg(QLatin1String(name));
            const auto desktop = environment.value(QStringLiteral("WINIXEXPLORER_DESKTOP_") + suffix);
            if (!desktop.isEmpty()) environment.insert(QStringLiteral("XDG_") + suffix, desktop);
        }
        // Restore the desktop search paths instead of the development profile fallbacks.
        for (const auto *name : {"CONFIG", "DATA"}) {
            const auto suffix = QStringLiteral("%1_DIRS").arg(QLatin1String(name));
            const auto desktop = environment.value(QStringLiteral("WINIXEXPLORER_DESKTOP_") + suffix);
            if (!desktop.isEmpty()) environment.insert(QStringLiteral("XDG_") + suffix, desktop);
        }
        QProcess process;
        process.setProcessEnvironment(environment);
        QEventLoop loop;
        QTimer timeout;
        timeout.setSingleShot(true);
        connect(&process, &QProcess::finished, &loop, &QEventLoop::quit);
        connect(&process, &QProcess::errorOccurred, &loop, &QEventLoop::quit);
        connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
        const QJsonObject request{{QStringLiteral("option"), key}, {QStringLiteral("enabled"), option->isChecked()}};
        process.start(m_program, {QStringLiteral("--configure-desktop-integration"), QString::fromUtf8(QJsonDocument(request).toJson(QJsonDocument::Compact))});
        process.closeWriteChannel();
        timeout.start(20000);
        loop.exec(QEventLoop::ExcludeUserInputEvents);
        const bool timedOut = !timeout.isActive();
        timeout.stop();
        if (process.state() != QProcess::NotRunning) { process.kill(); process.waitForFinished(); }
        const auto reply = QJsonDocument::fromJson(process.readAllStandardOutput()).object();
        if (timedOut || process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0 || !reply.value(QStringLiteral("ok")).toBool()) {
            const auto detail = reply.value(QStringLiteral("error")).toString();
            m_error->setText(detail.isEmpty() ? i18nc("@info", "Could not apply the desktop setting. Try again.") : detail);
            m_error->show();
            return false;
        }
        initial = option->isChecked();
        return true;
    };
    return apply(m_default, m_initialDefault, QStringLiteral("DefaultFileManager")) && apply(m_metaE, m_initialMetaE, QStringLiteral("MetaE"));
}
void DefaultSettingsPage::restoreDefaults()
{
    m_default->setChecked(false);
    m_metaE->setChecked(false);
}

#include "moc_defaultsettingspage.cpp"
