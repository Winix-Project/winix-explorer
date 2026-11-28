// SPDX-License-Identifier: GPL-3.0-or-later
#include "backend.h"
#include "rendering.h"
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QMimeDatabase>
#include <QTextDocument>
#include <QXmlStreamReader>
#include <archive.h>
#include <archive_entry.h>

namespace WinixPreview {
namespace {
using Archive = std::unique_ptr<struct archive, decltype(&archive_read_free)>;
Archive openArchive(const QString &path)
{
    Archive archive(archive_read_new(), archive_read_free);
    archive_read_support_filter_all(archive.get());
    archive_read_support_format_all(archive.get());
    if (archive_read_open_filename(archive.get(), QFile::encodeName(path).constData(), 65536) != ARCHIVE_OK) {
        archive.reset();
    }
    return archive;
}
QByteArray readEntry(const QString &archivePath, const QString &entryName, qint64 limit)
{
    auto archive = openArchive(archivePath);
    if (!archive) {
        return {};
    }
    archive_entry *entry = nullptr;
    for (int count = 0; count < 10000 && archive_read_next_header(archive.get(), &entry) == ARCHIVE_OK; ++count) {
        const auto name = QString::fromUtf8(archive_entry_pathname(entry));
        if (name != entryName) {
            continue;
        }
        if (archive_entry_filetype(entry) != AE_IFREG || archive_entry_size(entry) > limit) {
            return {};
        }
        QByteArray result;
        char buffer[65536];
        while (true) {
            const auto size = archive_read_data(archive.get(), buffer, sizeof buffer);
            if (size < 0 || result.size() + size > limit) {
                return {};
            }
            if (size == 0) {
                return result;
            }
            result.append(buffer, size);
        }
    }
    return {};
}
class BookDocument final : public QTextDocument {
protected:
    QVariant loadResource(int, const QUrl &) override { return {}; }
};
class EpubBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        m_path = input.path;
        QXmlStreamReader container(readEntry(m_path, QStringLiteral("META-INF/container.xml"), 128 * 1024));
        QString packagePath;
        while (!container.atEnd()) {
            container.readNext();
            if (container.isStartElement() && container.name() == "rootfile") {
                packagePath = container.attributes().value("full-path").toString();
                break;
            }
        }
        if (packagePath.isEmpty()) {
            return {{"error", "EPUB has no readable package description."}};
        }
        QXmlStreamReader package(readEntry(m_path, packagePath, 1024 * 1024));
        QMap<QString, QString> items;
        QStringList spine;
        while (!package.atEnd()) {
            package.readNext();
            if (!package.isStartElement()) {
                continue;
            }
            if (package.name() == "item" && items.size() < 10000) {
                items.insert(package.attributes().value("id").toString(), package.attributes().value("href").toString());
            } else if (package.name() == "itemref" && spine.size() < 1000) {
                spine.append(package.attributes().value("idref").toString());
            }
        }
        const auto base = packagePath.section('/', 0, -2);
        for (const auto &id : spine) {
            const auto href = QUrl::fromPercentEncoding(items.value(id).toUtf8()).section('#', 0, 0);
            const auto name = QDir::cleanPath(base.isEmpty() ? href : base + '/' + href);
            if (!href.isEmpty() && !QDir::isAbsolutePath(name) && !name.startsWith("../") && !name.contains("://")) {
                m_chapters.append(name);
            }
        }
        if (package.hasError() || m_chapters.isEmpty()) {
            return {{"error", "EPUB has no readable chapter sequence."}};
        }
        return {{"kind", "text"}, {"backend", "epub"}, {"chunks", m_chapters.size()}, {"previewMode", "chapter text"}};
    }
    Message handle(const QJsonObject &request) override
    {
        const auto chapter = request.value("chunk").toInteger(-1);
        if (request.value("op") != "text" || chapter < 0 || chapter >= m_chapters.size()) {
            return errorMessage(QStringLiteral("Invalid EPUB chapter."));
        }
        const auto data = readEntry(m_path, m_chapters[chapter], 1024 * 1024);
        if (data.isEmpty()) {
            return errorMessage(QStringLiteral("EPUB chapter is encrypted, missing, or exceeds its 1 MiB limit."));
        }
        BookDocument document;
        document.setHtml(QString::fromUtf8(data));
        return {{{"chunk", chapter}}, document.toPlainText().toUtf8()};
    }
private:
    QString m_path;
    QStringList m_chapters;
};
class ComicBackend final : public Backend {
public:
    QJsonObject open(const Input &input) override
    {
        m_path = input.path;
        auto archive = openArchive(m_path);
        if (!archive) {
            return {{"error", "Cannot read this comic archive."}};
        }
        const QMimeDatabase database;
        archive_entry *entry = nullptr;
        for (int count = 0; count < 10000 && archive_read_next_header(archive.get(), &entry) == ARCHIVE_OK; ++count) {
            const auto name = QString::fromUtf8(archive_entry_pathname(entry));
            const auto mime = database.mimeTypeForFile(name, QMimeDatabase::MatchExtension);
            if (archive_entry_filetype(entry) == AE_IFREG && mime.name().startsWith("image/") && m_pages.size() < 2000) {
                m_pages.append(name);
            }
        }
        m_pages.sort(Qt::CaseInsensitive);
        if (m_pages.isEmpty()) {
            return {{"error", "Comic archive contains no recognized image entries."}};
        }
        return {{"kind", "pages"}, {"backend", "comic"}, {"pageCount", m_pages.size()}, {"pageWidth", 700}, {"pageHeight", 990}};
    }
    Message handle(const QJsonObject &request) override
    {
        const int page = request.value("page").toInt(-1);
        if (request.value("op") != "render" || page < 0 || page >= m_pages.size()) {
            return errorMessage(QStringLiteral("Invalid comic page."));
        }
        QByteArray data = readEntry(m_path, m_pages[page], 32 * 1024 * 1024);
        QBuffer buffer(&data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer);
        const auto image = readPreviewImage(reader, request);
        return imageMessage(image, page);
    }
private:
    QString m_path;
    QStringList m_pages;
};
}
BackendDescriptor ebookBackend()
{
    return {"epub", {"application/epub+zip"}, [](const Input &i) { return i.mime == "application/epub+zip"; },
        [] { return std::make_unique<EpubBackend>(); }};
}
BackendDescriptor comicBackend()
{
    return {"comic", {"application/vnd.comicbook+zip", "application/vnd.comicbook-rar"}, [](const Input &i) {
        const auto name = i.name.toLower();
        return name.endsWith(".cbz") || name.endsWith(".cbr") || name.endsWith(".cb7") || name.endsWith(".cbt");
    }, [] { return std::make_unique<ComicBackend>(); }};
}
}
