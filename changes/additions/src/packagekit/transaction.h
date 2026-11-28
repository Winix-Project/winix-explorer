// SPDX-FileCopyrightText: 2026 JokanderX
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QDBusConnection>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

namespace WinixPackageKit
{
// PackageKit 1.x wire constants, independent of the Qt binding's SONAME.
inline constexpr qulonglong NoFilter = 2;
inline constexpr qulonglong Installed = 4;
inline constexpr qulonglong NoFlags = 1;
inline constexpr qulonglong OnlyTrusted = 2;
inline constexpr qulonglong Simulate = 4;
inline constexpr uint Success = 1;

class Transaction : public QObject
{
    Q_OBJECT
public:
    explicit Transaction(QObject *parent = nullptr, const QDBusConnection &bus = QDBusConnection::systemBus());
    void start(const QString &method, const QVariantList &arguments);

Q_SIGNALS:
    void packageFound(const QString &id);
    void detailsFound(const QVariantMap &details);
    void progress(uint percentage, qulonglong speed);
    void finished(uint status, const QString &error, const QString &details);

private Q_SLOTS:
    void package(uint info, const QString &id, const QString &summary);
    void details(const QVariantMap &values);
    void errorCode(uint code, const QString &details);
    void transactionFinished(uint status, uint runtime);
    void propertiesChanged(const QString &interface, const QVariantMap &values, const QStringList &invalidated);
    void ownerChanged(const QString &name, const QString &oldOwner, const QString &newOwner);

private:
    void call(const QString &method, const QVariantList &arguments, bool hints = false);
    void complete(uint status, const QString &error = {}, const QString &details = {});
    QDBusConnection m_bus;
    QString m_path, m_method, m_error, m_details;
    QVariantList m_arguments;
    bool m_started = false, m_finished = false;
    uint m_percentage = 101;
    qulonglong m_speed = 0;
};

// Preserve no-dependent-removal semantics on backends that require allowDeps.
// A simulation must contain only the exact requested name/version/architecture.
class Removal : public QObject
{
    Q_OBJECT
public:
    explicit Removal(QObject *parent = nullptr, const QDBusConnection &bus = QDBusConnection::systemBus());
    void start(const QString &packageId);

Q_SIGNALS:
    void finished(uint status, const QString &error, const QString &details);

private:
    void resolve();
    void remove(bool allowDeps);
    void simulate();
    void complete(uint status, const QString &error, const QString &details);
    QDBusConnection m_bus;
    QString m_id;
    QStringList m_plan;
    bool m_started = false, m_finished = false;
};
}
