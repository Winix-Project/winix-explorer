// SPDX-License-Identifier: GPL-2.0-or-later
#include "portal.h"
#include <KWindowSystem>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QDBusServiceWatcher>

namespace WinixChooser
{
Request::Request(Dialog *dialog, const QString &sender, QObject *parent)
    : QObject(parent), m_dialog(dialog), m_sender(sender) {}
void Request::Close()
{
    if (calledFromDBus() && message().service() == m_sender && m_dialog) m_dialog->reject();
}
Portal::Portal(const QDBusConnection &bus, QObject *parent) : QObject(parent), m_bus(bus)
{
    registerTypes();
    auto *watcher = new QDBusServiceWatcher(QStringLiteral("org.freedesktop.portal.Desktop"), bus, QDBusServiceWatcher::WatchForUnregistration, this);
    connect(watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] {
        const auto pending = dialogs();
        for (auto *dialog : pending) dialog->reject();
    });
}
QList<Dialog *> Portal::dialogs() const
{
    QList<Dialog *> result;
    for (const auto &dialog : m_dialogs) if (dialog) result.append(dialog);
    return result;
}
uint Portal::OpenFile(const QDBusObjectPath &handle, const QString &appId, const QString &parentWindow, const QString &title, const QVariantMap &options, QVariantMap &results)
{
    Q_UNUSED(results)
    return show(Dialog::Open, handle, appId, parentWindow, title, options);
}
uint Portal::SaveFile(const QDBusObjectPath &handle, const QString &appId, const QString &parentWindow, const QString &title, const QVariantMap &options, QVariantMap &results)
{
    Q_UNUSED(results)
    return show(Dialog::Save, handle, appId, parentWindow, title, options);
}
uint Portal::SaveFiles(const QDBusObjectPath &handle, const QString &appId, const QString &parentWindow, const QString &title, const QVariantMap &options, QVariantMap &results)
{
    Q_UNUSED(results)
    return show(Dialog::SaveMany, handle, appId, parentWindow, title, options);
}
uint Portal::show(Dialog::Operation operation, const QDBusObjectPath &handle, const QString &appId, const QString &parentWindow, const QString &title, const QVariantMap &options)
{
    Q_UNUSED(appId)
    // Backends are called by the broker, never directly by applications.
    const QDBusReply<QString> owner = m_bus.interface()->serviceOwner(QStringLiteral("org.freedesktop.portal.Desktop"));
    if (!calledFromDBus() || !owner.isValid() || message().service() != owner.value()) return 2;
    const auto path = handle.path();
    if (!path.startsWith(QStringLiteral("/org/freedesktop/portal/desktop/request/")) || path.size() > 512 || m_dialogs.contains(path) || m_dialogs.size() >= 8) return 2;
    if (title.size() > 4096 || options.size() > 32 || options.value(QStringLiteral("current_name")).toString().size() > 32768) return 2;
    for (const auto *key : {"current_folder", "current_file"}) if (options.value(QLatin1String(key)).toByteArray().size() > 32768) return 2;
    const auto filters = qdbus_cast<Filters>(options.value(QStringLiteral("filters")));
    const auto choices = qdbus_cast<Choices>(options.value(QStringLiteral("choices")));
    if (filters.size() > 128 || choices.size() > 64) return 2;
    qsizetype textSize = title.size();
    for (const auto &filter : filters) {
        if (filter.name.size() > 1024 || filter.patterns.size() > 128) return 2;
        textSize += filter.name.size();
        for (const auto &pattern : filter.patterns) {
            if (pattern.type > 1 || pattern.value.size() > 4096) return 2;
            textSize += pattern.value.size();
        }
        if (textSize > 65536) return 2;
    }
    QSet<QString> ids;
    for (const auto &choice : choices) {
        if (choice.id.isEmpty() || ids.contains(choice.id) || choice.id.size() > 256 || choice.label.size() > 4096 || choice.values.size() > 128) return 2;
        ids.insert(choice.id);
        textSize += choice.id.size() + choice.label.size() + choice.selected.size();
        for (const auto &value : choice.values) {
            if (value.id.size() > 256 || value.label.size() > 4096) return 2;
            textSize += value.id.size() + value.label.size();
        }
        if (textSize > 65536) return 2;
    }
    if (operation == Dialog::SaveMany) {
        const auto names = qdbus_cast<QList<QByteArray>>(options.value(QStringLiteral("files")));
        if (names.isEmpty() || names.size() > 4096) return 2;
        for (const auto &name : names) if (name.size() > 32768) return 2;
    }
    auto *dialog = new Dialog(operation, title, options);
    auto *request = new Request(dialog, message().service(), this);
    if (!m_bus.registerObject(path, request, QDBusConnection::ExportAllSlots)) { delete request; delete dialog; return 2; }
    setDelayedReply(true);
    const QDBusMessage call = message();
    m_dialogs.insert(path, dialog);
    connect(dialog, &Dialog::finished, this, [this, dialog, request, path, call](int result) {
        const uint response = result == QDialog::Accepted ? 0 : 1;
        m_bus.send(call.createReply({QVariant::fromValue(response), result == QDialog::Accepted ? dialog->results() : QVariantMap{}}));
        m_bus.unregisterObject(path);
        m_dialogs.remove(path);
        request->deleteLater();
        dialog->deleteLater();
    });
    dialog->setWindowModality(options.value(QStringLiteral("modal"), true).toBool() ? Qt::WindowModal : Qt::NonModal);
    dialog->winId();
    if (parentWindow.startsWith(QStringLiteral("wayland:")) && parentWindow.size() < 4096) KWindowSystem::setMainWindow(dialog->windowHandle(), parentWindow.mid(8));
    else if (parentWindow.startsWith(QStringLiteral("x11:"))) {
        bool ok = false;
        const qulonglong id = parentWindow.mid(4).toULongLong(&ok, 16);
        if (ok) KWindowSystem::setMainWindow(dialog->windowHandle(), WId(id));
    }
    dialog->show();
    return 0;
}
}
#include "moc_portal.cpp"
