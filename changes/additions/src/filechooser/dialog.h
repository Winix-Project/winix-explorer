// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "types.h"
#include "winixexplorermainwindow.h"
#include <QDialog>
#include <QPointer>
#include <QUrl>
#include <QVariantMap>

class WinixExplorerView;
class QLineEdit;
class QComboBox;
class QLabel;
class QDialogButtonBox;

namespace WinixChooser
{
class Dialog final : public WinixExplorerMainWindow
{
    Q_OBJECT
public:
    enum Operation { Open, Save, SaveMany };
    Dialog(Operation operation, const QString &title, const QVariantMap &options);
    QVariantMap results() const { return m_results; }
    int result() const { return m_result; }
    void accept();
    void reject();
    bool navigate(const QUrl &url);
Q_SIGNALS:
    void finished(int result);
protected:
    void closeEvent(QCloseEvent *event) override;
private:
    void finish(int result);
    void syncActiveView();
    void applyFilter();
    void showError(const QString &text);
    QUrl typedUrl(const QString &name) const;
    Operation m_operation;
    bool m_directory;
    bool m_multiple;
    QPointer<WinixExplorerView> m_view;
    QLineEdit *m_name;
    QComboBox *m_filter;
    QLabel *m_error;
    QDialogButtonBox *m_buttons;
    Filters m_filters;
    QList<QPair<QString, QWidget *>> m_choices;
    QStringList m_saveNames;
    QVariantMap m_results;
    int m_result = QDialog::Rejected;
    bool m_finished = false;
};
}
