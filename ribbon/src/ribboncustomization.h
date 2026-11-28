// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QDialog>
#include <QTemporaryDir>

#include <memory>

class KEditToolBar;
class KXmlGuiWindow;
class KXMLGUIBuilder;
class KXMLGUIClient;
class KXMLGUIFactory;
class QPushButton;
class QVBoxLayout;

class RibbonCustomizationDialog final : public QDialog
{
    Q_OBJECT
public:
    explicit RibbonCustomizationDialog(KXmlGuiWindow &window);
    ~RibbonCustomizationDialog() override;

Q_SIGNALS:
    void applied();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void rebuildEditor(const QString &selectedToolbar = {});
    void reloadDraft(const QString &selectedToolbar = {});
    QString selectedToolbarName() const;
    void updateTabButtons();
    void saveDraft();
    void addTab();
    void renameTab();
    void deleteTab();
    bool apply();
    void restoreDefaults();

    KXmlGuiWindow &m_window;
    QTemporaryDir m_directory;
    std::unique_ptr<QWidget> m_storage;
    std::unique_ptr<KXMLGUIBuilder> m_builder;
    std::unique_ptr<KXMLGUIFactory> m_factory;
    std::unique_ptr<KXMLGUIClient> m_client;
    KEditToolBar *m_editor = nullptr;
    QPushButton *m_rename = nullptr;
    QPushButton *m_delete = nullptr;
    QVBoxLayout *m_layout;
};
