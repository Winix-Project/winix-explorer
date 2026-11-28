// SPDX-License-Identifier: GPL-2.0-or-later
#include "dialog.h"
#include "winixexplorerviewcontainer.h"
#include <QCloseEvent>
#include <QDockWidget>
#include "views/winixexplorerview.h"
#include "kitemviews/kitemlistcontroller.h"

#include <KLocalizedString>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeDatabase>
#include <QFile>
#include <QSet>
#include <QRegularExpression>
#include <QPushButton>
#include <QShortcut>
#include <QVBoxLayout>

namespace WinixChooser
{
void registerTypes()
{
    qDBusRegisterMetaType<Pattern>(); qDBusRegisterMetaType<Patterns>();
    qDBusRegisterMetaType<Filter>(); qDBusRegisterMetaType<Filters>();
    qDBusRegisterMetaType<ChoiceValue>(); qDBusRegisterMetaType<ChoiceValues>();
    qDBusRegisterMetaType<Choice>(); qDBusRegisterMetaType<Choices>();
    qDBusRegisterMetaType<QList<QByteArray>>();
}
static QString decodePath(QByteArray value)
{
    while (value.endsWith('\0')) value.chop(1);
    return QFile::decodeName(value);
}

Dialog::Dialog(Operation operation, const QString &title, const QVariantMap &options)
    : WinixExplorerMainWindow(WindowMode::FileChooser), m_operation(operation), m_directory(operation == SaveMany || options.value(QStringLiteral("directory")).toBool()),
      m_multiple(operation == Open && options.value(QStringLiteral("multiple")).toBool())
{
    setObjectName(QStringLiteral("WinixFileChooser"));
    setAttribute(Qt::WA_DeleteOnClose, false);
    setWindowFlags((windowFlags() & ~Qt::WindowType_Mask) | Qt::Dialog);
    setWindowIcon(QIcon::fromTheme(QStringLiteral("org.winix.Explorer")));
    const QString requestTitle = title.isEmpty() ? i18n("Choose a file") : title.left(4096);
    connect(this, &QWidget::windowTitleChanged, this, [this, requestTitle] {
        if (windowTitle() != requestTitle) setWindowTitle(requestTitle);
    });
    resize(1280, 850);
    // The main window owns the actual Ribbon, navigation/search and preview docks.
    // Only the caller's selection form is added here.
    auto *footer = new QDockWidget(this);
    footer->setObjectName(QStringLiteral("fileChooserFooter"));
    footer->setFeatures(QDockWidget::NoDockWidgetFeatures);
    footer->setAllowedAreas(Qt::BottomDockWidgetArea);
    footer->setTitleBarWidget(new QWidget(footer));
    auto *formWidget = new QWidget(footer);
    auto *layout = new QVBoxLayout(formWidget);
    layout->setContentsMargins(12, 8, 12, 8);
    footer->setWidget(formWidget);
    addDockWidget(Qt::BottomDockWidgetArea, footer);
    setCorner(Qt::BottomLeftCorner, Qt::BottomDockWidgetArea);
    setCorner(Qt::BottomRightCorner, Qt::BottomDockWidgetArea);
    footer->toggleViewAction()->setEnabled(false);
    m_error = new QLabel(this);
    m_error->setObjectName(QStringLiteral("chooserError"));
    m_error->setTextFormat(Qt::PlainText);
    m_error->setWordWrap(true);
    m_error->hide();
    layout->addWidget(m_error);
    auto *form = new QFormLayout;
    m_name = new QLineEdit(this);
    m_name->setObjectName(QStringLiteral("chooserFileName"));
    m_name->setMaxLength(32768);
    form->addRow(m_directory ? i18n("Folder:") : i18n("File name:"), m_name);
    m_filter = new QComboBox(this);
    m_filter->setObjectName(QStringLiteral("chooserFileType"));
    m_filters = qdbus_cast<Filters>(options.value(QStringLiteral("filters")));
    const auto current = qdbus_cast<Filter>(options.value(QStringLiteral("current_filter")));
    for (const auto &filter : std::as_const(m_filters)) m_filter->addItem(filter.name);
    if (m_filters.isEmpty()) m_filter->addItem(i18n("All files"));
    for (int i = 0; i < m_filters.size(); ++i) {
        if (m_filters.at(i).name == current.name) m_filter->setCurrentIndex(i);
    }
    auto *typeRow = new QHBoxLayout;
    typeRow->addWidget(m_filter);
    typeRow->addStretch();
    form->addRow(i18n("File type:"), typeRow);
    m_filter->setEnabled(!m_directory && !m_filters.isEmpty());
    const auto choices = qdbus_cast<Choices>(options.value(QStringLiteral("choices")));
    for (const auto &choice : choices) {
        QWidget *widget;
        if (choice.values.isEmpty()) {
            auto *check = new QCheckBox(this);
            check->setChecked(choice.selected == QLatin1String("true"));
            widget = check;
        } else {
            auto *combo = new QComboBox(this);
            for (const auto &value : choice.values) {
                combo->addItem(value.label, value.id);
                if (value.id == choice.selected) combo->setCurrentIndex(combo->count() - 1);
            }
            widget = combo;
        }
        widget->setObjectName(QStringLiteral("chooserChoice_") + choice.id);
        m_choices.append({choice.id, widget});
        auto *label = new QLabel(choice.label, this);
        label->setTextFormat(Qt::PlainText);
        label->setBuddy(widget);
        form->addRow(label, widget);
    }
    layout->addLayout(form);
    m_buttons = new QDialogButtonBox(QDialogButtonBox::Cancel | (operation == Open ? QDialogButtonBox::Open : QDialogButtonBox::Save), this);
    m_buttons->setObjectName(QStringLiteral("chooserButtons"));
    const QString acceptLabel = options.value(QStringLiteral("accept_label")).toString();
    if (!acceptLabel.isEmpty()) m_buttons->button(operation == Open ? QDialogButtonBox::Open : QDialogButtonBox::Save)->setText(acceptLabel);
    typeRow->addWidget(m_buttons);
    connect(m_buttons, &QDialogButtonBox::accepted, this, &Dialog::accept);
    connect(m_buttons, &QDialogButtonBox::rejected, this, &Dialog::reject);
    connect(this, &WinixExplorerMainWindow::urlChanged, this, [this] {
        syncActiveView();
        if (m_operation == Open) m_name->clear();
    });
    connect(this, &WinixExplorerMainWindow::selectionChanged, this, [this](const KFileItemList &items) {
        if (items.size() == 1 && (!items.first().isDir() || m_directory)) {
            const auto &item = items.first();
            m_name->setText(!m_view->url().isLocalFile() && item.url().isLocalFile() ? item.url().toLocalFile() : item.name());
        } else if (items.size() > 1 && m_multiple) m_name->clear();
    });
    connect(this, &WinixExplorerMainWindow::fileSelectionRequested, this, [this](const KFileItemList &items) {
        if (m_directory || items.isEmpty()) return;
        for (const auto &item : items) {
            if (!item.url().isLocalFile()) { showError(i18n("Choose local files or files on a mounted network location.")); return; }
        }
        if (items.size() == 1) m_name->setText(items.first().url().toLocalFile());
        else if (m_multiple) m_name->clear();
        else return;
        accept();
    });
    connect(m_name, &QLineEdit::returnPressed, this, &Dialog::accept);
    connect(m_filter, &QComboBox::currentIndexChanged, this, &Dialog::applyFilter);
    connect(new QShortcut(QKeySequence(Qt::Key_Escape), this), &QShortcut::activated, this, &Dialog::reject);
    openDirectories({QUrl::fromLocalFile(QDir::homePath())}, false);
    syncActiveView();
    QString start = decodePath(options.value(QStringLiteral("current_folder")).toByteArray());
    const QString file = decodePath(options.value(QStringLiteral("current_file")).toByteArray());
    if (!file.isEmpty()) start = QFileInfo(file).absolutePath();
    if (!start.isEmpty()) navigate(QUrl::fromLocalFile(start));
    if (!file.isEmpty()) m_name->setText(QFileInfo(file).fileName());
    if (operation != Open && options.contains(QStringLiteral("current_name"))) m_name->setText(options.value(QStringLiteral("current_name")).toString());
    const auto files = options.value(QStringLiteral("files"));
    if (files.canConvert<QList<QByteArray>>()) {
        for (const auto &name : files.value<QList<QByteArray>>()) m_saveNames.append(decodePath(name));
    } else if (files.metaType() == QMetaType::fromType<QDBusArgument>()) {
        const auto names = qdbus_cast<QList<QByteArray>>(files);
        for (const auto &name : names) m_saveNames.append(decodePath(name));
    }
    if (operation == SaveMany) { m_directory = true; m_name->setText(QString()); m_name->setPlaceholderText(i18n("Choose the destination folder")); }
    applyFilter();
    setWindowTitle(requestTitle);
}

void Dialog::syncActiveView()
{
    m_view = activeViewContainer()->view();
    m_view->setObjectName(QStringLiteral("chooserView"));
    if (auto *controller = m_view->findChild<KItemListController *>()) {
        controller->setSelectionBehavior(m_multiple ? KItemListController::MultiSelection : KItemListController::SingleSelection);
    }
    applyFilter();
}

void Dialog::finish(int result)
{
    if (m_finished) return;
    m_finished = true;
    m_result = result;
    hide();
    Q_EMIT finished(result);
}

void Dialog::reject() { finish(QDialog::Rejected); }
void Dialog::closeEvent(QCloseEvent *event) { event->accept(); reject(); }

void Dialog::showError(const QString &text) { m_error->setText(text); m_error->show(); }
bool Dialog::navigate(const QUrl &url)
{
    if (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isDir()) {
        showError(i18n("Choose a local folder or a mounted network location."));
        return false;
    }
    m_error->hide();
    if (m_view->url() != url) m_view->setUrl(url);
    return true;
}
void Dialog::applyFilter()
{
    if (!m_view) return;
    QList<QRegularExpression> globs;
    QStringList mimes;
    const int index = m_filter->currentIndex();
    if (!m_directory && index >= 0 && index < m_filters.size()) {
        for (const auto &pattern : m_filters.at(index).patterns) {
            if (pattern.type == 0) globs.append(QRegularExpression(QRegularExpression::wildcardToRegularExpression(pattern.value), QRegularExpression::CaseInsensitiveOption));
            else if (pattern.type == 1) mimes.append(pattern.value);
        }
    }
    const bool directoryOnly = m_directory;
    m_view->setItemFilter([globs, mimes, directoryOnly](const KFileItem &item) {
        if (item.isDir()) return true;
        if (directoryOnly) return false;
        if (globs.isEmpty() && mimes.isEmpty()) return true;
        for (const auto &glob : globs) if (glob.match(item.name()).hasMatch()) return true;
        if (!mimes.isEmpty()) {
            const auto type = QMimeDatabase().mimeTypeForName(item.mimetype());
            for (const auto &mime : mimes) {
                if (mime == QLatin1String("*/*")) return true;
                if (mime.endsWith(QLatin1String("/*")) ? type.name().startsWith(mime.chopped(1)) : type.inherits(mime)) return true;
            }
        }
        return false;
    });
}
QUrl Dialog::typedUrl(const QString &name) const
{
    if (name.contains(QStringLiteral("://"))) return QUrl(name);
    if (name == QLatin1String("~")) return QUrl::fromLocalFile(QDir::homePath());
    if (name.startsWith(QLatin1String("~/"))) return QUrl::fromLocalFile(QDir::homePath() + name.mid(1));
    if (!QDir::isAbsolutePath(name) && !m_view->url().isLocalFile()) return {};
    return QUrl::fromLocalFile(QDir(m_view->url().toLocalFile()).absoluteFilePath(name));
}
void Dialog::accept()
{
    if (m_finished || !m_view) return;
    QList<QUrl> urls;
    const QString name = m_name->text();
    if (m_operation == SaveMany) {
        const QUrl folder = name.isEmpty() ? m_view->url() : typedUrl(name);
        if (!folder.isLocalFile() || !QFileInfo(folder.toLocalFile()).isDir()) { showError(i18n("Choose an existing destination folder.")); return; }
        QSet<QString> used;
        for (const QString &file : std::as_const(m_saveNames)) {
            if (file.isEmpty() || file != QFileInfo(file).fileName() || file == QLatin1String(".") || file == QLatin1String("..")) { showError(i18n("The application supplied an invalid file name.")); return; }
            QString candidate = file;
            for (int suffix = 1; used.contains(candidate) || QFileInfo::exists(QDir(folder.toLocalFile()).filePath(candidate)); ++suffix) {
                candidate = QFileInfo(file).completeBaseName() + QStringLiteral(" (%1)").arg(suffix);
                if (!QFileInfo(file).suffix().isEmpty()) candidate += QLatin1Char('.') + QFileInfo(file).suffix();
            }
            used.insert(candidate); urls.append(QUrl::fromLocalFile(QDir(folder.toLocalFile()).filePath(candidate)));
        }
    } else if (m_multiple && m_operation == Open && m_view->selectedItemsCount() > 1 && name.isEmpty()) {
        for (const auto &item : m_view->selectedItems()) urls.append(item.url());
    } else if (!name.isEmpty()) urls.append(typedUrl(name));
    else if (m_directory) urls.append(m_view->url());
    else { showError(i18n("Choose a file or enter a file name.")); return; }
    if (urls.isEmpty() || urls.size() > 4096) { showError(i18n("The file selection is empty or too large.")); return; }
    for (QUrl &url : urls) {
        if (!url.isLocalFile() || url.toLocalFile().contains(QChar::Null)) { showError(i18n("Choose local files or files on a mounted network location.")); return; }
        if (m_operation == Save && !QFileInfo(url.toLocalFile()).isDir() && QFileInfo(url.toLocalFile()).suffix().isEmpty() && !url.fileName().startsWith(QLatin1Char('.')) && !url.fileName().endsWith(QLatin1Char('.'))) {
            const int filterIndex = m_filter->currentIndex();
            QString suffix;
            if (filterIndex >= 0 && filterIndex < m_filters.size()) {
                for (const auto &pattern : m_filters.at(filterIndex).patterns) {
                    if (pattern.type == 0) {
                        static const QRegularExpression extension(QStringLiteral("^\\*\\.([A-Za-z0-9][A-Za-z0-9._+-]*)$"));
                        const auto match = extension.match(pattern.value);
                        if (match.hasMatch()) suffix = match.captured(1);
                    } else suffix = QMimeDatabase().mimeTypeForName(pattern.value).preferredSuffix();
                    if (!suffix.isEmpty()) break;
                }
            }
            if (!suffix.isEmpty()) url = QUrl::fromLocalFile(url.toLocalFile() + QLatin1Char('.') + suffix);
        }
        QFileInfo info(url.toLocalFile());
        if (m_operation == Open) {
            if (!info.exists() || (m_directory ? !info.isDir() : !info.isFile())) {
                if (!m_directory && info.isDir() && urls.size() == 1) { navigate(url); m_name->clear(); return; }
                showError(m_directory ? i18n("Choose an existing folder.") : i18n("Choose an existing regular file.")); return;
            }
            if (!info.isReadable()) { showError(i18n("The selected item is not readable.")); return; }
        } else {
            if (info.isDir()) { navigate(url); m_name->clear(); return; }
            if ((info.exists() && !info.isFile()) || (!info.exists() && info.isSymLink())) { showError(i18n("Choose a regular file name.")); return; }
            if (!QFileInfo(info.absolutePath()).isDir() || !QFileInfo(info.absolutePath()).isWritable() || (info.exists() && !info.isWritable())) { showError(i18n("The destination is not writable.")); return; }
            if (info.exists()) {
                QMessageBox question(QMessageBox::Question, i18n("Replace file?"), i18n("A file named “%1” already exists. Replace it?", info.fileName()), QMessageBox::Yes | QMessageBox::No, this);
                question.setTextFormat(Qt::PlainText);
                question.setDefaultButton(QMessageBox::No);
                if (question.exec() != QMessageBox::Yes) return;
            }
        }
    }
    QStringList strings;
    for (const auto &url : urls) strings.append(url.toString(QUrl::FullyEncoded));
    m_results = {{QStringLiteral("uris"), strings}};
    const int index = m_filter->currentIndex();
    if (index >= 0 && index < m_filters.size()) m_results.insert(QStringLiteral("current_filter"), QVariant::fromValue(m_filters.at(index)));
    SelectedChoices selected;
    for (const auto &[id, widget] : std::as_const(m_choices)) {
        const QString value = qobject_cast<QCheckBox *>(widget) ? (static_cast<QCheckBox *>(widget)->isChecked() ? QStringLiteral("true") : QStringLiteral("false")) : static_cast<QComboBox *>(widget)->currentData().toString();
        selected.append({id, value});
    }
    if (!selected.isEmpty()) m_results.insert(QStringLiteral("choices"), QVariant::fromValue(selected));
    finish(QDialog::Accepted);
}
}

#include "moc_dialog.cpp"
