// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "storage/registeredvolumes.h"

class QDialog;
class QIcon;
class QWidget;

namespace ThisPc
{
QDialog *showRegisteredVolumeProperties(QWidget &parent, const RegisteredVolumes::Volume &volume, const QString &name, const QIcon &icon);
}
