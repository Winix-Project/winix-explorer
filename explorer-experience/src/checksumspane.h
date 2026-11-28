// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

class KFileItem;
class QWidget;

namespace ExplorerExperience
{
QWidget *createChecksumsPane(const KFileItem &item, QWidget *parent);
}
