// SPDX-License-Identifier: GPL-2.0-or-later
#include "samefolderpaste.h"

#include <KIO/CopyJob>
#include <KIO/JobUiDelegate>
#include <KIO/WidgetsAskUserActionHandler>

#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QTimer>

#include <limits>
#include <utility>

namespace
{
// GUI-thread jobs can reach the same candidate before either worker creates it.
// Keep their names distinct until each job's delegate is destroyed.
QSet<QUrl> activeDestinations;

QUrl normalized(const QUrl &url)
{
    return url.adjusted(QUrl::NormalizePathSegments | QUrl::StripTrailingSlash);
}

QUrl directoryIdentity(const QUrl &url)
{
    if (url.isLocalFile()) {
        // Resolve directory aliases, without dereferencing the item being copied.
        const QString path = QFileInfo(url.toLocalFile()).canonicalFilePath();
        if (!path.isEmpty()) {
            return normalized(QUrl::fromLocalFile(path));
        }
    }
    return normalized(url);
}

class PasteConflictHandler final : public KIO::WidgetsAskUserActionHandler
{
public:
    PasteConflictHandler(QSet<QUrl> sources, QUrl directory)
        : m_sources(std::move(sources))
        , m_directory(std::move(directory))
    {
    }

    ~PasteConflictHandler() override
    {
        for (const auto &destination : std::as_const(m_reservations)) {
            activeDestinations.remove(destination);
        }
    }

    void askUserRename(KJob *job, const QString &title, const QUrl &src, const QUrl &dest,
                       KIO::RenameDialog_Options options, KIO::filesize_t sizeSrc, KIO::filesize_t sizeDest,
                       const QDateTime &ctimeSrc, const QDateTime &ctimeDest,
                       const QDateTime &mtimeSrc, const QDateTime &mtimeDest) override
    {
        const QUrl source = normalized(src);
        if (!m_sources.contains(source) || directoryIdentity(dest.adjusted(QUrl::RemoveFilename)) != m_directory) {
            KIO::WidgetsAskUserActionHandler::askUserRename(job, title, src, dest, options, sizeSrc, sizeDest,
                                                           ctimeSrc, ctimeDest, mtimeSrc, mtimeDest);
            return;
        }

        auto state = m_names.find(source);
        if (state == m_names.end()) {
            NamingState initial;
            initial.stem = src.fileName();
            if (!options.testFlag(KIO::RenameDialog_SourceIsDirectory)) {
                // Windows Shell preserves the last extension, including dot-only basenames.
                const qsizetype dot = initial.stem.lastIndexOf(QLatin1Char('.'));
                if (dot >= 0) {
                    initial.extension = initial.stem.mid(dot);
                    initial.stem.truncate(dot);
                }
            }
            initial.stem += QStringLiteral(" - Copy");
            state = m_names.insert(source, initial);
        }

        QUrl renamed;
        QUrl reservation;
        do {
            QString stem = state->stem;
            const quint64 attempt = state->attempt++;
            if (attempt > 0) {
                // Shell increments the first existing parenthesized number, even when
                // it occurs before " - Copy". Otherwise numbering begins with (2).
                static const QRegularExpression number(QStringLiteral("\\(([0-9]+)\\)"));
                const auto match = number.match(stem);
                bool ok = false;
                const quint64 previous = match.captured(1).toULongLong(&ok);
                if (ok && previous <= std::numeric_limits<quint64>::max() - attempt) {
                    stem.replace(match.capturedStart(), match.capturedLength(),
                                 QStringLiteral("(%1)").arg(previous + attempt));
                } else {
                    stem += QStringLiteral(" (%1)").arg(attempt + 1);
                }
            }

            renamed = dest.adjusted(QUrl::RemoveFilename);
            renamed.setPath(renamed.path() + stem + state->extension);
            reservation = m_directory;
            QString path = reservation.path();
            if (!path.endsWith(QLatin1Char('/'))) path += QLatin1Char('/');
            reservation.setPath(path + stem + state->extension);
        } while (activeDestinations.contains(reservation) || locallyOccupied(renamed));

        activeDestinations.insert(reservation);
        m_reservations.insert(reservation);
        // Return one rename at a time. KIO checks the destination without overwrite
        // and asks again on collision, including concurrent pastes and remote URLs.
        QTimer::singleShot(0, this, [this, job, renamed] {
            Q_EMIT askUserRenameResult(KIO::Result_Rename, renamed, job);
        });
    }

private:
    static bool locallyOccupied(const QUrl &url)
    {
        if (!url.isLocalFile()) return false;
        const QFileInfo item(url.toLocalFile());
        return item.exists() || item.isSymLink();
    }
    struct NamingState {
        QString stem;
        QString extension;
        quint64 attempt = 0;
    };
    QSet<QUrl> m_sources;
    QUrl m_directory;
    QHash<QUrl, NamingState> m_names;
    QSet<QUrl> m_reservations;
};

class PasteUiDelegate final : public KIO::JobUiDelegate
{
public:
    PasteUiDelegate(KJobUiDelegate::Flags flags, QWidget *window, PasteConflictHandler *handler)
        : KIO::JobUiDelegate(flags, window, {handler})
    {
    }
};
}

void ExplorerExperience::configureSameFolderPaste(KIO::CopyJob &job, QWidget *window)
{
    if (job.operationMode() != KIO::CopyJob::Copy) {
        return;
    }
    const QUrl directory = directoryIdentity(job.destUrl());
    QSet<QUrl> sources;
    const auto urls = job.srcUrls();
    for (const auto &source : urls) {
        if (!source.fileName().isEmpty() && directoryIdentity(source.adjusted(QUrl::RemoveFilename)) == directory) {
            sources.insert(normalized(source));
        }
    }
    if (sources.isEmpty()) {
        return;
    }

    KJobUiDelegate::Flags flags = KJobUiDelegate::AutoHandlingDisabled;
    if (const auto *delegate = job.uiDelegate()) {
        flags.setFlag(KJobUiDelegate::AutoErrorHandlingEnabled, delegate->isAutoErrorHandlingEnabled());
        flags.setFlag(KJobUiDelegate::AutoWarningHandlingEnabled, delegate->isAutoWarningHandlingEnabled());
    }
    job.setUiDelegate(new PasteUiDelegate(flags, window, new PasteConflictHandler(std::move(sources), directory)));
}
