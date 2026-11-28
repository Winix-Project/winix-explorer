// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KDirNotify>
#include <KIO/CopyJob>
#include <KIO/FileUndoManager>
#include <KIO/MkdirJob>
#include <KIO/StatJob>
#include <KIO/StoredTransferJob>

#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QObject>
#include <QSet>

#include <functional>

// KIO owns creation, permissions, protocol access and undo. Each candidate is
// checked asynchronously and creation requests no replacement. Reserve candidates
// across menus while KIO runs, since worker-side existence checks are asynchronous.
class DefaultItemCreation final : public QObject
{
public:
    DefaultItemCreation(const QUrl &directory, const QString &name, const QString &source, QObject *parent)
        : QObject(parent)
        , m_directory(directory)
        , m_name(name)
        , m_source(source)
    {
        if (!source.isEmpty() && !QFileInfo(source).isDir()) {
            const QString suffix = QMimeDatabase().suffixForFileName(name);
            const int dot = suffix.isEmpty() ? name.lastIndexOf(u'.') : name.size() - suffix.size() - 1;
            if (dot > 0 && dot < name.size() - 1) {
                m_suffix = name.mid(dot);
                m_name.truncate(dot);
            }
        }
    }

    std::function<void(const QUrl &)> completed;
    std::function<void(const QString &)> failed;

    ~DefaultItemCreation() override
    {
        releaseName();
    }

    void start()
    {
        m_destination = m_directory;
        const QString number = m_number ? QStringLiteral(" (%1)").arg(m_number) : QString();
        const QString name = m_name + number + m_suffix;
        const QString path = m_directory.path();
        m_destination.setPath(path + (path.endsWith(u'/') ? QString() : QStringLiteral("/")) + name);
        if (reservedNames().contains(m_destination)) {
            nextCandidate();
            return;
        }
        m_reservedName = m_destination;
        reservedNames().insert(m_reservedName);
        auto *job = KIO::stat(m_destination, KIO::StatJob::DestinationSide, KIO::StatDetail::StatBasic, KIO::HideProgressInfo);
        job->setParent(this);
        job->setUiDelegate(nullptr);
        connect(job, &KJob::result, this, [this, job] {
            if (!job->error()) {
                nextCandidate();
            } else if (job->error() == KIO::ERR_DOES_NOT_EXIST) {
                create();
            } else {
                finishError(job->errorString());
            }
        });
    }

private:
    static QSet<QUrl> &reservedNames()
    {
        static QSet<QUrl> names;
        return names;
    }

    void releaseName()
    {
        reservedNames().remove(m_reservedName);
        m_reservedName = QUrl();
    }

    void nextCandidate()
    {
        releaseName();
        ++m_number;
        start();
    }

    void create()
    {
        KIO::Job *job = nullptr;
        if (m_source.isEmpty()) {
            job = KIO::mkdir(m_destination);
            KIO::FileUndoManager::self()->recordJob(KIO::FileUndoManager::Mkdir, {}, m_destination, job);
        } else if (QFileInfo(m_source).isDir()) {
            const QFileInfo source(m_source);
            const auto sourceUrl = QUrl::fromLocalFile(source.isSymLink() ? source.canonicalFilePath() : m_source);
            auto *copy = KIO::copyAs(sourceUrl, m_destination, KIO::HideProgressInfo);
            copy->setDefaultPermissions(true);
            KIO::FileUndoManager::self()->recordCopyJob(copy);
            job = copy;
        } else {
            m_templateFile.setFileName(m_source);
            if (!m_templateFile.open(QIODevice::ReadOnly)) {
                finishError(m_templateFile.errorString());
                return;
            }
            // Stream template contents as a newly created file. KIO applies the
            // current timestamp and default permissions; Undo records creation,
            // avoiding the copied-template timestamp/"modified file" prompt.
            auto *put = KIO::put(m_destination, -1, KIO::HideProgressInfo);
            connect(put, &KIO::TransferJob::dataReq, this, [this, put](KIO::Job *, QByteArray &data) {
                data = m_templateFile.read(64 * 1024);
                if (m_templateFile.error() != QFile::NoError) {
                    put->kill(KJob::Quietly);
                    finishError(m_templateFile.errorString());
                }
            });
            KIO::FileUndoManager::self()->recordJob(KIO::FileUndoManager::Put, {}, m_destination, put);
            job = put;
        }
        job->setParent(this);
        job->setUiDelegate(nullptr);
        job->setUiDelegateExtension(nullptr);
        connect(job, &KJob::result, this, [this, job] {
            if (job->error() == KIO::ERR_FILE_ALREADY_EXIST || job->error() == KIO::ERR_DIR_ALREADY_EXIST) {
                m_templateFile.close();
                nextCandidate();
            } else if (job->error()) {
                finishError(job->errorString());
            } else {
                org::kde::KDirNotify::emitFilesAdded(m_directory.adjusted(QUrl::StripTrailingSlash));
                releaseName();
                completed(m_destination);
                deleteLater();
            }
        });
    }

    void finishError(const QString &message)
    {
        releaseName();
        failed(message);
        deleteLater();
    }

    QUrl m_directory;
    QUrl m_destination;
    QUrl m_reservedName;
    QString m_name;
    QString m_suffix;
    QString m_source;
    QFile m_templateFile;
    quint64 m_number = 0;
};
