#ifndef DOCXHANDLER_H
#define DOCXHANDLER_H

#include <QByteArray>
#include <QString>
#include <QVector>

struct DocxReportInfo
{
    int score = -1;
    bool hasScore = false;
    QString studentName;
    QString studentId;
    QString className;
    QString experimentName;
    QString experimentDate;
    QString teacherName;
    QString comment;
    QString previewText;
};

struct CommentFontStyle
{
    QString family = QStringLiteral("宋体");
    int sizePt = 14;
};

struct DocxPreviewImage
{
    QString name;
    QByteArray data;
};

struct TeacherSignatureOptions
{
    QString imagePath;
    bool enabled = false;
    int heightPt = 48;
};

class DocxHandler
{
public:
    static bool extractScore(const QString &filePath, int &score, QString &error);
    static bool readReportInfo(const QString &filePath, DocxReportInfo &info, QString &error);
    static QVector<DocxPreviewImage> extractPreviewImages(const QString &filePath, QString &error);
    static bool writeComment(const QString &filePath,
                             const QString &comment,
                             QString &error,
                             const CommentFontStyle &style = CommentFontStyle(),
                             const TeacherSignatureOptions &signature = TeacherSignatureOptions(),
                             const QString &experimentDate = QString(),
                             QString *signatureNote = nullptr);
    static bool writeScore(const QString &filePath, int score, QString &error);
    static bool writeTeacherAndDate(const QString &filePath,
                                    const QString &teacherName,
                                    const QString &experimentDate,
                                    QString &error);
    static QString buildAutoPromptFromReport(const DocxReportInfo &info);

private:
    static QString readDocumentXml(const QString &filePath, QString &error);
    static bool writeDocumentXml(const QString &filePath, const QString &xml, QString &error);
    static QString escapeXml(const QString &text);
    static QString extractFieldAfterLabel(const QString &xml, const QString &label);
    static QString extractPlainText(const QString &xml);
    static QString formatPreviewText(const QString &xml);
    static QString makeTextRun(const QString &text,
                               const QString &fontFamily = QStringLiteral("宋体"),
                               int fontSizePt = 14);
    static bool replaceFieldContent(QString &xml, const QString &label, const QString &value);
};

#endif // DOCXHANDLER_H
