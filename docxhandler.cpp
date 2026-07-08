#include "docxhandler.h"

#include "miniz.h"

#include <QByteArray>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QHash>
#include <QImage>
#include <QList>
#include <QSet>
#include <QUuid>

#include <algorithm>

#ifdef Q_OS_WIN
#include <windows.h>
#include <string>
#endif

namespace {

constexpr char kDocumentEntry[] = "word/document.xml";
constexpr char kDocumentRelsEntry[] = "word/_rels/document.xml.rels";
constexpr char kContentTypesEntry[] = "[Content_Types].xml";
constexpr qint64 kEmuPerPoint = 12700;

QByteArray pathToUtf8(const QString &path)
{
    return QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath()).toUtf8();
}

QString normalizeZipEntry(const QString &name)
{
    QString normalized = name;
    normalized.replace('\\', '/');
    while (normalized.startsWith("./")) {
        normalized = normalized.mid(2);
    }
    while (normalized.startsWith('/')) {
        normalized = normalized.mid(1);
    }
    return normalized;
}

bool isDocumentXmlEntry(const char *name)
{
    return normalizeZipEntry(QString::fromUtf8(name)) == QLatin1String(kDocumentEntry);
}

bool isMediaImageEntry(const QString &normalized)
{
    if (!normalized.startsWith(QStringLiteral("word/media/"), Qt::CaseInsensitive)) {
        return false;
    }

    static const QStringList extensions = {
        QStringLiteral(".png"),  QStringLiteral(".jpg"),  QStringLiteral(".jpeg"),
        QStringLiteral(".gif"),  QStringLiteral(".bmp"),  QStringLiteral(".tif"),
        QStringLiteral(".tiff"), QStringLiteral(".webp"),
    };
    for (const QString &extension : extensions) {
        if (normalized.endsWith(extension, Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

bool isZipFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray header = file.read(2);
    return header.size() == 2 && header[0] == 'P' && header[1] == 'K';
}

bool makeFileWritable(const QString &filePath)
{
    QFile file(filePath);
    if (!file.exists()) {
        return true;
    }
    const auto perms = file.permissions();
    return file.setPermissions(perms | QFile::WriteOwner | QFile::WriteUser);
}

bool replaceFileAtomically(const QString &sourcePath, const QString &destPath, QString &error)
{
    if (!QFile::exists(sourcePath)) {
        error = QStringLiteral("临时文档不存在");
        return false;
    }

    if (!isZipFile(sourcePath)) {
        error = QStringLiteral("生成的文档格式无效，已中止覆盖原文件");
        return false;
    }

    makeFileWritable(destPath);

#ifdef Q_OS_WIN
    const std::wstring src = sourcePath.toStdWString();
    const std::wstring dst = destPath.toStdWString();
    if (::MoveFileExW(src.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        return true;
    }

    const DWORD winError = GetLastError();
    if (winError == ERROR_ACCESS_DENIED || winError == ERROR_SHARING_VIOLATION) {
        error = QStringLiteral("文件被占用，请关闭 Word 或等待 OneDrive 同步完成后重试");
        return false;
    }
#endif

    if (QFile::exists(destPath) && !QFile::remove(destPath)) {
        error = QStringLiteral("无法覆盖原文件（请关闭 Word 或 OneDrive 中的该文档）：%1")
                    .arg(destPath);
        return false;
    }

    if (QFile::rename(sourcePath, destPath)) {
        return true;
    }

    if (QFile::copy(sourcePath, destPath)) {
        QFile::remove(sourcePath);
        return true;
    }

    error = QStringLiteral("无法保存修改后的文档：%1").arg(QFile(sourcePath).errorString());
    return false;
}

bool rebuildDocx(const QString &sourcePath, const QString &destPath, const QByteArray &documentXml, QString &error)
{
    const QByteArray srcPath = pathToUtf8(sourcePath);
    const QByteArray dstPath = pathToUtf8(destPath);

    if (QFile::exists(destPath) && !QFile::remove(destPath)) {
        error = QStringLiteral("无法创建输出 docx");
        return false;
    }

    mz_zip_archive reader{};
    if (!mz_zip_reader_init_file(&reader, srcPath.constData(), 0)) {
        error = QStringLiteral("无法打开 docx（ZIP 读取失败）");
        return false;
    }

    mz_zip_archive writer{};
    if (!mz_zip_writer_init_file(&writer, dstPath.constData(), 0)) {
        mz_zip_reader_end(&reader);
        error = QStringLiteral("无法创建临时 docx");
        return false;
    }

    bool foundDocument = false;
    const mz_uint numFiles = mz_zip_reader_get_num_files(&reader);
    for (mz_uint i = 0; i < numFiles; ++i) {
        mz_zip_archive_file_stat stat{};
        if (!mz_zip_reader_file_stat(&reader, i, &stat)) {
            mz_zip_writer_end(&writer);
            mz_zip_reader_end(&reader);
            QFile::remove(destPath);
            error = QStringLiteral("读取 docx 内部结构失败");
            return false;
        }

        if (isDocumentXmlEntry(stat.m_filename)) {
            foundDocument = true;
            if (!mz_zip_writer_add_mem(&writer,
                                       kDocumentEntry,
                                       documentXml.constData(),
                                       documentXml.size(),
                                       MZ_BEST_COMPRESSION)) {
                mz_zip_writer_end(&writer);
                mz_zip_reader_end(&reader);
                QFile::remove(destPath);
                error = QStringLiteral("写入 %1 失败").arg(QString::fromLatin1(kDocumentEntry));
                return false;
            }
            continue;
        }

        const QString normalized = normalizeZipEntry(QString::fromUtf8(stat.m_filename));
        if (normalized.isEmpty() || normalized == QLatin1String(".")) {
            continue;
        }

        if (!mz_zip_writer_add_from_zip_reader(&writer, &reader, i)) {
            mz_zip_writer_end(&writer);
            mz_zip_reader_end(&reader);
            QFile::remove(destPath);
            error = QStringLiteral("复制压缩包内容失败：%1").arg(normalized);
            return false;
        }
    }

    if (!foundDocument) {
        mz_zip_writer_end(&writer);
        mz_zip_reader_end(&reader);
        QFile::remove(destPath);
        error = QStringLiteral("文档中缺少 %1").arg(QString::fromLatin1(kDocumentEntry));
        return false;
    }

    if (!mz_zip_writer_finalize_archive(&writer)) {
        mz_zip_writer_end(&writer);
        mz_zip_reader_end(&reader);
        QFile::remove(destPath);
        error = QStringLiteral("完成 docx 打包失败");
        return false;
    }

    mz_zip_writer_end(&writer);
    mz_zip_reader_end(&reader);

    if (!isZipFile(destPath)) {
        QFile::remove(destPath);
        error = QStringLiteral("生成的 docx 不是有效的 ZIP 文件");
        return false;
    }

    return true;
}

QByteArray readZipEntry(const QString &filePath, const QString &entryName, QString &error)
{
    if (!isZipFile(filePath)) {
        error = QStringLiteral("该文件不是有效的 docx（ZIP）文档，可能已被损坏");
        return {};
    }

    const QByteArray srcPath = pathToUtf8(filePath);
    mz_zip_archive reader{};
    if (!mz_zip_reader_init_file(&reader, srcPath.constData(), 0)) {
        error = QStringLiteral("无法打开 docx（ZIP 读取失败）");
        return {};
    }

    const QString normalizedTarget = normalizeZipEntry(entryName);
    const mz_uint numFiles = mz_zip_reader_get_num_files(&reader);
    for (mz_uint i = 0; i < numFiles; ++i) {
        mz_zip_archive_file_stat stat{};
        if (!mz_zip_reader_file_stat(&reader, i, &stat)) {
            continue;
        }
        if (normalizeZipEntry(QString::fromUtf8(stat.m_filename)) != normalizedTarget) {
            continue;
        }

        size_t size = 0;
        void *buffer = mz_zip_reader_extract_to_heap(&reader, i, &size, 0);
        mz_zip_reader_end(&reader);
        if (!buffer || size == 0) {
            mz_free(buffer);
            error = QStringLiteral("无法读取 %1").arg(entryName);
            return {};
        }

        const QByteArray content(static_cast<const char *>(buffer), static_cast<int>(size));
        mz_free(buffer);
        return content;
    }

    mz_zip_reader_end(&reader);
    return {};
}

bool rebuildDocxWithPatches(const QString &sourcePath,
                            const QString &destPath,
                            const QHash<QString, QByteArray> &patchedEntries,
                            const QList<QPair<QString, QByteArray>> &newEntries,
                            QString &error)
{
    const QByteArray srcPath = pathToUtf8(sourcePath);
    const QByteArray dstPath = pathToUtf8(destPath);

    if (QFile::exists(destPath) && !QFile::remove(destPath)) {
        error = QStringLiteral("无法创建输出 docx");
        return false;
    }

    mz_zip_archive reader{};
    if (!mz_zip_reader_init_file(&reader, srcPath.constData(), 0)) {
        error = QStringLiteral("无法打开 docx（ZIP 读取失败）");
        return false;
    }

    mz_zip_archive writer{};
    if (!mz_zip_writer_init_file(&writer, dstPath.constData(), 0)) {
        mz_zip_reader_end(&reader);
        error = QStringLiteral("无法创建临时 docx");
        return false;
    }

    QSet<QString> addedPaths;
    bool foundDocument = false;
    const mz_uint numFiles = mz_zip_reader_get_num_files(&reader);
    for (mz_uint i = 0; i < numFiles; ++i) {
        mz_zip_archive_file_stat stat{};
        if (!mz_zip_reader_file_stat(&reader, i, &stat)) {
            mz_zip_writer_end(&writer);
            mz_zip_reader_end(&reader);
            QFile::remove(destPath);
            error = QStringLiteral("读取 docx 内部结构失败");
            return false;
        }

        const QString normalized = normalizeZipEntry(QString::fromUtf8(stat.m_filename));
        if (normalized.isEmpty() || normalized == QLatin1String(".")) {
            continue;
        }

        if (isDocumentXmlEntry(stat.m_filename)) {
            foundDocument = true;
        }

        if (patchedEntries.contains(normalized)) {
            const QByteArray &data = patchedEntries.value(normalized);
            if (!mz_zip_writer_add_mem(&writer,
                                       normalized.toUtf8().constData(),
                                       data.constData(),
                                       data.size(),
                                       MZ_BEST_COMPRESSION)) {
                mz_zip_writer_end(&writer);
                mz_zip_reader_end(&reader);
                QFile::remove(destPath);
                error = QStringLiteral("写入 %1 失败").arg(normalized);
                return false;
            }
            addedPaths.insert(normalized);
            continue;
        }

        if (!mz_zip_writer_add_from_zip_reader(&writer, &reader, i)) {
            mz_zip_writer_end(&writer);
            mz_zip_reader_end(&reader);
            QFile::remove(destPath);
            error = QStringLiteral("复制压缩包内容失败：%1").arg(normalized);
            return false;
        }
    }

    for (const QPair<QString, QByteArray> &entry : newEntries) {
        const QString normalized = normalizeZipEntry(entry.first);
        if (normalized.isEmpty() || addedPaths.contains(normalized)) {
            continue;
        }
        if (!mz_zip_writer_add_mem(&writer,
                                   normalized.toUtf8().constData(),
                                   entry.second.constData(),
                                   entry.second.size(),
                                   MZ_BEST_COMPRESSION)) {
            mz_zip_writer_end(&writer);
            mz_zip_reader_end(&reader);
            QFile::remove(destPath);
            error = QStringLiteral("添加 %1 失败").arg(normalized);
            return false;
        }
        addedPaths.insert(normalized);
    }

    if (!foundDocument || !patchedEntries.contains(QLatin1String(kDocumentEntry))) {
        mz_zip_writer_end(&writer);
        mz_zip_reader_end(&reader);
        QFile::remove(destPath);
        error = QStringLiteral("文档中缺少 %1").arg(QString::fromLatin1(kDocumentEntry));
        return false;
    }

    if (!mz_zip_writer_finalize_archive(&writer)) {
        mz_zip_writer_end(&writer);
        mz_zip_reader_end(&reader);
        QFile::remove(destPath);
        error = QStringLiteral("完成 docx 打包失败");
        return false;
    }

    mz_zip_writer_end(&writer);
    mz_zip_reader_end(&reader);

    if (!isZipFile(destPath)) {
        QFile::remove(destPath);
        error = QStringLiteral("生成的 docx 不是有效的 ZIP 文件");
        return false;
    }

    return true;
}

bool replaceDocxEntries(const QString &filePath,
                        const QHash<QString, QByteArray> &patchedEntries,
                        const QList<QPair<QString, QByteArray>> &newEntries,
                        QString &error)
{
    const QFileInfo fileInfo(filePath);
    if (!fileInfo.exists() || !fileInfo.isFile()) {
        error = QStringLiteral("文件不存在：%1").arg(filePath);
        return false;
    }

    if (!isZipFile(filePath)) {
        error = QStringLiteral("该文件不是有效的 docx（ZIP）文档，可能已被损坏");
        return false;
    }

    const QString outputPath = fileInfo.dir().filePath(
        QStringLiteral(".comment_edit_%1.docx")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));

    if (!rebuildDocxWithPatches(filePath, outputPath, patchedEntries, newEntries, error)) {
        QFile::remove(outputPath);
        return false;
    }

    if (!replaceFileAtomically(outputPath, filePath, error)) {
        QFile::remove(outputPath);
        return false;
    }

    return true;
}

QString defaultDocumentRelsXml()
{
    return QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" "
        "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" "
        "Target=\"document.xml\"/>"
        "</Relationships>");
}

QString defaultContentTypesXml()
{
    return QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" "
        "ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/word/document.xml\" "
        "ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
        "</Types>");
}

int nextRelationshipIdNumber(const QString &relsXml)
{
    static const QRegularExpression pattern(QStringLiteral("Id=\"rId(\\d+)\""));
    int maxId = 0;
    auto it = pattern.globalMatch(relsXml);
    while (it.hasNext()) {
        maxId = qMax(maxId, it.next().captured(1).toInt());
    }
    return maxId + 1;
}

QString appendImageRelationship(const QString &relsXml, const QString &relationshipId, const QString &mediaTarget)
{
    const QString relationship = QStringLiteral(
                                     "<Relationship Id=\"%1\" "
                                     "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" "
                                     "Target=\"%2\"/>")
                                     .arg(relationshipId, mediaTarget);
    const int insertPos = relsXml.lastIndexOf(QStringLiteral("</Relationships>"));
    if (insertPos < 0) {
        return relsXml + relationship;
    }
    return relsXml.left(insertPos) + relationship + relsXml.mid(insertPos);
}

QString ensureContentTypeDefault(const QString &contentTypesXml, const QString &extension, const QString &contentType)
{
    if (contentTypesXml.contains(QStringLiteral("Extension=\"%1\"").arg(extension), Qt::CaseInsensitive)) {
        return contentTypesXml;
    }

    const QString entry = QStringLiteral("<Default Extension=\"%1\" ContentType=\"%2\"/>").arg(extension, contentType);
    const int insertPos = contentTypesXml.lastIndexOf(QStringLiteral("</Types>"));
    if (insertPos < 0) {
        return contentTypesXml + entry;
    }
    return contentTypesXml.left(insertPos) + entry + contentTypesXml.mid(insertPos);
}

QString makeSignatureImageDrawingXml(const QString &relationshipId, qint64 widthEmu, qint64 heightEmu, int docPrId)
{
    return QStringLiteral(
               "<w:p><w:pPr><w:jc w:val=\"right\"/></w:pPr><w:r><w:drawing>"
               "<wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" "
               "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\">"
               "<wp:extent cx=\"%1\" cy=\"%2\"/>"
               "<wp:effectExtent l=\"0\" t=\"0\" r=\"0\" b=\"0\"/>"
               "<wp:docPr id=\"%4\" name=\"TeacherSignature\"/>"
               "<wp:cNvGraphicFramePr>"
               "<a:graphicFrameLocks noChangeAspect=\"1\" "
               "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"/>"
               "</wp:cNvGraphicFramePr>"
               "<a:graphic xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\">"
               "<a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
               "<pic:pic xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
               "<pic:nvPicPr><pic:cNvPr id=\"0\" name=\"TeacherSignature\"/><pic:cNvPicPr/></pic:nvPicPr>"
               "<pic:blipFill>"
               "<a:blip r:embed=\"%3\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"/>"
               "<a:stretch><a:fillRect/></a:stretch>"
               "</pic:blipFill>"
               "<pic:spPr>"
               "<a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"%1\" cy=\"%2\"/></a:xfrm>"
               "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>"
               "</pic:spPr>"
               "</pic:pic>"
               "</a:graphicData>"
               "</a:graphic>"
               "</wp:inline>"
               "</w:drawing></w:r></w:p>")
        .arg(QString::number(widthEmu), QString::number(heightEmu), relationshipId, QString::number(docPrId));
}

struct PreparedSignatureAssets
{
    QByteArray imageBytes;
    QString mediaZipPath;
    QString mediaTarget;
    QString relationshipId;
    QString relsXml;
    QString contentTypesXml;
    QString drawingParagraphXml;
};

bool prepareSignatureAssets(const QString &filePath, const TeacherSignatureOptions &signature, PreparedSignatureAssets &assets, QString &error)
{
    QFile imageFile(signature.imagePath);
    if (!imageFile.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("无法读取签名图片");
        return false;
    }
    assets.imageBytes = imageFile.readAll();
    if (assets.imageBytes.isEmpty()) {
        error = QStringLiteral("签名图片为空");
        return false;
    }

    QImage image;
    if (!image.loadFromData(assets.imageBytes)) {
        error = QStringLiteral("签名图片格式无效");
        return false;
    }

    const QString suffix = QFileInfo(signature.imagePath).suffix().toLower();
    QString extension = suffix;
    QString contentType;
    if (extension == QStringLiteral("jpg") || extension == QStringLiteral("jpeg")) {
        extension = QStringLiteral("jpeg");
        contentType = QStringLiteral("image/jpeg");
    } else if (extension == QStringLiteral("png")) {
        contentType = QStringLiteral("image/png");
    } else {
        error = QStringLiteral("签名图片仅支持 png / jpg");
        return false;
    }

    const int heightPt = qBound(12, signature.heightPt, 72);
    int targetHeightPx = qMax(1, static_cast<int>(heightPt * 4.0 / 3.0));
    int targetWidthPx = image.width();
    if (image.height() > 0) {
        targetWidthPx = qMax(1, image.width() * targetHeightPx / image.height());
    }
    const qint64 heightEmu = static_cast<qint64>(heightPt) * kEmuPerPoint;
    const qint64 widthEmu = qMax<qint64>(1, heightEmu * targetWidthPx / qMax(1, targetHeightPx));

    QString readError;
    assets.relsXml = QString::fromUtf8(readZipEntry(filePath, QLatin1String(kDocumentRelsEntry), readError));
    if (assets.relsXml.isEmpty()) {
        assets.relsXml = defaultDocumentRelsXml();
    }

    assets.contentTypesXml = QString::fromUtf8(readZipEntry(filePath, QLatin1String(kContentTypesEntry), readError));
    if (assets.contentTypesXml.isEmpty()) {
        assets.contentTypesXml = defaultContentTypesXml();
    }

    const int relationshipNumber = nextRelationshipIdNumber(assets.relsXml);
    assets.relationshipId = QStringLiteral("rId%1").arg(relationshipNumber);
    const QString fileName =
        QStringLiteral("teacher_signature_%1.%2").arg(QUuid::createUuid().toString(QUuid::WithoutBraces), extension);
    assets.mediaTarget = QStringLiteral("media/%1").arg(fileName);
    assets.mediaZipPath = QStringLiteral("word/%1").arg(assets.mediaTarget);
    assets.relsXml = appendImageRelationship(assets.relsXml, assets.relationshipId, assets.mediaTarget);
    assets.contentTypesXml = ensureContentTypeDefault(assets.contentTypesXml, extension, contentType);

    const int docPrId = 100000 + relationshipNumber;
    assets.drawingParagraphXml =
        makeSignatureImageDrawingXml(assets.relationshipId, widthEmu, heightEmu, docPrId);
    return true;
}

bool replaceDocumentXml(const QString &filePath, const QString &xml, QString &error)
{
    const QFileInfo fileInfo(filePath);
    if (!fileInfo.exists() || !fileInfo.isFile()) {
        error = QStringLiteral("文件不存在：%1").arg(filePath);
        return false;
    }

    if (!isZipFile(filePath)) {
        error = QStringLiteral("该文件不是有效的 docx（ZIP）文档，可能已被损坏");
        return false;
    }

    const QString outputPath = fileInfo.dir().filePath(
        QStringLiteral(".comment_edit_%1.docx")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));

    if (!rebuildDocx(filePath, outputPath, xml.toUtf8(), error)) {
        QFile::remove(outputPath);
        return false;
    }

    if (!replaceFileAtomically(outputPath, filePath, error)) {
        QFile::remove(outputPath);
        return false;
    }

    return true;
}

} // namespace

QString DocxHandler::readDocumentXml(const QString &filePath, QString &error)
{
    if (!isZipFile(filePath)) {
        error = QStringLiteral("该文件不是有效的 docx（ZIP）文档，可能已被损坏");
        return {};
    }

    const QByteArray srcPath = pathToUtf8(filePath);
    mz_zip_archive reader{};
    if (!mz_zip_reader_init_file(&reader, srcPath.constData(), 0)) {
        error = QStringLiteral("无法打开 docx（ZIP 读取失败）");
        return {};
    }

    const mz_uint numFiles = mz_zip_reader_get_num_files(&reader);
    for (mz_uint i = 0; i < numFiles; ++i) {
        mz_zip_archive_file_stat stat{};
        if (!mz_zip_reader_file_stat(&reader, i, &stat)) {
            continue;
        }
        if (!isDocumentXmlEntry(stat.m_filename)) {
            continue;
        }

        size_t size = 0;
        void *buffer = mz_zip_reader_extract_to_heap(&reader, i, &size, 0);
        mz_zip_reader_end(&reader);

        if (!buffer || size == 0) {
            mz_free(buffer);
            error = QStringLiteral("无法读取 %1").arg(QString::fromLatin1(kDocumentEntry));
            return {};
        }

        const QString content = QString::fromUtf8(static_cast<const char *>(buffer), static_cast<int>(size));
        mz_free(buffer);

        if (content.isEmpty()) {
            error = QStringLiteral("%1 为空").arg(QString::fromLatin1(kDocumentEntry));
            return {};
        }

        return content;
    }

    mz_zip_reader_end(&reader);
    error = QStringLiteral("文档中缺少 %1").arg(QString::fromLatin1(kDocumentEntry));
    return {};
}

bool DocxHandler::writeDocumentXml(const QString &filePath, const QString &xml, QString &error)
{
    return replaceDocumentXml(filePath, xml, error);
}

QString DocxHandler::escapeXml(const QString &text)
{
    QString escaped = text;
    escaped.replace('&', "&amp;");
    escaped.replace('<', "&lt;");
    escaped.replace('>', "&gt;");
    escaped.replace('"', "&quot;");
    escaped.replace('\'', "&apos;");
    return escaped;
}

QString DocxHandler::makeTextRun(const QString &text, const QString &fontFamily, int fontSizePt)
{
    const QString family = fontFamily.trimmed().isEmpty() ? QStringLiteral("宋体") : fontFamily.trimmed();
    const int clampedSizePt = qBound(6, fontSizePt, 72);
    const int sizeHalfPt = clampedSizePt * 2;
    return QStringLiteral(
               "<w:r><w:rPr><w:rFonts w:ascii=\"%2\" w:hAnsi=\"%2\" w:eastAsia=\"%2\"/>"
               "<w:sz w:val=\"%3\"/></w:rPr><w:t xml:space=\"preserve\">%1</w:t></w:r>")
        .arg(escapeXml(text), escapeXml(family), QString::number(sizeHalfPt));
}

namespace {

QString decodeXmlEntities(const QString &text)
{
    QString decoded = text;
    decoded.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    decoded.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    decoded.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    decoded.replace(QStringLiteral("&apos;"), QStringLiteral("'"));
    decoded.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    return decoded;
}

QString normalizeInlineSpaces(const QString &text)
{
    QString normalized = text;
    normalized.replace(QChar(0x00A0), QLatin1Char(' '));
    normalized.replace(QRegularExpression(QStringLiteral("[ \\t]+")), QStringLiteral(" "));
    return normalized.trimmed();
}

QString normalizeSpacedChineseTitle(const QString &text)
{
    QString compact = text;
    static const QRegularExpression pattern(
        QStringLiteral("([\\u4e00-\\u9fff])\\s+([\\u4e00-\\u9fff])"));
    while (pattern.match(compact).hasMatch()) {
        compact.replace(pattern, QStringLiteral("\\1\\2"));
    }
    return compact.trimmed();
}

bool isTableSectionHeader(const QString &paragraphXml, const QString &line)
{
    if (!paragraphXml.contains(QStringLiteral("w:fill=\"F1F1F1\""))) {
        return false;
    }
    static const QStringList headers = {
        QStringLiteral("实验目标"), QStringLiteral("实验环境"), QStringLiteral("实验内容"),
        QStringLiteral("教学实验报告正文"),
    };
    return headers.contains(line);
}

bool isMajorSectionTitle(const QString &line)
{
    static const QRegularExpression pattern(
        QStringLiteral("^(?:[一二三四五六七八九十]+、|（[一二三四五六七八九十]+）|实验步骤|"
                         "实验目标|实验环境|实验内容|教学实验报告正文|关键代码片段)$"));
    return pattern.match(line).hasMatch();
}

QString splitInlineFields(const QString &line)
{
    static const QStringList labels = {
        QStringLiteral("实验名称："), QStringLiteral("班级："),  QStringLiteral("班    级："),
        QStringLiteral("学号："),     QStringLiteral("姓名："),  QStringLiteral("指导老师："),
        QStringLiteral("指导教师："), QStringLiteral("日期："), QStringLiteral("教师评语："),
        QStringLiteral("批阅人："),  QStringLiteral("批阅日期："),
        QStringLiteral("实验（践）成绩"),
    };

    QString result = line;
    for (const QString &label : labels) {
        if (result.startsWith(label)) {
            continue;
        }
        result.replace(label, QStringLiteral("\n") + label);
    }
    return result.trimmed();
}

QString extractParagraphText(const QString &paragraphXml)
{
    QString text;
    int pos = 0;
    bool hadDrawing = false;

    while (pos < paragraphXml.size()) {
        const int brPos = paragraphXml.indexOf(QStringLiteral("<w:br"), pos);
        const int tabPos = paragraphXml.indexOf(QStringLiteral("<w:tab"), pos);
        const int tPos = paragraphXml.indexOf(QStringLiteral("<w:t"), pos);
        const int drawingPos = paragraphXml.indexOf(QStringLiteral("<w:drawing"), pos);

        int nextPos = paragraphXml.size();
        int kind = -1;
        auto consider = [&](int candidatePos, int candidateKind) {
            if (candidatePos >= 0 && candidatePos < nextPos) {
                nextPos = candidatePos;
                kind = candidateKind;
            }
        };
        consider(brPos, 0);
        consider(tabPos, 1);
        consider(tPos, 2);
        consider(drawingPos, 3);

        if (kind < 0) {
            break;
        }

        if (kind == 0) {
            text += QLatin1Char('\n');
            pos = paragraphXml.indexOf(QLatin1Char('>'), brPos);
            pos = pos < 0 ? paragraphXml.size() : pos + 1;
            continue;
        }

        if (kind == 1) {
            text += QLatin1Char(' ');
            pos = paragraphXml.indexOf(QLatin1Char('>'), tabPos);
            pos = pos < 0 ? paragraphXml.size() : pos + 1;
            continue;
        }

        if (kind == 2) {
            static const QRegularExpression textPattern(QStringLiteral("<w:t[^>]*>([^<]*)</w:t>"));
            const auto match = textPattern.match(paragraphXml, tPos);
            if (match.hasMatch()) {
                text += decodeXmlEntities(match.captured(1));
                pos = match.capturedEnd(0);
            } else {
                pos = tPos + 4;
            }
            continue;
        }

        hadDrawing = true;
        pos = paragraphXml.indexOf(QLatin1Char('>'), drawingPos);
        pos = pos < 0 ? paragraphXml.size() : pos + 1;
    }

    text = normalizeInlineSpaces(text);
    if (text.isEmpty() && hadDrawing) {
        return QStringLiteral("[图片]");
    }
    return text;
}

QString appendPreviewLine(QString &result, const QString &line, bool addBlankBefore)
{
    if (line.isEmpty()) {
        return result;
    }
    if (addBlankBefore && !result.isEmpty() && !result.endsWith(QStringLiteral("\n\n"))) {
        if (!result.endsWith(QLatin1Char('\n'))) {
            result += QLatin1Char('\n');
        }
        result += QLatin1Char('\n');
    } else if (!result.isEmpty() && !result.endsWith(QLatin1Char('\n'))) {
        result += QLatin1Char('\n');
    }
    result += line;
    return result;
}

} // namespace

QString DocxHandler::formatPreviewText(const QString &xml)
{
    static const QRegularExpression paragraphPattern(QStringLiteral("<w:p[\\s>][\\s\\S]*?</w:p>"));
    QString result;
    QString previousLine;

    auto it = paragraphPattern.globalMatch(xml);
    while (it.hasNext()) {
        const QString paragraphXml = it.next().captured(0);
        QString line = extractParagraphText(paragraphXml);
        if (line == QStringLiteral("[图片]")) {
            appendPreviewLine(result, line, !previousLine.isEmpty());
            previousLine = line;
            continue;
        }

        line = normalizeSpacedChineseTitle(line);
        line = splitInlineFields(line);
        if (line.contains(QLatin1Char('\n'))) {
            const QStringList parts = line.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            for (const QString &part : parts) {
                const QString trimmed = normalizeInlineSpaces(part);
                if (trimmed.isEmpty()) {
                    continue;
                }
                appendPreviewLine(result, trimmed, false);
                previousLine = trimmed;
            }
            continue;
        }

        line = normalizeInlineSpaces(line);
        if (line.isEmpty()) {
            continue;
        }

        bool addBlankBefore = false;
        if (isTableSectionHeader(paragraphXml, line) || isMajorSectionTitle(line)) {
            addBlankBefore = true;
            if (isTableSectionHeader(paragraphXml, line)) {
                line = QStringLiteral("【%1】").arg(line);
            }
        } else if (line.startsWith(QStringLiteral("（")) && line.contains(QStringLiteral("）"))) {
            addBlankBefore = !previousLine.isEmpty();
        } else if (line.startsWith(QStringLiteral("教")) && line.contains(QStringLiteral("实验报告"))) {
            addBlankBefore = result.isEmpty() ? false : !result.endsWith(QStringLiteral("\n\n"));
        }

        appendPreviewLine(result, line, addBlankBefore);
        previousLine = line;
    }

    result.replace(QRegularExpression(QStringLiteral("\n{3,}")), QStringLiteral("\n\n"));
    return result.trimmed();
}

QString DocxHandler::extractPlainText(const QString &xml)
{
    return formatPreviewText(xml);
}

QString DocxHandler::extractFieldAfterLabel(const QString &xml, const QString &label)
{
    const QRegularExpression pattern(
        QStringLiteral("%1</w:t></w:r>([\\s\\S]*?)(?:</w:tc>|</w:p>)").arg(QRegularExpression::escape(label)));
    const auto match = pattern.match(xml);
    if (!match.hasMatch()) {
        return {};
    }

    const QString fragment = match.captured(1);
    static const QRegularExpression textPattern(QStringLiteral("<w:t[^>]*>([^<]*)</w:t>"));
    QString value;
    auto it = textPattern.globalMatch(fragment);
    while (it.hasNext()) {
        value += it.next().captured(1);
    }
    return value.trimmed();
}

bool DocxHandler::replaceFieldContent(QString &xml, const QString &label, const QString &value)
{
    const QRegularExpression pattern(
        QStringLiteral("(<w:t[^>]*>%1</w:t></w:r>)([\\s\\S]*?)(</w:tc>|</w:p>)").arg(QRegularExpression::escape(label)));
    const auto match = pattern.match(xml);
    if (!match.hasMatch()) {
        return false;
    }

    xml = xml.left(match.capturedStart(2)) + makeTextRun(value) + xml.mid(match.capturedEnd(2));
    return true;
}

QVector<DocxPreviewImage> DocxHandler::extractPreviewImages(const QString &filePath, QString &error)
{
    QVector<DocxPreviewImage> images;
    error.clear();

    if (!isZipFile(filePath)) {
        error = QStringLiteral("该文件不是有效的 docx（ZIP）文档，可能已被损坏");
        return images;
    }

    const QByteArray srcPath = pathToUtf8(filePath);
    mz_zip_archive reader{};
    if (!mz_zip_reader_init_file(&reader, srcPath.constData(), 0)) {
        error = QStringLiteral("无法打开 docx（ZIP 读取失败）");
        return images;
    }

    struct PendingImage
    {
        QString name;
        mz_uint index = 0;
    };
    QList<PendingImage> pending;

    const mz_uint numFiles = mz_zip_reader_get_num_files(&reader);
    for (mz_uint i = 0; i < numFiles; ++i) {
        mz_zip_archive_file_stat stat{};
        if (!mz_zip_reader_file_stat(&reader, i, &stat)) {
            continue;
        }

        const QString normalized = normalizeZipEntry(QString::fromUtf8(stat.m_filename));
        if (!isMediaImageEntry(normalized)) {
            continue;
        }

        pending.append({normalized, i});
    }

    std::sort(pending.begin(), pending.end(), [](const PendingImage &a, const PendingImage &b) {
        return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
    });

    images.reserve(pending.size());
    for (const PendingImage &item : pending) {
        size_t size = 0;
        void *buffer = mz_zip_reader_extract_to_heap(&reader, item.index, &size, 0);
        if (!buffer || size == 0) {
            mz_free(buffer);
            continue;
        }

        DocxPreviewImage image;
        image.name = QFileInfo(item.name).fileName();
        image.data = QByteArray(static_cast<const char *>(buffer), static_cast<int>(size));
        mz_free(buffer);
        images.append(image);
    }

    mz_zip_reader_end(&reader);
    return images;
}

namespace {

enum class DocxLayoutKind
{
    Classic,
    ReviewTable,
};

DocxLayoutKind detectDocxLayout(const QString &xml);
QString extractNextTableCellValue(const QString &xml, const QString &label);
QString extractReviewTableCommentText(const QString &xml);
bool replaceNextTableCellContent(QString &xml, const QString &label, const QString &value);
bool writeReviewTableScore(QString &xml, int score);
bool writeReviewTableComment(QString &xml,
                             const QString &comment,
                             const CommentFontStyle &style,
                             const QString &extraParagraphXml);
QString formatExperimentDateDisplay(const QString &experimentDate);
void extractStudentInfoAfterExperimentName(const QString &xml, QString &studentId, QString &studentName);
QString makeLeftAlignedParagraph(const QString &text, const QString &fontFamily, int fontSizePt);
QString makeIndentedParagraph(const QString &text, const QString &fontFamily, int fontSizePt);
QString buildCommentCellContent(const QString &comment,
                                const CommentFontStyle &style,
                                const QString &trailingParagraphXml);
bool extractTableCellPrefix(const QString &cellXml, QString &cellPrefix);
bool lastCellRangeInRow(const QString &rowXml, int &cellStartInRow, int &cellEndInRow, QString &cellPrefix);
bool isGradeScoreRow(const QString &rowXml);
bool locateCommentTableCellRange(const QString &xml, int &cellStart, int &cellEnd, QString &cellPrefix);
bool locateCommentCellAfterGradeRow(const QString &xml, int &cellStart, int &cellEnd, QString &cellPrefix);
bool insertCommentRowAfterGradeRow(const QString &xml, int &insertPos, QString &rowPrefix, QString &cellPrefix);
bool writeGradeScoreCell(QString &xml, int score);
bool writeGradeScoreCellByRow(QString &xml, int score);
bool replaceCommentTableCell(QString &xml, const QString &cellContent, bool preferCommentLabel);
bool replaceTeacherFieldContent(QString &xml, const QString &teacherName);

} // namespace

bool DocxHandler::readReportInfo(const QString &filePath, DocxReportInfo &info, QString &error)
{
    const QString xml = readDocumentXml(filePath, error);
    if (xml.isEmpty()) {
        return false;
    }

    info.studentName = extractFieldAfterLabel(xml, QStringLiteral("姓名："));
    info.studentId = extractFieldAfterLabel(xml, QStringLiteral("学号："));
    info.className = extractFieldAfterLabel(xml, QStringLiteral("班    级："));
    if (info.className.isEmpty()) {
        info.className = extractFieldAfterLabel(xml, QStringLiteral("班级："));
    }
    info.experimentName = extractFieldAfterLabel(xml, QStringLiteral("实验名称："));
    info.experimentDate = extractFieldAfterLabel(xml, QStringLiteral("日期："));
    info.teacherName = extractFieldAfterLabel(xml, QStringLiteral("指导教师："));
    if (info.teacherName.isEmpty()) {
        info.teacherName = extractFieldAfterLabel(xml, QStringLiteral("指导老师："));
    }
    info.comment = extractFieldAfterLabel(xml, QStringLiteral("教师评语："));
    info.previewText = formatPreviewText(xml);
    extractStudentInfoAfterExperimentName(xml, info.studentId, info.studentName);
    if (detectDocxLayout(xml) == DocxLayoutKind::ReviewTable) {
        if (info.teacherName.isEmpty()) {
            info.teacherName = extractNextTableCellValue(xml, QStringLiteral("批阅人："));
        }
        if (info.experimentDate.isEmpty()) {
            info.experimentDate = extractNextTableCellValue(xml, QStringLiteral("批阅日期："));
        }
        if (info.comment.isEmpty()) {
            info.comment = extractReviewTableCommentText(xml);
        }
    }

    int score = 0;
    if (extractScore(filePath, score, error)) {
        info.score = score;
        info.hasScore = true;
        error.clear();
    }

    return true;
}

QString DocxHandler::buildAutoPromptFromReport(const DocxReportInfo &info)
{
    static const QStringList sectionMarkers = {
        QStringLiteral("【实验目标】"),
        QStringLiteral("【实验环境】"),
        QStringLiteral("【实验内容】"),
        QStringLiteral("【教学实验报告正文】"),
    };

    auto extractExperimentSections = [&sectionMarkers](const QString &previewText) -> QString {
        QStringList blocks;
        const QStringList lines = previewText.split(QLatin1Char('\n'));
        QString currentSection;
        QStringList currentLines;

        const auto flushSection = [&]() {
            if (currentSection.isEmpty() || currentLines.isEmpty()) {
                currentLines.clear();
                return;
            }
            blocks << currentSection;
            blocks << currentLines.join(QStringLiteral("\n"));
            currentLines.clear();
        };

        for (const QString &rawLine : lines) {
            const QString line = rawLine.trimmed();
            if (line.isEmpty()) {
                continue;
            }

            bool matchedMarker = false;
            for (const QString &marker : sectionMarkers) {
                if (line == marker) {
                    flushSection();
                    currentSection = marker;
                    matchedMarker = true;
                    break;
                }
            }
            if (matchedMarker) {
                continue;
            }

            if (!currentSection.isEmpty()) {
                if (line.startsWith(QStringLiteral("【")) && !sectionMarkers.contains(line)) {
                    flushSection();
                    currentSection.clear();
                    continue;
                }
                currentLines << line;
            }
        }
        flushSection();

        QString joined = blocks.join(QStringLiteral("\n")).trimmed();
        if (joined.length() > 3000) {
            joined = joined.left(3000) + QStringLiteral("\n……（内容过长，已截断）");
        }
        return joined;
    };

    QStringList promptLines;
    promptLines << QStringLiteral("本次实验报告已自动识别以下内容，请据此评阅：");

    if (!info.experimentName.isEmpty()) {
        promptLines << QStringLiteral("实验名称：%1").arg(info.experimentName);
    }

    const QString sections = extractExperimentSections(info.previewText);
    if (!sections.isEmpty()) {
        promptLines << QStringLiteral("实验内容摘要：");
        promptLines << sections;
    } else if (!info.previewText.isEmpty()) {
        QString snippet = info.previewText.trimmed();
        if (snippet.length() > 2500) {
            snippet = snippet.left(2500) + QStringLiteral("\n……（正文过长，已截断）");
        }
        promptLines << QStringLiteral("报告正文摘要：");
        promptLines << snippet;
    }

    promptLines << QStringLiteral(
        "评语应结合上述实验具体内容，从实验理解、操作过程、结果分析与报告规范性等方面进行客观、具体的评价。");
    return promptLines.join(QStringLiteral("\n"));
}

namespace {

QString escapeXmlText(const QString &text)
{
    QString escaped = text;
    escaped.replace('&', "&amp;");
    escaped.replace('<', "&lt;");
    escaped.replace('>', "&gt;");
    escaped.replace('"', "&quot;");
    escaped.replace('\'', "&apos;");
    return escaped;
}

QString formatExperimentDateDisplay(const QString &experimentDate)
{
    const QDate date = QDate::fromString(experimentDate.trimmed(), QStringLiteral("yyyy-MM-dd"));
    if (date.isValid()) {
        return QStringLiteral("%1年%2月%3日").arg(date.year()).arg(date.month()).arg(date.day());
    }
    return experimentDate.trimmed();
}

QString makeTextRunXml(const QString &text,
                       const QString &fontFamily = QStringLiteral("宋体"),
                       int fontSizePt = 14)
{
    const QString family = fontFamily.trimmed().isEmpty() ? QStringLiteral("宋体") : fontFamily.trimmed();
    const int clampedSizePt = qBound(6, fontSizePt, 72);
    const int sizeHalfPt = clampedSizePt * 2;
    return QStringLiteral(
               "<w:r><w:rPr><w:rFonts w:ascii=\"%2\" w:hAnsi=\"%2\" w:eastAsia=\"%2\" w:cs=\"%2\"/>"
               "<w:sz w:val=\"%3\"/><w:szCs w:val=\"%3\"/></w:rPr>"
               "<w:t xml:space=\"preserve\">%1</w:t></w:r>")
        .arg(escapeXmlText(text), escapeXmlText(family), QString::number(sizeHalfPt));
}

QString makeRightAlignedParagraph(const QString &text, const QString &fontFamily, int fontSizePt)
{
    return QStringLiteral("<w:p><w:pPr><w:jc w:val=\"right\"/></w:pPr>%1</w:p>")
        .arg(makeTextRunXml(text, fontFamily, fontSizePt));
}

QString makeLeftAlignedParagraph(const QString &text, const QString &fontFamily, int fontSizePt)
{
    return QStringLiteral("<w:p>%1</w:p>").arg(makeTextRunXml(text, fontFamily, fontSizePt));
}

QString makeIndentedParagraph(const QString &text, const QString &fontFamily, int fontSizePt)
{
    return QStringLiteral(
               "<w:p><w:pPr><w:ind w:firstLineChars=\"200\" w:firstLine=\"480\"/></w:pPr>%1</w:p>")
        .arg(makeTextRunXml(text, fontFamily, fontSizePt));
}

void extractStudentInfoAfterExperimentName(const QString &xml, QString &studentId, QString &studentName)
{
    static const QRegularExpression paragraphPattern(QStringLiteral("<w:p[\\s>][\\s\\S]*?</w:p>"));
    QStringList paragraphLines;

    auto it = paragraphPattern.globalMatch(xml);
    while (it.hasNext()) {
        const QString paragraphXml = it.next().captured(0);
        QString line = extractParagraphText(paragraphXml);
        line = normalizeSpacedChineseTitle(line);
        line = normalizeInlineSpaces(line);
        if (!line.isEmpty()) {
            paragraphLines.append(line);
        }
    }

    int experimentLineIndex = -1;
    for (int i = 0; i < paragraphLines.size(); ++i) {
        if (paragraphLines.at(i).contains(QStringLiteral("实验名称"))) {
            experimentLineIndex = i;
            break;
        }
    }
    if (experimentLineIndex < 0 || experimentLineIndex + 1 >= paragraphLines.size()) {
        return;
    }

    const QString nextLine = paragraphLines.at(experimentLineIndex + 1);
    static const QRegularExpression digitPattern(QStringLiteral("\\d+"));
    QString longestDigits;
    auto digitIt = digitPattern.globalMatch(nextLine);
    while (digitIt.hasNext()) {
        const QString digits = digitIt.next().captured(0);
        if (digits.length() > longestDigits.length()) {
            longestDigits = digits;
        }
    }
    studentId = longestDigits;

    static const QRegularExpression namePattern(QStringLiteral("姓名：\\s*(.*)$"));
    const auto nameMatch = namePattern.match(nextLine);
    if (nameMatch.hasMatch()) {
        studentName = nameMatch.captured(1).trimmed();
    } else {
        studentName.clear();
    }
}

QString buildCommentCellContent(const QString &comment,
                                const CommentFontStyle &style,
                                const QString &trailingParagraphXml)
{
    QString content = makeLeftAlignedParagraph(QStringLiteral("教师评语："), style.family, style.sizePt);

    const QStringList paragraphs =
        comment.split(QRegularExpression(QStringLiteral("\\n+")), Qt::SkipEmptyParts);
    if (paragraphs.isEmpty()) {
        content += makeIndentedParagraph(QStringLiteral(" "), style.family, style.sizePt);
    } else {
        for (const QString &paragraph : paragraphs) {
            content += makeIndentedParagraph(paragraph, style.family, style.sizePt);
        }
    }

    content += trailingParagraphXml;
    return content;
}

bool extractTableCellPrefix(const QString &cellXml, QString &cellPrefix)
{
    static const QRegularExpression tcPrPattern(
        QStringLiteral("^(<w:tc[^>]*>)(\\s*<w:tcPr>[\\s\\S]*?</w:tcPr>)"));
    const auto tcPrMatch = tcPrPattern.match(cellXml);
    if (tcPrMatch.hasMatch()) {
        cellPrefix = tcPrMatch.captured(1) + tcPrMatch.captured(2);
        return true;
    }

    static const QRegularExpression tcOpenPattern(QStringLiteral("^(<w:tc[^>]*>)"));
    const auto tcOpenMatch = tcOpenPattern.match(cellXml);
    if (tcOpenMatch.hasMatch()) {
        cellPrefix = tcOpenMatch.captured(1);
        return true;
    }

    cellPrefix = QStringLiteral("<w:tc>");
    return false;
}

bool lastCellRangeInRow(const QString &rowXml, int &cellStartInRow, int &cellEndInRow, QString &cellPrefix)
{
    static const QRegularExpression cellPattern(QStringLiteral("<w:tc[\\s>][\\s\\S]*?</w:tc>"));
    QRegularExpressionMatch lastMatch;
    auto cellIt = cellPattern.globalMatch(rowXml);
    while (cellIt.hasNext()) {
        lastMatch = cellIt.next();
    }
    if (!lastMatch.hasMatch()) {
        return false;
    }

    cellStartInRow = lastMatch.capturedStart(0);
    cellEndInRow = lastMatch.capturedEnd(0);
    return extractTableCellPrefix(lastMatch.captured(0), cellPrefix);
}

bool isGradeScoreRow(const QString &rowXml)
{
    return rowXml.contains(QStringLiteral("实验（践）成绩")) || rowXml.contains(QStringLiteral("实验(践)成绩"));
}

bool locateCommentTableCellRange(const QString &xml, int &cellStart, int &cellEnd, QString &cellPrefix)
{
    const int labelPos = xml.indexOf(QStringLiteral("师评语"));
    if (labelPos < 0) {
        return false;
    }

    const int rowStart = xml.lastIndexOf(QStringLiteral("<w:tr"), labelPos);
    if (rowStart < 0) {
        cellStart = xml.lastIndexOf(QStringLiteral("<w:tc"), labelPos);
        if (cellStart < 0) {
            return false;
        }
        cellEnd = xml.indexOf(QStringLiteral("</w:tc>"), labelPos);
        if (cellEnd < 0) {
            return false;
        }
        cellEnd += 6;
        return extractTableCellPrefix(xml.mid(cellStart, cellEnd - cellStart), cellPrefix);
    }

    const int rowEnd = xml.indexOf(QStringLiteral("</w:tr>"), labelPos);
    if (rowEnd < 0) {
        return false;
    }

    const QString rowXml = xml.mid(rowStart, rowEnd - rowStart + 6);
    int cellStartInRow = 0;
    int cellEndInRow = 0;
    if (!lastCellRangeInRow(rowXml, cellStartInRow, cellEndInRow, cellPrefix)) {
        return false;
    }

    cellStart = rowStart + cellStartInRow;
    cellEnd = rowStart + cellEndInRow;
    return true;
}

bool locateCommentCellAfterGradeRow(const QString &xml, int &cellStart, int &cellEnd, QString &cellPrefix)
{
    static const QRegularExpression tablePattern(QStringLiteral("<w:tbl[\\s>][\\s\\S]*?</w:tbl>"));
    QRegularExpressionMatch lastTableMatch;
    auto tableIt = tablePattern.globalMatch(xml);
    while (tableIt.hasNext()) {
        lastTableMatch = tableIt.next();
    }
    if (!lastTableMatch.hasMatch()) {
        return false;
    }

    const QString tableXml = lastTableMatch.captured(0);
    const int tableOffset = lastTableMatch.capturedStart(0);

    static const QRegularExpression rowPattern(QStringLiteral("<w:tr[\\s>][\\s\\S]*?</w:tr>"));
    struct RowInfo
    {
        QString xml;
        int absoluteStart = 0;
    };
    QList<RowInfo> rows;
    auto rowIt = rowPattern.globalMatch(tableXml);
    while (rowIt.hasNext()) {
        const auto rowMatch = rowIt.next();
        rows.append({rowMatch.captured(0), tableOffset + rowMatch.capturedStart(0)});
    }
    if (rows.isEmpty()) {
        return false;
    }

    int gradeRowIndex = -1;
    for (int i = 0; i < rows.size(); ++i) {
        if (isGradeScoreRow(rows.at(i).xml)) {
            gradeRowIndex = i;
            break;
        }
    }
    if (gradeRowIndex < 0 || gradeRowIndex + 1 >= rows.size()) {
        return false;
    }

    int cellStartInRow = 0;
    int cellEndInRow = 0;
    if (!lastCellRangeInRow(rows.at(gradeRowIndex + 1).xml, cellStartInRow, cellEndInRow, cellPrefix)) {
        return false;
    }

    cellStart = rows.at(gradeRowIndex + 1).absoluteStart + cellStartInRow;
    cellEnd = rows.at(gradeRowIndex + 1).absoluteStart + cellEndInRow;
    return true;
}

bool insertCommentRowAfterGradeRow(const QString &xml, int &insertPos, QString &rowPrefix, QString &cellPrefix)
{
    static const QRegularExpression tablePattern(QStringLiteral("<w:tbl[\\s>][\\s\\S]*?</w:tbl>"));
    QRegularExpressionMatch lastTableMatch;
    auto tableIt = tablePattern.globalMatch(xml);
    while (tableIt.hasNext()) {
        lastTableMatch = tableIt.next();
    }
    if (!lastTableMatch.hasMatch()) {
        return false;
    }

    const QString tableXml = lastTableMatch.captured(0);
    const int tableOffset = lastTableMatch.capturedStart(0);

    static const QRegularExpression rowPattern(QStringLiteral("<w:tr[\\s>][\\s\\S]*?</w:tr>"));
    struct RowInfo
    {
        QString xml;
        int absoluteStart = 0;
        int length = 0;
    };
    QList<RowInfo> rows;
    auto rowIt = rowPattern.globalMatch(tableXml);
    while (rowIt.hasNext()) {
        const auto rowMatch = rowIt.next();
        rows.append({rowMatch.captured(0), tableOffset + rowMatch.capturedStart(0), rowMatch.capturedLength()});
    }

    int gradeRowIndex = -1;
    for (int i = 0; i < rows.size(); ++i) {
        if (isGradeScoreRow(rows.at(i).xml)) {
            gradeRowIndex = i;
            break;
        }
    }
    if (gradeRowIndex < 0) {
        return false;
    }

    const QString &templateRow =
        gradeRowIndex + 1 < rows.size() ? rows.at(gradeRowIndex + 1).xml : rows.last().xml;

    static const QRegularExpression trPrPattern(
        QStringLiteral("^(<w:tr[^>]*>)(\\s*<w:trPr>[\\s\\S]*?</w:trPr>)"));
    const auto trMatch = trPrPattern.match(templateRow);
    if (trMatch.hasMatch()) {
        rowPrefix = trMatch.captured(1) + trMatch.captured(2);
    } else {
        static const QRegularExpression trOpenPattern(QStringLiteral("^(<w:tr[^>]*>)"));
        const auto trOpenMatch = trOpenPattern.match(templateRow);
        rowPrefix = trOpenMatch.hasMatch() ? trOpenMatch.captured(1) : QStringLiteral("<w:tr>");
    }

    int cellStartInRow = 0;
    int cellEndInRow = 0;
    if (!lastCellRangeInRow(templateRow, cellStartInRow, cellEndInRow, cellPrefix)) {
        cellPrefix = QStringLiteral(
            "<w:tc><w:tcPr><w:tcW w:w=\"9281\" w:type=\"dxa\"/>"
            "<w:gridSpan w:val=\"2\"/><w:vAlign w:val=\"top\"/></w:tcPr>");
    }

    insertPos = rows.at(gradeRowIndex).absoluteStart + rows.at(gradeRowIndex).length;
    return true;
}

bool replaceCommentTableCell(QString &xml, const QString &cellContent, bool preferCommentLabel)
{
    int cellStart = -1;
    int cellEnd = -1;
    QString cellPrefix;

    if (locateCommentCellAfterGradeRow(xml, cellStart, cellEnd, cellPrefix)
        || (preferCommentLabel && locateCommentTableCellRange(xml, cellStart, cellEnd, cellPrefix))) {
        const QString newCell = cellPrefix + cellContent + QStringLiteral("</w:tc>");
        xml = xml.left(cellStart) + newCell + xml.mid(cellEnd);
        return true;
    }

    int insertPos = -1;
    QString rowPrefix;
    if (insertCommentRowAfterGradeRow(xml, insertPos, rowPrefix, cellPrefix)) {
        const QString newRow =
            rowPrefix + cellPrefix + cellContent + QStringLiteral("</w:tc></w:tr>");
        xml = xml.left(insertPos) + newRow + xml.mid(insertPos);
        return true;
    }

    return false;
}

bool replaceTeacherFieldContent(QString &xml, const QString &teacherName)
{
    const QStringList labels = {QStringLiteral("指导教师："), QStringLiteral("指导老师：")};
    for (const QString &label : labels) {
        const QRegularExpression pattern(
            QStringLiteral("(<w:t[^>]*>%1</w:t></w:r>)([\\s\\S]*?)(<w:r[\\s\\S]*?<w:t[^>]*>\\s*日期：)")
                .arg(QRegularExpression::escape(label)));
        const auto match = pattern.match(xml);
        if (match.hasMatch()) {
            xml = xml.left(match.capturedStart(2)) + makeTextRunXml(teacherName) + xml.mid(match.capturedEnd(2));
            return true;
        }

        const QRegularExpression fieldPattern(
            QStringLiteral("(<w:t[^>]*>%1</w:t></w:r>)([\\s\\S]*?)(</w:tc>|</w:p>)")
                .arg(QRegularExpression::escape(label)));
        const auto fieldMatch = fieldPattern.match(xml);
        if (fieldMatch.hasMatch()) {
            xml = xml.left(fieldMatch.capturedStart(2)) + makeTextRunXml(teacherName)
                  + xml.mid(fieldMatch.capturedEnd(2));
            return true;
        }
    }

    return false;
}

DocxLayoutKind detectDocxLayout(const QString &xml)
{
    if (xml.contains(QStringLiteral("批阅人")) || xml.contains(QStringLiteral("批 阅 人"))) {
        return DocxLayoutKind::ReviewTable;
    }
    return DocxLayoutKind::Classic;
}

QString extractNextTableCellValue(const QString &xml, const QString &label)
{
    const QRegularExpression pattern(
        QStringLiteral("<w:t[^>]*>%1</w:t></w:r>[\\s\\S]*?</w:tc>\\s*<w:tc>[\\s\\S]*?</w:p>")
            .arg(QRegularExpression::escape(label)));
    const auto match = pattern.match(xml);
    if (!match.hasMatch()) {
        return {};
    }

    const QString fragment = match.captured(0);
    static const QRegularExpression textPattern(QStringLiteral("<w:t[^>]*>([^<]*)</w:t>"));
    QString value;
    auto it = textPattern.globalMatch(fragment);
    bool skippedLabel = false;
    while (it.hasNext()) {
        const QString text = it.next().captured(1).trimmed();
        if (!skippedLabel) {
            skippedLabel = true;
            continue;
        }
        if (!text.isEmpty()) {
            value += text;
        }
    }
    return value.trimmed();
}

bool replaceNextTableCellContent(QString &xml, const QString &label, const QString &value)
{
    const QRegularExpression pattern(
        QStringLiteral("(<w:t[^>]*>%1</w:t></w:r>[\\s\\S]*?</w:tc>\\s*<w:tc>[\\s\\S]*?<w:p(?:[^>]*)>)([\\s\\S]*?)(</w:p>)")
            .arg(QRegularExpression::escape(label)));
    const auto match = pattern.match(xml);
    if (!match.hasMatch()) {
        return false;
    }

    const QString paragraphInner = match.captured(2);
    static const QRegularExpression pPrPattern(QStringLiteral("^\\s*(<w:pPr>[\\s\\S]*?</w:pPr>)"));
    const auto pPrMatch = pPrPattern.match(paragraphInner);
    const QString pPr = pPrMatch.hasMatch() ? pPrMatch.captured(1) : QString();
    const QString newInner = pPr + makeTextRunXml(value);
    xml = xml.left(match.capturedStart(2)) + newInner + xml.mid(match.capturedEnd(2));
    return true;
}

bool isBlankTableRowInner(const QString &rowInner)
{
    static const QRegularExpression textPattern(QStringLiteral("<w:t[^>]*>\\s*[^\\s<][^<]*</w:t>"));
    if (textPattern.match(rowInner).hasMatch()) {
        return false;
    }
    return !rowInner.contains(QStringLiteral("<w:drawing"));
}

bool isLoneScoreRowInner(const QString &rowInner)
{
    static const QRegularExpression loneScorePattern(
        QStringLiteral("^[\\s\\S]*?<w:t[^>]*>\\s*\\d{1,3}\\s*</w:t>[\\s\\S]*?$"));
    return loneScorePattern.match(rowInner.trimmed()).hasMatch();
}

void removeBlankRowsImmediatelyBeforeReviewer(QString &xml)
{
    while (true) {
        static const QRegularExpression reviewerPattern(
            QStringLiteral("(<w:tr(?:[^>]*)>[\\s\\S]*?<w:t[^>]*>\\s*批阅人)"));
        const auto reviewerMatch = reviewerPattern.match(xml);
        if (!reviewerMatch.hasMatch()) {
            return;
        }

        const int reviewerRowStart = reviewerMatch.capturedStart(1);
        const QString prefix = xml.left(reviewerRowStart);

        static const QRegularExpression lastRowPattern(
            QStringLiteral("(<w:tr(?:[^>]*)>([\\s\\S]*?)</w:tr>)(\\s*)$"));
        const auto rowMatch = lastRowPattern.match(prefix);
        if (!rowMatch.hasMatch() || !isBlankTableRowInner(rowMatch.captured(2))) {
            return;
        }

        xml = xml.left(rowMatch.capturedStart(1)) + rowMatch.captured(3) + xml.mid(reviewerRowStart);
    }
}

void removeMisplacedScoreRowAfterGradeHeader(QString &xml)
{
    static const QRegularExpression misplacedRowPattern(
        QStringLiteral("(实验[（(]践[）)]成绩[\\s\\S]*?</w:tr>\\s*)(<w:tr(?:[^>]*)>[\\s\\S]*?</w:tr>)"));
    const auto misplacedMatch = misplacedRowPattern.match(xml);
    if (!misplacedMatch.hasMatch()) {
        return;
    }

    static const QRegularExpression innerPattern(QStringLiteral("<w:tr[^>]*>([\\s\\S]*?)</w:tr>"));
    const auto innerMatch = innerPattern.match(misplacedMatch.captured(2));
    if (!innerMatch.hasMatch()) {
        return;
    }

    if (!isLoneScoreRowInner(innerMatch.captured(1))) {
        return;
    }

    xml = xml.left(misplacedMatch.capturedStart(2)) + xml.mid(misplacedMatch.capturedEnd(2));
}

QString extractReviewTableCommentText(const QString &xml)
{
    static const QRegularExpression rowPattern(
        QStringLiteral("实验[（(]践[）)]成绩[\\s\\S]*?</w:tr>\\s*<w:tr(?:[^>]*)>([\\s\\S]*?)</w:tr>\\s*<w:tr(?:[^>]*)>[\\s\\S]*?批阅人"));
    const auto match = rowPattern.match(xml);
    if (!match.hasMatch()) {
        return {};
    }

    const QString rowInner = match.captured(1);
    if (isLoneScoreRowInner(rowInner)) {
        static const QRegularExpression fallbackPattern(
            QStringLiteral("实验[（(]践[）)]成绩[\\s\\S]*?</w:tr>\\s*<w:tr(?:[^>]*)>[\\s\\S]*?</w:tr>\\s*<w:tr(?:[^>]*)>([\\s\\S]*?)</w:tr>\\s*<w:tr(?:[^>]*)>[\\s\\S]*?批阅人"));
        const auto fallbackMatch = fallbackPattern.match(xml);
        if (!fallbackMatch.hasMatch()) {
            return {};
        }
        static const QRegularExpression textPattern(QStringLiteral("<w:t[^>]*>([^<]*)</w:t>"));
        QString value;
        auto it = textPattern.globalMatch(fallbackMatch.captured(1));
        while (it.hasNext()) {
            value += it.next().captured(1);
        }
        return value.trimmed();
    }

    static const QRegularExpression textPattern(QStringLiteral("<w:t[^>]*>([^<]*)</w:t>"));
    QString value;
    auto it = textPattern.globalMatch(rowInner);
    while (it.hasNext()) {
        value += it.next().captured(1);
    }
    return value.trimmed();
}

bool writeReviewTableScore(QString &xml, int score)
{
    if (!writeGradeScoreCell(xml, score)) {
        return false;
    }

    removeMisplacedScoreRowAfterGradeHeader(xml);
    removeBlankRowsImmediatelyBeforeReviewer(xml);
    return true;
}

bool writeGradeScoreCellByRow(QString &xml, int score)
{
    static const QRegularExpression tablePattern(QStringLiteral("<w:tbl[\\s>][\\s\\S]*?</w:tbl>"));
    QRegularExpressionMatch lastTableMatch;
    auto tableIt = tablePattern.globalMatch(xml);
    while (tableIt.hasNext()) {
        lastTableMatch = tableIt.next();
    }
    if (!lastTableMatch.hasMatch()) {
        return false;
    }

    const QString tableXml = lastTableMatch.captured(0);
    const int tableOffset = lastTableMatch.capturedStart(0);

    static const QRegularExpression rowPattern(QStringLiteral("<w:tr[\\s>][\\s\\S]*?</w:tr>"));
    struct RowInfo
    {
        QString xml;
        int absoluteStart = 0;
    };
    QList<RowInfo> rows;
    auto rowIt = rowPattern.globalMatch(tableXml);
    while (rowIt.hasNext()) {
        const auto rowMatch = rowIt.next();
        rows.append({rowMatch.captured(0), tableOffset + rowMatch.capturedStart(0)});
    }

    int gradeRowIndex = -1;
    for (int i = 0; i < rows.size(); ++i) {
        if (isGradeScoreRow(rows.at(i).xml)) {
            gradeRowIndex = i;
            break;
        }
    }
    if (gradeRowIndex < 0) {
        return false;
    }

    int cellStartInRow = 0;
    int cellEndInRow = 0;
    QString cellPrefix;
    if (!lastCellRangeInRow(rows.at(gradeRowIndex).xml, cellStartInRow, cellEndInRow, cellPrefix)) {
        return false;
    }

    const int cellStart = rows.at(gradeRowIndex).absoluteStart + cellStartInRow;
    const int cellEnd = rows.at(gradeRowIndex).absoluteStart + cellEndInRow;
    const QString cellXml = xml.mid(cellStart, cellEnd - cellStart);

    static const QRegularExpression paragraphPattern(
        QStringLiteral("(<w:p(?:[^>]*)>)([\\s\\S]*?)(</w:p>)"));
    const auto paragraphMatch = paragraphPattern.match(cellXml);
    if (!paragraphMatch.hasMatch()) {
        return false;
    }

    const QString paragraphInner = paragraphMatch.captured(2);
    const QString scoreText = QString::number(score);

    QString newParagraphInner;
    static const QRegularExpression existingTextPattern(
        QStringLiteral("(<w:t[^>]*>)([^<]*)(</w:t>)"));
    const auto textMatch = existingTextPattern.match(paragraphInner);
    if (textMatch.hasMatch()) {
        newParagraphInner = paragraphInner.left(textMatch.capturedStart(2)) + scoreText
                            + paragraphInner.mid(textMatch.capturedEnd(2));
    } else {
        static const QRegularExpression pPrPattern(QStringLiteral("^\\s*(<w:pPr>[\\s\\S]*?</w:pPr>)"));
        const auto pPrMatch = pPrPattern.match(paragraphInner);
        const QString pPr = pPrMatch.hasMatch() ? pPrMatch.captured(1) : QString();
        newParagraphInner = pPr + makeTextRunXml(scoreText);
    }

    const QString newParagraph =
        paragraphMatch.captured(1) + newParagraphInner + paragraphMatch.captured(3);
    const QString newCell = cellXml.left(paragraphMatch.capturedStart(0)) + newParagraph
                            + cellXml.mid(paragraphMatch.capturedEnd(0));
    xml = xml.left(cellStart) + newCell + xml.mid(cellEnd);
    return true;
}

bool writeGradeScoreCell(QString &xml, int score)
{
    const QString scoreText = QString::number(score);

    static const QRegularExpression adjacentCellPattern(
        QStringLiteral("(实验[（(]践[）)]成绩</w:t></w:r>[\\s\\S]*?</w:tc>\\s*<w:tc>[\\s\\S]*?<w:p(?:[^>]*)>)([\\s\\S]*?)(</w:p>)"));
    auto match = adjacentCellPattern.match(xml);
    if (match.hasMatch()) {
        const QString cellInner = match.captured(2);
        static const QRegularExpression pPrPattern(QStringLiteral("^\\s*(<w:pPr>[\\s\\S]*?</w:pPr>)"));
        const auto pPrMatch = pPrPattern.match(cellInner);
        const QString pPr = pPrMatch.hasMatch() ? pPrMatch.captured(1) : QString();
        const QString newCellInner = pPr + makeTextRunXml(scoreText);
        xml = xml.left(match.capturedStart(2)) + newCellInner + xml.mid(match.capturedEnd(2));
        return true;
    }

    static const QRegularExpression primaryPattern(
        QStringLiteral("(实验[（(]践[）)]成绩</w:t></w:r>[\\s\\S]*?</w:tc>\\s*<w:tc>[\\s\\S]*?<w:t[^>]*>)([^<]*)(</w:t>)"));
    match = primaryPattern.match(xml);
    if (match.hasMatch()) {
        xml = xml.left(match.capturedStart(2)) + scoreText + xml.mid(match.capturedEnd(2));
        return true;
    }

    return writeGradeScoreCellByRow(xml, score);
}

bool writeReviewTableComment(QString &xml,
                             const QString &comment,
                             const CommentFontStyle &style,
                             const QString &extraParagraphXml)
{
    static const QRegularExpression rowPattern(
        QStringLiteral("(实验[（(]践[）)]成绩[\\s\\S]*?</w:tr>\\s*<w:tr(?:[^>]*)>)([\\s\\S]*?)(</w:tr>\\s*<w:tr(?:[^>]*)>[\\s\\S]*?批阅人)"));
    const auto match = rowPattern.match(xml);
    if (!match.hasMatch()) {
        return false;
    }

    int commentRowStart = match.capturedStart(2);
    int commentRowEnd = match.capturedEnd(2);
    QString rowInner = match.captured(2);

    if (isLoneScoreRowInner(rowInner)) {
        static const QRegularExpression fallbackPattern(
            QStringLiteral("(实验[（(]践[）)]成绩[\\s\\S]*?</w:tr>\\s*<w:tr(?:[^>]*)>[\\s\\S]*?</w:tr>\\s*<w:tr(?:[^>]*)>)([\\s\\S]*?)(</w:tr>\\s*<w:tr(?:[^>]*)>[\\s\\S]*?批阅人)"));
        const auto fallbackMatch = fallbackPattern.match(xml);
        if (!fallbackMatch.hasMatch()) {
            return false;
        }
        commentRowStart = fallbackMatch.capturedStart(2);
        commentRowEnd = fallbackMatch.capturedEnd(2);
        rowInner = fallbackMatch.captured(2);
    }

    static const QRegularExpression paragraphPattern(
        QStringLiteral("(<w:p(?:[^>]*)>)([\\s\\S]*?)(</w:p>)"));
    const auto paragraphMatch = paragraphPattern.match(rowInner);
    if (!paragraphMatch.hasMatch()) {
        return false;
    }

    const QString paragraphInner = paragraphMatch.captured(2);
    static const QRegularExpression pPrPattern(QStringLiteral("^\\s*(<w:pPr>[\\s\\S]*?</w:pPr>)"));
    const auto pPrMatch = pPrPattern.match(paragraphInner);
    const QString pPr = pPrMatch.hasMatch() ? pPrMatch.captured(1) : QString();
    const QString commentRun = makeTextRunXml(comment, style.family, style.sizePt);
    const QString newRowInner = rowInner.left(paragraphMatch.capturedStart(2)) + pPr + commentRun + extraParagraphXml
                                + rowInner.mid(paragraphMatch.capturedEnd(2));
    xml = xml.left(commentRowStart) + newRowInner + xml.mid(commentRowEnd);

    removeBlankRowsImmediatelyBeforeReviewer(xml);
    return true;
}

} // namespace

bool DocxHandler::writeTeacherAndDate(const QString &filePath,
                                      const QString &teacherName,
                                      const QString &experimentDate,
                                      QString &error)
{
    if (teacherName.trimmed().isEmpty() && experimentDate.trimmed().isEmpty()) {
        return true;
    }

    QString xml = readDocumentXml(filePath, error);
    if (xml.isEmpty()) {
        return false;
    }

    if (detectDocxLayout(xml) == DocxLayoutKind::ReviewTable) {
        bool wroteAny = false;
        if (!teacherName.trimmed().isEmpty()) {
            if (!replaceNextTableCellContent(xml, QStringLiteral("批阅人："), teacherName.trimmed())) {
                error = QStringLiteral("未在文档中找到“批阅人”栏");
                return false;
            }
            wroteAny = true;
        }
        if (!experimentDate.trimmed().isEmpty()) {
            if (!replaceNextTableCellContent(xml,
                                             QStringLiteral("批阅日期："),
                                             formatExperimentDateDisplay(experimentDate))) {
                error = QStringLiteral("未在文档中找到“批阅日期”栏");
                return false;
            }
            wroteAny = true;
        }
        if (!wroteAny) {
            return true;
        }
        removeBlankRowsImmediatelyBeforeReviewer(xml);
        return writeDocumentXml(filePath, xml, error);
    }

    if (teacherName.trimmed().isEmpty()) {
        return true;
    }

    if (!replaceTeacherFieldContent(xml, teacherName.trimmed())) {
        return true;
    }

    return writeDocumentXml(filePath, xml, error);
}

bool DocxHandler::extractScore(const QString &filePath, int &score, QString &error)
{
    const QString xml = readDocumentXml(filePath, error);
    if (xml.isEmpty()) {
        return false;
    }

    QRegularExpression scorePattern;
    if (detectDocxLayout(xml) == DocxLayoutKind::ReviewTable) {
        scorePattern.setPattern(
            QStringLiteral("实验[（(]践[）)]成绩</w:t>[\\s\\S]*?</w:tc>\\s*<w:tc>[\\s\\S]*?<w:t[^>]*>\\s*(\\d{1,3})\\s*</w:t>"));
    } else {
        scorePattern.setPattern(
            QStringLiteral("实验[（(]践[）)]成绩</w:t>[\\s\\S]*?<w:t[^>]*>\\s*(\\d{1,3})\\s*</w:t>"));
    }

    auto match = scorePattern.match(xml);
    if (!match.hasMatch() && detectDocxLayout(xml) == DocxLayoutKind::ReviewTable) {
        scorePattern.setPattern(
            QStringLiteral("实验[（(]践[）)]成绩[\\s\\S]*?</w:tr>\\s*<w:tr(?:[^>]*)>[\\s\\S]*?<w:t[^>]*>\\s*(\\d{1,3})\\s*</w:t>"));
        match = scorePattern.match(xml);
    }
    if (!match.hasMatch()) {
        static const QRegularExpression fallbackPattern(
            QStringLiteral("成绩</w:t>[\\s\\S]*?<w:t[^>]*>\\s*(\\d{1,3})\\s*</w:t>"));
        match = fallbackPattern.match(xml);
    }

    if (!match.hasMatch()) {
        error = QStringLiteral("未在文档中找到成绩");
        return false;
    }

    bool ok = false;
    score = match.captured(1).toInt(&ok);
    if (!ok || score < 0 || score > 100) {
        error = QStringLiteral("成绩格式无效：%1").arg(match.captured(1));
        return false;
    }

    return true;
}

bool DocxHandler::writeScore(const QString &filePath, int score, QString &error)
{
    if (score < 0 || score > 100) {
        error = QStringLiteral("成绩必须在 0~100 之间");
        return false;
    }

    QString xml = readDocumentXml(filePath, error);
    if (xml.isEmpty()) {
        return false;
    }

    if (detectDocxLayout(xml) == DocxLayoutKind::ReviewTable) {
        if (!writeReviewTableScore(xml, score)) {
            error = QStringLiteral("未在文档中找到“实验（践）成绩”栏");
            return false;
        }
        return writeDocumentXml(filePath, xml, error);
    }

    if (!writeGradeScoreCell(xml, score)) {
        error = QStringLiteral("未在文档中找到“实验（践）成绩”栏");
        return false;
    }

    return writeDocumentXml(filePath, xml, error);
}

bool DocxHandler::writeComment(const QString &filePath,
                               const QString &comment,
                               QString &error,
                               const CommentFontStyle &style,
                               const TeacherSignatureOptions &signature,
                               const QString &experimentDate,
                               QString *signatureNote)
{
    QString xml = readDocumentXml(filePath, error);
    if (xml.isEmpty()) {
        return false;
    }

    const bool reviewTableLayout = detectDocxLayout(xml) == DocxLayoutKind::ReviewTable;

    if (reviewTableLayout) {
        QString extraParagraphXml;
        const bool wantsSignature = signature.enabled && !signature.imagePath.trimmed().isEmpty();
        PreparedSignatureAssets assets;
        QString signatureError;
        const bool hasSignatureAssets =
            wantsSignature && prepareSignatureAssets(filePath, signature, assets, signatureError);
        if (hasSignatureAssets) {
            extraParagraphXml = assets.drawingParagraphXml;
        } else if (wantsSignature && signatureNote) {
            *signatureNote = QStringLiteral("评语已写入，但签名未附加：%1").arg(signatureError);
        }

        if (!writeReviewTableComment(xml, comment, style, extraParagraphXml)) {
            const QString cellContent = buildCommentCellContent(comment, style, extraParagraphXml);
            if (!replaceCommentTableCell(xml, cellContent, true)) {
                error = QStringLiteral("未在文档中找到评语栏（批阅表格）");
                return false;
            }
        }

        if (hasSignatureAssets) {
            QHash<QString, QByteArray> patchedEntries;
            patchedEntries.insert(QLatin1String(kDocumentEntry), xml.toUtf8());
            patchedEntries.insert(QLatin1String(kDocumentRelsEntry), assets.relsXml.toUtf8());
            patchedEntries.insert(QLatin1String(kContentTypesEntry), assets.contentTypesXml.toUtf8());

            QList<QPair<QString, QByteArray>> newEntries;
            newEntries.append({assets.mediaZipPath, assets.imageBytes});

            if (replaceDocxEntries(filePath, patchedEntries, newEntries, error)) {
                return true;
            }

            if (signatureNote) {
                *signatureNote = QStringLiteral("评语已写入，但签名附加失败：%1").arg(error);
            }
            error.clear();
        }

        return writeDocumentXml(filePath, xml, error);
    }

    QString trailingBlocks;
    const bool wantsSignature = signature.enabled && !signature.imagePath.trimmed().isEmpty();
    PreparedSignatureAssets assets;
    QString signatureError;
    const bool hasSignatureAssets =
        wantsSignature && prepareSignatureAssets(filePath, signature, assets, signatureError);
    if (hasSignatureAssets) {
        trailingBlocks += assets.drawingParagraphXml;
    } else if (wantsSignature && signatureNote) {
        *signatureNote = QStringLiteral("评语已写入，但签名未附加：%1").arg(signatureError);
    }

    if (!experimentDate.trimmed().isEmpty()) {
        trailingBlocks += makeRightAlignedParagraph(formatExperimentDateDisplay(experimentDate.trimmed()),
                                                    style.family, style.sizePt);
    }

    const QString cellContent = buildCommentCellContent(comment, style, trailingBlocks);
    if (replaceCommentTableCell(xml, cellContent, true)) {
        if (hasSignatureAssets) {
            QHash<QString, QByteArray> patchedEntries;
            patchedEntries.insert(QLatin1String(kDocumentEntry), xml.toUtf8());
            patchedEntries.insert(QLatin1String(kDocumentRelsEntry), assets.relsXml.toUtf8());
            patchedEntries.insert(QLatin1String(kContentTypesEntry), assets.contentTypesXml.toUtf8());

            QList<QPair<QString, QByteArray>> newEntries;
            newEntries.append({assets.mediaZipPath, assets.imageBytes});

            if (replaceDocxEntries(filePath, patchedEntries, newEntries, error)) {
                return true;
            }

            if (signatureNote) {
                *signatureNote = QStringLiteral("评语已写入，但签名附加失败：%1").arg(error);
            }
            error.clear();
        }

        return writeDocumentXml(filePath, xml, error);
    }

    static const QRegularExpression commentPattern(
        QStringLiteral("(<w:t[^>]*>教师评语：</w:t></w:r>)([\\s\\S]*?)(</w:p>)"));
    const auto match = commentPattern.match(xml);
    if (!match.hasMatch()) {
        error = QStringLiteral("未在文档中找到“教师评语”栏");
        return false;
    }

    const int contentStart = match.capturedStart(2);
    const int contentEnd = match.capturedEnd(2);
    const int paragraphEnd = match.capturedEnd(3);

    const QString commentBody = makeTextRun(comment, style.family, style.sizePt);

    const auto buildCommentXml = [&](const QString &blocks) {
        return xml.left(contentStart) + commentBody + QStringLiteral("</w:p>") + blocks + xml.mid(paragraphEnd);
    };

    if (!trailingBlocks.isEmpty()) {
        if (hasSignatureAssets) {
            const QString newXml = buildCommentXml(trailingBlocks);

            QHash<QString, QByteArray> patchedEntries;
            patchedEntries.insert(QLatin1String(kDocumentEntry), newXml.toUtf8());
            patchedEntries.insert(QLatin1String(kDocumentRelsEntry), assets.relsXml.toUtf8());
            patchedEntries.insert(QLatin1String(kContentTypesEntry), assets.contentTypesXml.toUtf8());

            QList<QPair<QString, QByteArray>> newEntries;
            newEntries.append({assets.mediaZipPath, assets.imageBytes});

            if (replaceDocxEntries(filePath, patchedEntries, newEntries, error)) {
                return true;
            }

            if (signatureNote) {
                *signatureNote = QStringLiteral("评语已写入，但签名附加失败：%1").arg(error);
            }

            trailingBlocks.remove(assets.drawingParagraphXml);
        }

        error.clear();
        return writeDocumentXml(filePath, buildCommentXml(trailingBlocks), error);
    }

    const QString newXml = xml.left(contentStart) + commentBody + xml.mid(contentEnd);
    error.clear();
    return writeDocumentXml(filePath, newXml, error);
}
