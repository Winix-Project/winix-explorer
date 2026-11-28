/*
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef THISPCLOCATION_H
#define THISPCLOCATION_H

#include "winixexplorer_export.h"
#include "plugins/registeredvolumeurl.h"
#include "plugins/thispcappearance.h"

#include <KConfigWatcher>

#include <QObject>
#include <QUrl>

namespace WinixExplorer
{
class ThisPcPlugin;
}

namespace ThisPc
{
WINIXEXPLORER_EXPORT WinixExplorer::ThisPcPlugin *plugin();
WINIXEXPLORER_EXPORT QUrl resolve(const QUrl &location);

class WINIXEXPLORER_EXPORT Appearance : public QObject
{
    Q_OBJECT
public:
    static Appearance *instance();
    void refresh();

Q_SIGNALS:
    void aboutToChange();
    void changed();

private:
    Appearance();
    const KConfigWatcher::Ptr m_watcher;
    QString m_name;
    QString m_icon;
};

inline const QUrl &url()
{
    static const QUrl location(QStringLiteral("thispc:/"));
    return location;
}

inline QString name()
{
    return WinixExplorer::ThisPcAppearance::name();
}

inline QIcon icon()
{
    return WinixExplorer::ThisPcAppearance::icon();
}

inline bool isLocation(const QUrl &location)
{
    return location == url() || !WinixExplorer::RegisteredVolumeUrl::id(location).isEmpty();
}
}

#endif
