// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "dialog.h"
#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QHash>
#include <QPointer>

namespace WinixChooser
{
class Request final : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.Request")
public:
    Request(Dialog *dialog, const QString &sender, QObject *parent);
public Q_SLOTS:
    void Close();
private:
    QPointer<Dialog> m_dialog;
    QString m_sender;
};
class Portal final : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.impl.portal.FileChooser")
    Q_PROPERTY(uint version READ version CONSTANT)
public:
    explicit Portal(const QDBusConnection &bus, QObject *parent = nullptr);
    uint version() const { return 3; }
    QList<Dialog *> dialogs() const;
public Q_SLOTS:
    uint OpenFile(const QDBusObjectPath &handle, const QString &appId, const QString &parentWindow, const QString &title, const QVariantMap &options, QVariantMap &results);
    uint SaveFile(const QDBusObjectPath &handle, const QString &appId, const QString &parentWindow, const QString &title, const QVariantMap &options, QVariantMap &results);
    uint SaveFiles(const QDBusObjectPath &handle, const QString &appId, const QString &parentWindow, const QString &title, const QVariantMap &options, QVariantMap &results);
private:
    uint show(Dialog::Operation operation, const QDBusObjectPath &handle, const QString &appId, const QString &parentWindow, const QString &title, const QVariantMap &options);
    QDBusConnection m_bus;
    QHash<QString, QPointer<Dialog>> m_dialogs;
};
}
