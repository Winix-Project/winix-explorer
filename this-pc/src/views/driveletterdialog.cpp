// SPDX-License-Identifier: GPL-2.0-or-later

#include "driveletterdialog.h"
#include "storage/driveletters.h"
#include "plugins/contextmenuplugin.h"

#include <KLocalizedString>

#include <QInputDialog>
#include <QMenu>
#include <QMessageBox>
#include <QPointer>

#include <utility>

namespace
{
void changeLetter(QWidget &parent, const QString &id, const std::function<void(const QString &)> &reportError)
{
    const QPointer<QWidget> dialogParent(&parent);
    auto &letters = DriveLetters::instance();
    struct Choice {
        QChar letter;
        QString owner;
    };
    QStringList labels;
    QList<Choice> choices;
    const auto currentLetter = letters.letter(id);
    int current = -1;
    for (char next = 'C'; next <= 'Z'; ++next) {
        const QChar letter = QLatin1Char(next);
        if (!letters.canUseLetter(id, letter)) {
            continue;
        }
        const auto owner = letters.letterOwner(letter);
        const auto ownerName = letters.volumeName(owner);
        if (!owner.isEmpty() && (!letters.canChangeLetter(owner) || ownerName.isEmpty())) {
            continue;
        }
        QString label = QString(letter) + QLatin1Char(':');
        if (!ownerName.isEmpty() && owner != id) {
            label = i18nc("@item drive letter in use by a named volume", "%1 — %2", label, ownerName);
        }
        if (letter == currentLetter) {
            current = labels.size();
        }
        labels.append(label);
        choices.append({letter, owner});
    }
    if (current < 0) {
        return;
    }
    bool accepted = false;
    const auto prompt = i18nc("@label:listbox", "Drive letter for %1", letters.volumeName(id));
    const auto chosen = QInputDialog::getItem(&parent,
                                              i18nc("@title:window", "Change Drive Letter"),
                                              QStringLiteral("<qt>%1</qt>").arg(prompt.toHtmlEscaped()),
                                              labels,
                                              current,
                                              false,
                                              &accepted);
    const auto selection = labels.indexOf(chosen);
    if (!dialogParent || !accepted || selection < 0) {
        return;
    }
    const auto &choice = choices.at(selection);
    if (!choice.owner.isEmpty() && choice.owner != id) {
        const auto question = i18nc("@info", "Swap the drive letters of %1 and %2?", letters.volumeName(id), letters.volumeName(choice.owner));
        if (QMessageBox::question(dialogParent.data(), i18nc("@title:window", "Swap Drive Letters"),
                                  QStringLiteral("<qt>%1</qt>").arg(question.toHtmlEscaped())) != QMessageBox::Yes) {
            return;
        }
    }
    if (!dialogParent) {
        return;
    }
    if (!letters.changeLetter(id, choice.letter, choice.owner) && dialogParent) {
        reportError(i18nc("@info", "The drive letter could not be saved. Please try again."));
    }
}
}

QAction *DriveLetterDialog::addAction(QMenu &menu, QWidget &parent, const QString &id, std::function<void(const QString &)> reportError)
{
    if (!DriveLetters::instance().canChangeLetter(id)) {
        return nullptr;
    }
    auto *action = menu.addAction(i18nc("@action:inmenu", "Change Drive Letter"), &parent, [&parent, id, reportError = std::move(reportError)] {
        changeLetter(parent, id, reportError);
    });
    WinixExplorer::ContextMenu::mark(action, "change drive letter");
    return action;
}
