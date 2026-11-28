// SPDX-FileCopyrightText: 1998, 1999 Torben Weis <weis@kde.org>
// SPDX-FileCopyrightText: 1999, 2000 Preston Brown <pbrown@kde.org>
// SPDX-FileCopyrightText: 2000 Simon Hausmann <hausmann@kde.org>
// SPDX-FileCopyrightText: 2000 David Faure <faure@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "checksumspane.h"
#include "checksumcalculation.h"
#include "ui_checksumswidget.h"

#include <KColorScheme>
#include <KFileItem>
#include <KLocalizedString>

#include <QApplication>
#include <QClipboard>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QPromise>
#include <QRegularExpression>
#include <QtConcurrentRun>

#include <array>

namespace
{
class ChecksumsPane final : public QWidget
{
public:
    ChecksumsPane(const QString &path, QWidget *parent)
        : QWidget(parent)
        , m_path(path)
    {
        setObjectName(QStringLiteral("detailsChecksums"));
        m_ui.setupUi(this);
        setLayoutDirection(Qt::LeftToRight);
        for (auto *layout : std::array<QLayout *, 2>{m_ui.verticalLayout, m_ui.formLayout}) {
            auto margins = layout->contentsMargins();
            margins.setLeft(0);
            layout->setContentsMargins(margins);
        }
        m_ui.formLayout->setFormAlignment(Qt::AlignLeft | Qt::AlignTop | Qt::AlignAbsolute);
        m_ui.formLayout->setLabelAlignment(Qt::AlignLeft | Qt::AlignAbsolute);
        m_ui.formLayout->setHorizontalSpacing(qMax(0, m_ui.formLayout->horizontalSpacing()) + 4);
        setWhatsThis(m_ui.label->text());
        m_ui.label->hide();
        m_ui.kseparator->hide();
        m_ui.feedbackLabel->setWordWrap(true);

        m_rows = {{
            {QCryptographicHash::Md5, m_ui.md5Label, m_ui.md5Button, m_ui.md5CopyButton, m_ui.horizontalLayout_1, m_ui.horizontalSpacerMd5},
            {QCryptographicHash::Sha1, m_ui.sha1Label, m_ui.sha1Button, m_ui.sha1CopyButton, m_ui.horizontalLayout_2, m_ui.horizontalSpacerSha1},
            {QCryptographicHash::Sha256, m_ui.sha256Label, m_ui.sha256Button, m_ui.sha256CopyButton, m_ui.horizontalLayout_3, m_ui.horizontalSpacerSha256},
            {QCryptographicHash::Sha512, m_ui.sha512Label, m_ui.sha512Button, m_ui.sha512CopyButton, m_ui.horizontalLayout_4, m_ui.horizontalSpacerSha512},
        }};

        for (auto &row : m_rows) {
            row.result = new QLineEdit(this);
            row.result->setObjectName(row.calculate->objectName() + QStringLiteral("Result"));
            row.result->setAccessibleName(row.label->text());
            row.result->setReadOnly(true);
            row.result->setFocusPolicy(Qt::NoFocus);
            row.layout->insertWidget(0, row.result, 1);

            resetRow(row);
            connect(row.calculate, &QPushButton::clicked, this, [this, &row] {
                showResult(row, i18nc("@info:progress", "Calculating…"));
                requestChecksum(row);
            });
            connect(row.copy, &QPushButton::clicked, this, [&row] {
                QApplication::clipboard()->setText(QString::fromLatin1(row.digest));
            });
        }

        connect(m_ui.lineEdit, &QLineEdit::textChanged, this, &ChecksumsPane::verifyExpected);
        connect(m_ui.pasteButton, &QPushButton::clicked, this, [this] {
            m_ui.lineEdit->setText(QApplication::clipboard()->text());
        });
        connect(&m_fileWatcher, &QFileSystemWatcher::fileChanged, this, [this] {
            for (auto &row : m_rows) {
                resetRow(row);
            }
            if (m_fileWatcher.files().isEmpty() && QFileInfo::exists(m_path)) {
                m_fileWatcher.addPath(m_path);
            }
            setFeedback({});
        });
        m_fileWatcher.addPath(m_path);
        setFeedback({});
    }

    ~ChecksumsPane() override
    {
        for (auto &row : m_rows) {
            cancelChecksum(row);
        }
    }

private:
    struct Row {
        QCryptographicHash::Algorithm algorithm;
        QLabel *label;
        QPushButton *calculate;
        QPushButton *copy;
        QHBoxLayout *layout;
        QSpacerItem *spacer;
        QLineEdit *result = nullptr;
        QFutureWatcher<QByteArray> *job = nullptr;
        QByteArray digest{};
    };

    void cancelChecksum(Row &row)
    {
        if (row.job) {
            row.job->disconnect(this);
            row.job->cancel();
            row.job->deleteLater();
            row.job = nullptr;
        }
    }

    void resetRow(Row &row)
    {
        cancelChecksum(row);
        row.digest.clear();
        row.result->clear();
        row.result->hide();
        row.copy->hide();
        row.calculate->show();
        row.spacer->changeSize(40, 20, QSizePolicy::Expanding, QSizePolicy::Minimum);
        row.layout->invalidate();
    }

    void showResult(Row &row, const QString &text)
    {
        row.result->setText(text);
        row.result->setCursorPosition(0);
        row.calculate->hide();
        row.result->show();
        row.copy->setVisible(!row.digest.isEmpty());
        row.spacer->changeSize(0, 0, QSizePolicy::Fixed, QSizePolicy::Fixed);
        row.layout->invalidate();
    }

    QString expectedChecksum() const
    {
        return m_ui.lineEdit->text().trimmed().toLower();
    }

    Row *rowForChecksum(const QString &expected)
    {
        static const QRegularExpression hex(QStringLiteral("^[0-9a-f]+\\z"));
        if (!hex.match(expected).hasMatch()) {
            return nullptr;
        }
        for (auto &row : m_rows) {
            if (expected.size() == 2 * QCryptographicHash::hashLength(row.algorithm)) {
                return &row;
            }
        }
        return nullptr;
    }

    void requestChecksum(Row &row)
    {
        if (row.job) {
            return;
        }

        auto *job = new QFutureWatcher<QByteArray>(this);
        row.job = job;
        connect(job, &QFutureWatcher<QByteArray>::finished, this, [this, &row, job] {
            row.job = nullptr;
            row.digest = job->result();
            job->deleteLater();

            const auto expected = expectedChecksum();
            const bool verifyingThisRow = rowForChecksum(expected) == &row;
            if (row.digest.isEmpty()) {
                resetRow(row);
                if (expected.isEmpty() || verifyingThisRow) {
                    setFeedback(i18n("Could not read the file."), KColorScheme::NegativeBackground);
                }
                return;
            }

            showResult(row, QString::fromLatin1(row.digest));
            if (verifyingThisRow) {
                verifyExpected();
            }
        });
        job->setFuture(QtConcurrent::run(ExplorerExperience::calculateChecksum, m_path, row.algorithm));
    }

    void verifyExpected()
    {
        const auto expected = expectedChecksum();
        if (expected.isEmpty()) {
            setFeedback({});
            return;
        }

        auto *row = rowForChecksum(expected);
        if (!row) {
            setFeedback(i18n("Invalid checksum."),
                        KColorScheme::NegativeBackground,
                        i18nc("@info:tooltip", "The given input is not a valid MD5, SHA1, SHA256 or SHA512 checksum."));
            return;
        }
        if (row->digest.isEmpty()) {
            setFeedback(i18nc("@info:progress computation in the background", "Verifying checksum…"));
            requestChecksum(*row);
            return;
        }

        if (QString::fromLatin1(row->digest) == expected) {
            setFeedback(i18n("Checksums match."),
                        KColorScheme::PositiveBackground,
                        i18nc("@info:tooltip", "The computed checksum and the expected checksum match."));
        } else {
            setFeedback(i18n("<p>Checksums do not match.</p>"
                            "This may be due to a faulty download. Try re-downloading the file.<br/>"
                            "If the verification still fails, contact the source of the file."),
                        KColorScheme::NegativeBackground,
                        i18nc("@info:tooltip", "The computed checksum and the expected checksum differ."));
        }
    }

    void setFeedback(const QString &text, KColorScheme::BackgroundRole background = KColorScheme::NormalBackground, const QString &tooltip = {})
    {
        auto palette = this->palette();
        if (background != KColorScheme::NormalBackground) {
            const KColorScheme scheme(QPalette::Active, KColorScheme::View);
            palette.setColor(QPalette::Base, scheme.background(background).color());
        }
        m_ui.lineEdit->setPalette(palette);
        m_ui.lineEdit->setToolTip(tooltip);
        m_ui.feedbackLabel->setText(text);
        m_ui.feedbackLabel->setVisible(!text.isEmpty());
    }

    Ui::ChecksumsWidget m_ui;
    std::array<Row, 4> m_rows;
    const QString m_path;
    QFileSystemWatcher m_fileWatcher;
};
}

QWidget *ExplorerExperience::createChecksumsPane(const KFileItem &item, QWidget *parent)
{
    if (item.isNull() || !item.isFile() || item.localPath().isEmpty() || !item.isReadable() || item.isDesktopFile() || item.isLink()) {
        return nullptr;
    }

    return new ChecksumsPane(item.localPath(), parent);
}
