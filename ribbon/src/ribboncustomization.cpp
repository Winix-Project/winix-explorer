// SPDX-License-Identifier: GPL-2.0-or-later

#include "ribboncustomization.h"
#include "ribboncontext.h"

#include <KActionCollection>
#include <KEditToolBar>
#include <KLocalizedString>
#include <KMessageBox>
#include <KXMLGUIBuilder>
#include <KXMLGUIClient>
#include <KXMLGUIFactory>
#include <KXmlGuiWindow>

#include <QDialogButtonBox>
#include <QComboBox>
#include <QDomDocument>
#include <QFile>
#include <QInputDialog>
#include <QLineEdit>
#include <QKeyEvent>
#include <QPushButton>
#include <QPointer>
#include <QScopeGuard>
#include <QSaveFile>
#include <QUuid>
#include <QVBoxLayout>

#include <optional>

using namespace Qt::StringLiterals;

namespace
{
// The standard KDE editor works against a private draft factory. Its containers
// only store actions, so editing never moves live navigators or search widgets.
class DraftBuilder final : public KXMLGUIBuilder
{
public:
    explicit DraftBuilder(QWidget *storage) : KXMLGUIBuilder(storage), m_storage(storage) {}

    QWidget *createContainer(QWidget *, int, const QDomElement &, QAction *&action) override
    {
        action = nullptr;
        return new QWidget(m_storage);
    }

    void removeContainer(QWidget *container, QWidget *, QDomElement &, QAction *) override
    {
        delete container;
    }

private:
    QWidget *m_storage;
};

class DraftClient final : public KXMLGUIClient
{
public:
    explicit DraftClient(KXmlGuiWindow &window)
    {
        setComponentName(window.componentName(), i18nc("ribbon toolbar editor component", "Winix Explorer"));
        for (auto *action : window.actionCollection()->actions()) {
            actionCollection()->addAction(action->objectName(), action);
        }
        loadStandardsXmlFile();
        setXMLFile(u":/kxmlgui5/winixexplorer/ribbonui.rc"_s, true);
    }
};

QDomDocument readDocument(const QString &path)
{
    QFile file(path);
    QDomDocument document;
    if (file.open(QIODevice::ReadOnly)) {
        document.setContent(&file);
    }
    return document;
}

bool writeDocument(const QString &path, const QDomDocument &document)
{
    if (document.documentElement().isNull()) {
        return false;
    }
    QSaveFile file(path);
    const auto contents = document.toByteArray(2);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size() && file.commit();
}

void hideDeferredContextToolbars(QDomDocument &document)
{
    const auto bars = document.elementsByTagName(u"ToolBar"_s);
    for (const auto &tab : Ribbon::allContextTabs()) {
        if (tab.enabled) {
            continue;
        }
        const auto name = Ribbon::contextToolbarName(tab.id);
        for (int i = 0; i < bars.size(); ++i) {
            auto bar = bars.at(i).toElement();
            if (bar.attribute(u"name"_s) == name) {
                // Also hide entries in saved layouts, retaining their tools for V2.
                bar.setAttribute(u"noEdit"_s, u"true"_s);
            }
        }
    }
}

// Use the same document order and noEdit/MenuBar rules as KDE's toolbar chooser.
QList<QDomElement> editableToolbars(const QDomElement &start)
{
    QList<QDomElement> result;
    for (auto element = start; !element.isNull(); element = element.nextSiblingElement()) {
        if (element.tagName() == u"ToolBar") {
            if (element.attribute(u"noEdit"_s) != u"true") {
                result.append(element);
            }
        } else if (element.tagName() != u"MenuBar") {
            result.append(editableToolbars(element.firstChildElement()));
        }
    }
    return result;
}

QDomElement findToolbar(const QDomDocument &document, const QString &id)
{
    for (const auto &toolbar : editableToolbars(document.documentElement())) {
        if (toolbar.attribute(u"name"_s) == id) {
            return toolbar;
        }
    }
    return {};
}

std::optional<QString> promptTabName(QWidget &parent, bool rename, const QString &current = {})
{
    const QPointer<QInputDialog> dialog(new QInputDialog(&parent));
    const auto cleanup = qScopeGuard([dialog] { delete dialog.data(); });
    dialog->setObjectName(u"ribbonTabNameDialog"_s);
    dialog->setWindowTitle(rename ? i18nc("@title:window", "Rename Ribbon Tab") : i18nc("@title:window", "Add Ribbon Tab"));
    dialog->setLabelText(i18nc("@label:textbox", "Tab name:"));
    dialog->setInputMode(QInputDialog::TextInput);
    dialog->setTextValue(current);
    QObject::connect(dialog.data(), &QInputDialog::textValueChanged, dialog.data(), [dialog](const QString &text) {
        if (auto *box = dialog->findChild<QDialogButtonBox *>()) {
            box->button(QDialogButtonBox::Ok)->setEnabled(!text.trimmed().isEmpty());
        }
    });
    dialog->show();
    if (auto *box = dialog->findChild<QDialogButtonBox *>()) {
        box->button(QDialogButtonBox::Ok)->setEnabled(!current.trimmed().isEmpty());
    }
    if (dialog->exec() != QDialog::Accepted || !dialog || dialog->textValue().trimmed().isEmpty()) {
        return std::nullopt;
    }
    return dialog->textValue().trimmed();
}
}

RibbonCustomizationDialog::RibbonCustomizationDialog(KXmlGuiWindow &window)
    : QDialog(&window)
    , m_window(window)
    , m_storage(std::make_unique<QWidget>())
    , m_builder(std::make_unique<DraftBuilder>(m_storage.get()))
    , m_factory(std::make_unique<KXMLGUIFactory>(m_builder.get()))
    , m_client(std::make_unique<DraftClient>(window))
    , m_layout(new QVBoxLayout(this))
{
    setObjectName(u"ribbonCustomization"_s);
    setWindowTitle(i18nc("@title:window", "Configure Toolbars"));
    setAttribute(Qt::WA_DeleteOnClose);
    m_storage->hide();
    // Destroy the draft while the window's shared QAction objects still exist.
    connect(&window, &QObject::destroyed, this, [this] { delete this; });

    auto defaults = m_client->domDocument();
    auto current = window.domDocument().cloneNode(true).toDocument();
    hideDeferredContextToolbars(defaults);
    hideDeferredContextToolbars(current);
    // This is a complete merged document, just like the native toolbar editor saves.
    const auto menus = current.elementsByTagName(u"Menu"_s);
    for (int i = 0; i < menus.size(); ++i) {
        menus.at(i).toElement().setAttribute(u"noMerge"_s, u"1"_s);
    }
    if (!m_directory.isValid()
        || !writeDocument(m_directory.filePath(u"defaults.rc"_s), defaults)
        || !writeDocument(m_directory.filePath(u"working.rc"_s), current)) {
        KMessageBox::error(this, i18nc("ribbon customization error", "Could not prepare the Ribbon customization."));
        return;
    }
    m_client->replaceXMLFile(m_directory.filePath(u"defaults.rc"_s), m_directory.filePath(u"working.rc"_s));
    m_factory->addClient(m_client.get());

    auto *add = new QPushButton(i18nc("@action:button ribbon tab", "Add Tab…"), this);
    add->setObjectName(u"ribbonAddTab"_s);
    add->setIcon(QIcon::fromTheme(u"list-add"_s));
    add->setAutoDefault(false);
    m_rename = new QPushButton(i18nc("@action:button ribbon tab", "Rename Tab…"), this);
    m_rename->setObjectName(u"ribbonRenameTab"_s);
    m_rename->setIcon(QIcon::fromTheme(u"edit-rename"_s));
    m_rename->setAutoDefault(false);
    m_delete = new QPushButton(i18nc("@action:button ribbon tab", "Delete Tab"), this);
    m_delete->setObjectName(u"ribbonDeleteTab"_s);
    m_delete->setIcon(QIcon::fromTheme(u"list-remove"_s));
    m_delete->setAutoDefault(false);
    auto *row = new QHBoxLayout;
    row->addStretch();
    row->addWidget(add);
    row->addWidget(m_rename);
    row->addWidget(m_delete);
    m_layout->addLayout(row);
    connect(add, &QPushButton::clicked, this, &RibbonCustomizationDialog::addTab);
    connect(m_rename, &QPushButton::clicked, this, &RibbonCustomizationDialog::renameTab);
    connect(m_delete, &QPushButton::clicked, this, &RibbonCustomizationDialog::deleteTab);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::RestoreDefaults | QDialogButtonBox::Ok
                                        | QDialogButtonBox::Apply | QDialogButtonBox::Cancel, this);
    buttons->setObjectName(u"ribbonCustomizationButtons"_s);
    m_layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (apply()) {
            accept();
        }
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, this, [this] { apply(); });
    connect(buttons->button(QDialogButtonBox::RestoreDefaults), &QPushButton::clicked, this, &RibbonCustomizationDialog::restoreDefaults);
    rebuildEditor();
}

RibbonCustomizationDialog::~RibbonCustomizationDialog()
{
    delete m_editor;
    m_editor = nullptr;
    m_factory->removeClient(m_client.get());
}

void RibbonCustomizationDialog::rebuildEditor(const QString &selectedToolbar)
{
    delete m_editor;
    m_editor = new KEditToolBar(m_factory.get(), this);
    m_editor->setWindowFlags(Qt::Widget);
    m_editor->setDefaultToolBar(selectedToolbar);
    m_editor->installEventFilter(this);
    if (auto *chooser = m_editor->findChild<QComboBox *>()) {
        connect(chooser, &QComboBox::currentIndexChanged, this, &RibbonCustomizationDialog::updateTabButtons);
    }
    // Keep KDE's action lists, filtering, ordering, icon and label editors.
    // The outer dialog owns Apply/Cancel so creating a tab remains transactional.
    auto *nativeButtons = m_editor->findChild<QDialogButtonBox *>();
    nativeButtons->hide();
    m_layout->insertWidget(1, m_editor);
    m_editor->show();
    updateTabButtons();
}

void RibbonCustomizationDialog::reloadDraft(const QString &selectedToolbar)
{
    delete m_editor;
    m_editor = nullptr;
    m_factory->removeClient(m_client.get());
    m_client->setXMLGUIBuildDocument(QDomDocument());
    m_client->reloadXML();
    m_factory->addClient(m_client.get());
    rebuildEditor(selectedToolbar);
}

QString RibbonCustomizationDialog::selectedToolbarName() const
{
    const auto *chooser = m_editor ? m_editor->findChild<QComboBox *>() : nullptr;
    if (!chooser || chooser->currentIndex() < 0) {
        return {};
    }
    return editableToolbars(m_client->domDocument().documentElement()).value(chooser->currentIndex()).attribute(u"name"_s);
}

void RibbonCustomizationDialog::updateTabButtons()
{
    const bool custom = selectedToolbarName().startsWith(u"ribbonCustom_");
    m_rename->setEnabled(custom);
    m_delete->setEnabled(custom);
}

bool RibbonCustomizationDialog::eventFilter(QObject *watched, QEvent *event)
{
    // The embedded KDE dialog delegates dialog keys to the outer transaction.
    if (watched == m_editor && event->type() == QEvent::KeyPress) {
        const auto key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Escape) {
            reject();
            return true;
        }
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            if (apply()) {
                accept();
            }
            return true;
        }
    }
    return QDialog::eventFilter(watched, event);
}

void RibbonCustomizationDialog::saveDraft()
{
    auto *buttons = m_editor->findChild<QDialogButtonBox *>();
    auto *apply = buttons->button(QDialogButtonBox::Apply);
    // KDE also accepts Apply with no edits; this only rebuilds the draft factory.
    apply->setEnabled(true);
    apply->click();
}

void RibbonCustomizationDialog::addTab()
{
    const auto name = promptTabName(*this, false);
    if (!name) {
        return;
    }
    saveDraft();
    auto document = readDocument(m_directory.filePath(u"working.rc"_s));
    const auto id = u"ribbonCustom_"_s + QUuid::createUuid().toString(QUuid::Id128);
    auto toolbar = document.createElement(u"ToolBar"_s);
    toolbar.setAttribute(u"name"_s, id);
    toolbar.setAttribute(u"noMerge"_s, u"1"_s);
    toolbar.setAttribute(u"ribbonTitle"_s, *name);
    auto title = document.createElement(u"text"_s);
    title.appendChild(document.createTextNode(i18nc("ribbon custom toolbar name", "Ribbon – %1", *name)));
    toolbar.appendChild(title);
    document.documentElement().appendChild(toolbar);
    if (!writeDocument(m_directory.filePath(u"working.rc"_s), document)) {
        KMessageBox::error(this, i18nc("ribbon customization error", "Could not add the Ribbon tab."));
        return;
    }
    reloadDraft(id);
}

void RibbonCustomizationDialog::renameTab()
{
    const auto id = selectedToolbarName();
    if (!id.startsWith(u"ribbonCustom_")) {
        return;
    }
    const auto toolbar = findToolbar(m_client->domDocument(), id);
    const auto prefix = i18nc("ribbon custom toolbar name", "Ribbon – %1", QString());
    const auto label = toolbar.firstChildElement(u"text"_s).text();
    const auto current = toolbar.attribute(u"ribbonTitle"_s, label.startsWith(prefix) ? label.mid(prefix.size()) : label);
    const auto name = promptTabName(*this, true, current);
    if (!name) {
        return;
    }
    saveDraft();
    auto document = readDocument(m_directory.filePath(u"working.rc"_s));
    auto renamed = findToolbar(document, id);
    if (renamed.isNull()) {
        return;
    }
    renamed.setAttribute(u"ribbonTitle"_s, *name);
    auto title = renamed.firstChildElement(u"text"_s);
    if (title.isNull()) {
        title = document.createElement(u"text"_s);
        renamed.insertBefore(title, renamed.firstChild());
    }
    while (!title.firstChild().isNull()) {
        title.removeChild(title.firstChild());
    }
    title.appendChild(document.createTextNode(i18nc("ribbon custom toolbar name", "Ribbon – %1", *name)));
    if (!writeDocument(m_directory.filePath(u"working.rc"_s), document)) {
        KMessageBox::error(this, i18nc("ribbon customization error", "Could not rename the Ribbon tab."));
        return;
    }
    reloadDraft(id);
}

void RibbonCustomizationDialog::deleteTab()
{
    const auto id = selectedToolbarName();
    if (!id.startsWith(u"ribbonCustom_")) {
        return;
    }
    saveDraft();
    auto document = readDocument(m_directory.filePath(u"working.rc"_s));
    auto toolbar = findToolbar(document, id);
    if (toolbar.isNull()) {
        return;
    }
    const auto previous = toolbar.previousSiblingElement(u"ToolBar"_s);
    const auto next = previous.isNull() ? toolbar.nextSiblingElement(u"ToolBar"_s) : previous;
    const auto selected = next.attribute(u"name"_s, u"ribbonView"_s);
    toolbar.parentNode().removeChild(toolbar);
    if (!writeDocument(m_directory.filePath(u"working.rc"_s), document)) {
        KMessageBox::error(this, i18nc("ribbon customization error", "Could not delete the Ribbon tab."));
        return;
    }
    reloadDraft(selected);
}

bool RibbonCustomizationDialog::apply()
{
    if (!m_editor) {
        return false;
    }
    saveDraft();
    auto document = readDocument(m_directory.filePath(u"working.rc"_s));
    const auto menus = document.elementsByTagName(u"Menu"_s);
    for (int i = 0; i < menus.size(); ++i) {
        menus.at(i).toElement().setAttribute(u"noMerge"_s, u"1"_s);
    }
    if (document.documentElement().isNull() || !KXMLGUIFactory::saveConfigFile(document, m_window.localXMLFile())) {
        KMessageBox::error(this, i18nc("ribbon customization error", "Could not save the Ribbon customization."));
        return false;
    }
    Q_EMIT applied();
    return true;
}

void RibbonCustomizationDialog::restoreDefaults()
{
    if (KMessageBox::warningContinueCancel(this,
            i18nc("ribbon reset confirmation", "Reset all Ribbon tabs and tools? The changes take effect when you click Apply or OK."),
            i18nc("@title:window", "Reset Ribbon")) != KMessageBox::Continue) {
        return;
    }
    const auto defaults = readDocument(m_directory.filePath(u"defaults.rc"_s));
    if (!writeDocument(m_directory.filePath(u"working.rc"_s), defaults)) {
        KMessageBox::error(this, i18nc("ribbon customization error", "Could not reset the Ribbon customization."));
        return;
    }
    reloadDraft();
}
