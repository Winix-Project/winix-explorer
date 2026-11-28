// SPDX-FileCopyrightText: 2026 JokanderX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "transaction.h"

#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <utility>

namespace WinixPackageKit
{
static const QString service = QStringLiteral("org.freedesktop.PackageKit");
static const QString interface = QStringLiteral("org.freedesktop.PackageKit.Transaction");

Transaction::Transaction(QObject *parent, const QDBusConnection &bus)
    : QObject(parent), m_bus(bus)
{
    auto watcher = new QDBusServiceWatcher(service, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, &Transaction::ownerChanged);
}

void Transaction::start(const QString &method, const QVariantList &arguments)
{
    if (m_started) {
        return;
    }
    m_started = true;
    m_method = method;
    m_arguments = arguments;
    const auto message = QDBusMessage::createMethodCall(service, QStringLiteral("/org/freedesktop/PackageKit"), service,
                                                       QStringLiteral("CreateTransaction"));
    auto pending = new QDBusPendingCallWatcher(m_bus.asyncCall(message), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending]() {
        QDBusPendingReply<QDBusObjectPath> reply = *pending;
        pending->deleteLater();
        if (m_finished) {
            return;
        }
        if (reply.isError()) {
            complete(2, reply.error().name(), reply.error().message());
            return;
        }
        m_path = reply.value().path();
        // Subscribe before starting: fast backends can signal before the method reply.
        const bool subscribed =
            m_bus.connect(service, m_path, interface, QStringLiteral("Package"), this, SLOT(package(uint,QString,QString)))
            && m_bus.connect(service, m_path, interface, QStringLiteral("Details"), this, SLOT(details(QVariantMap)))
            && m_bus.connect(service, m_path, interface, QStringLiteral("ErrorCode"), this, SLOT(errorCode(uint,QString)))
            && m_bus.connect(service, m_path, interface, QStringLiteral("Finished"), this, SLOT(transactionFinished(uint,uint)))
            && m_bus.connect(service, m_path, QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("PropertiesChanged"),
                             this, SLOT(propertiesChanged(QString,QVariantMap,QStringList)));
        if (!subscribed) {
            complete(2, QStringLiteral("SignalSubscriptionFailed"), m_bus.lastError().message());
            return;
        }
        call(QStringLiteral("SetHints"), {QStringList{QStringLiteral("interactive=true")}}, true);
    });
}

void Transaction::call(const QString &method, const QVariantList &arguments, bool hints)
{
    auto message = QDBusMessage::createMethodCall(service, m_path, interface, method);
    message.setArguments(arguments);
    message.setInteractiveAuthorizationAllowed(true);
    auto pending = new QDBusPendingCallWatcher(m_bus.asyncCall(message), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, pending, hints]() {
        QDBusPendingReply<> reply = *pending;
        pending->deleteLater();
        if (m_finished) {
            return;
        }
        if (reply.isError()) {
            complete(2, reply.error().name(), reply.error().message());
        } else if (hints) {
            call(m_method, m_arguments);
        }
    });
}

void Transaction::package(uint, const QString &id, const QString &)
{
    if (!m_finished) Q_EMIT packageFound(id);
}

void Transaction::details(const QVariantMap &values)
{
    if (!m_finished) Q_EMIT detailsFound(values);
}

void Transaction::errorCode(uint code, const QString &details)
{
    if (m_finished) return;
    m_error = QString::number(code);
    m_details = details;
}

void Transaction::transactionFinished(uint status, uint)
{
    complete(status, m_error, m_details);
}

void Transaction::propertiesChanged(const QString &changedInterface, const QVariantMap &values, const QStringList &)
{
    if (m_finished || changedInterface != interface) return;
    auto value = [](QVariant variant) {
        return variant.metaType() == QMetaType::fromType<QDBusVariant>() ? variant.value<QDBusVariant>().variant() : variant;
    };
    if (values.contains(QStringLiteral("Percentage"))) m_percentage = value(values.value(QStringLiteral("Percentage"))).toUInt();
    if (values.contains(QStringLiteral("Speed"))) m_speed = value(values.value(QStringLiteral("Speed"))).toULongLong();
    Q_EMIT progress(m_percentage, m_speed);
}

void Transaction::ownerChanged(const QString &, const QString &oldOwner, const QString &newOwner)
{
    if (m_started && !m_path.isEmpty() && !oldOwner.isEmpty() && oldOwner != newOwner) {
        complete(2, QStringLiteral("DaemonDisconnected"), tr("The system package service disconnected."));
    }
}

void Transaction::complete(uint status, const QString &error, const QString &details)
{
    if (m_finished) return;
    m_finished = true;
    Q_EMIT finished(status, error, details);
}

Removal::Removal(QObject *parent, const QDBusConnection &bus)
    : QObject(parent), m_bus(bus)
{
}

void Removal::start(const QString &packageId)
{
    if (m_started) return;
    m_started = true;
    m_id = packageId;
    resolve();
}

void Removal::resolve()
{
    const auto requested = m_id.split(QLatin1Char(';'));
    if (requested.size() != 4 || requested[0].isEmpty() || requested[1].isEmpty() || requested[2].isEmpty()) {
        complete(2, QStringLiteral("InvalidPackageId"), tr("The local file did not identify an installed package."));
        return;
    }
    auto transaction = new Transaction(this, m_bus);
    m_plan.clear();
    connect(transaction, &Transaction::packageFound, this, [this, requested](const QString &id) {
        const auto candidate = id.split(QLatin1Char(';'));
        if (candidate.size() == 4 && candidate.mid(0, 3) == requested.mid(0, 3) && !m_plan.contains(id)) m_plan.append(id);
    });
    connect(transaction, &Transaction::finished, this,
            [this, transaction](uint status, const QString &error, const QString &details) {
        transaction->deleteLater();
        if (status != Success || !error.isEmpty()) {
            complete(status, error, details);
        } else if (m_plan.size() != 1) {
            complete(2, QStringLiteral("PackageNotInstalled"), tr("The exact package from this file is not installed or could not be identified uniquely."));
        } else {
            m_id = m_plan.first();
            remove(false);
        }
    });
    transaction->start(QStringLiteral("Resolve"), {QVariant::fromValue(Installed), QStringList{requested.first()}});
}

void Removal::remove(bool allowDeps)
{
    auto transaction = new Transaction(this, m_bus);
    connect(transaction, &Transaction::finished, this,
            [this, transaction, allowDeps](uint status, const QString &error, const QString &details) {
        transaction->deleteLater();
        // DNF explicitly rejects allowDeps=false, even for a leaf package.
        // Do not treat authorization, other backend errors or cancellations
        // as permission to broaden the operation.
        if (!allowDeps && error == QLatin1String("3") && details == QLatin1String("!allow_deps is not supported")) {
            simulate();
        } else {
            complete(status, error, details);
        }
    });
    transaction->start(QStringLiteral("RemovePackages"),
                       {QVariant::fromValue(OnlyTrusted), QStringList{m_id}, allowDeps, false});
}

void Removal::simulate()
{
    auto transaction = new Transaction(this, m_bus);
    m_plan.clear();
    connect(transaction, &Transaction::packageFound, this, [this](const QString &id) { m_plan.append(id); });
    connect(transaction, &Transaction::finished, this,
            [this, transaction](uint status, const QString &error, const QString &details) {
        transaction->deleteLater();
        if (status != Success || !error.isEmpty()) {
            complete(status, error, details);
            return;
        }
        const auto requested = m_id.split(QLatin1Char(';'));
        bool exact = requested.size() == 4 && !m_plan.isEmpty();
        for (const auto &id : std::as_const(m_plan)) {
            const auto planned = id.split(QLatin1Char(';'));
            exact = exact && planned.size() == 4 && planned.mid(0, 3) == requested.mid(0, 3);
        }
        if (!exact) {
            complete(2, QStringLiteral("DependencyRemovalRequired"),
                     tr("Other installed packages depend on this package, or its removal could not be verified. "
                        "Use the system software manager to review its removal."));
            return;
        }
        // Use the installed ID returned by the backend, not the local-file ID.
        m_id = m_plan.first();
        remove(true);
    });
    transaction->start(QStringLiteral("RemovePackages"),
                       {QVariant::fromValue(OnlyTrusted | Simulate), QStringList{m_id}, true, false});
}

void Removal::complete(uint status, const QString &error, const QString &details)
{
    if (m_finished) return;
    m_finished = true;
    Q_EMIT finished(status, error, details);
}
}
