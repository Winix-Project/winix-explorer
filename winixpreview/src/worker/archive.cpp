// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include <QFile>
#include <archive.h>
#include <archive_entry.h>

namespace WinixPreview {
namespace {
class ArchiveBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        auto archive = archive_read_new();
        archive_read_support_filter_all(archive);
        archive_read_support_format_all(archive);
        if (archive_read_open_filename(archive, QFile::encodeName(input.path).constData(), 65536) != ARCHIVE_OK) {
            const QString message = QString::fromUtf8(archive_error_string(archive));
            archive_read_free(archive);
            return {{"error", message}};
        }
        archive_entry *entry = nullptr;
        int count = 0;
        int status = ARCHIVE_OK;
        while ((status = archive_read_next_header(archive, &entry)) == ARCHIVE_OK) {
            if (++count > 10000) {
                m_listing += QStringLiteral("\nListing stopped at 10,000 entries.\n");
                break;
            }
            const char *name = archive_entry_pathname_utf8(entry);
            if (!name) {
                name = archive_entry_pathname(entry);
            }
            QString safeName = QString::fromUtf8(name ? name : "?").left(512);
            safeName.replace('\n', QChar(0x23ce));
            safeName.replace('\r', QChar(0x23ce));
            m_listing += QStringLiteral("%1  %2\n").arg(archive_entry_size(entry)).arg(safeName);
            if (m_listing.size() > 1024 * 1024) {
                m_listing += QStringLiteral("\nListing stopped at its size limit.\n");
                break;
            }
        }
        archive_read_free(archive);
        if (status < ARCHIVE_WARN) {
            return {{"error", "Archive is damaged or encrypted."}};
        }
        return {{"kind", "text"}, {"backend", "archive"}, {"chunks", 1}, {"entries", qMin(count, 10000)}};
    }
    Message handle(const QJsonObject &request) override
    {
        if (request.value("op") != "text") {
            return errorMessage(QStringLiteral("Unsupported archive operation."));
        }
        return {{{"chunk", 0}}, m_listing.toUtf8()};
    }
private:
    QString m_listing;
};
}
BackendDescriptor archiveBackend()
{
    return {"archive", {"application/zip", "application/x-tar", "application/x-7z-compressed", "application/vnd.rar", "application/x-compressed-tar"}, [](const Input &i) {
            if (i.prefix.isEmpty()) {
                return false;
            }
            auto archive = archive_read_new();
            archive_read_support_filter_all(archive);
            archive_read_support_format_all(archive);
            bool matches = false;
            if (archive_read_open_filename(archive, QFile::encodeName(i.path).constData(), 65536) == ARCHIVE_OK) {
                archive_entry *entry = nullptr;
                const auto status = archive_read_next_header(archive, &entry);
                matches = status == ARCHIVE_OK || status == ARCHIVE_EOF;
            }
            archive_read_free(archive);
            return matches;
        }, [] { return std::make_unique<ArchiveBackend>(); }};
}
}
