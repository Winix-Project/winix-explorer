/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef REGISTEREDVOLUMES_H
#define REGISTEREDVOLUMES_H

#include <QHash>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QUrl>
#include <QVariantMap>
#include <Solid/Device>


class RegisteredVolumes : public QObject
{
    Q_OBJECT

public:
    struct Volume {
        QString id;
        QString name;
        QString source;
        QString format;
        QUrl mountUrl;
        bool unlocked = false;
        bool busy = false;
        Solid::Device sourceDevice = Solid::Device();
        bool sourceAvailable = false;
    };

    struct Candidate {
        QString name;
        QString source;
        Solid::Device sourceDevice;
        bool busy = false;
    };

    static RegisteredVolumes &instance();
    QList<Volume> volumes() const;
    Volume volume(const QString &id) const;
    QList<Candidate> availableDevices(bool usbPartitionsOnly = false) const;
    static QString unknownDeviceId(const QString &source);
    static QString mappingId(const Solid::Device &device);
    static bool isDetachedMapping(const Solid::Device &device);
    void add(const QString &name, const QString &source, const QString &format);
    void remove(const QString &id);
    bool open(const QString &id, const QString &password);
    bool openUnknownDevice(const QString &source, const QString &password);
    void lock(const QString &id);

Q_SIGNALS:
    void changed();
    void opened(const QString &id, const QUrl &url);
    void failed(const QString &id, const QString &message);
    void sourceDisconnected(const QString &mountPath);

private Q_SLOTS:
    void blockPropertiesChanged(const QString &, const QVariantMap &changedProperties, const QStringList &invalidatedProperties);

private:
    RegisteredVolumes();
    static QString mappedDevice(const QString &id);
    void unmountDisconnectedVolumes();
    void unmountDisconnectedVolume(const QString &id, const QString &mountPath = {});
    void mount(const QString &id, int attempts = 40);
    void closeMapping(const QString &id, const QString &mountError = {});
    void finish(const QString &id, const QString &error = {}, const QUrl &url = {});
    enum class Operation { None, Mount, UnlockAndMount, Lock };
    QHash<QString, Operation> m_operations;
    QHash<QString, Volume> m_discoveries;
    QSet<QString> m_disconnectedUnmounts;
};

#endif
