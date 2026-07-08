#ifndef DOCXPREVIEWDIALOG_H
#define DOCXPREVIEWDIALOG_H

#include <QDialog>
#include <QFileInfoList>

class QListWidget;
class QPlainTextEdit;
class QLabel;

class DocxPreviewDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DocxPreviewDialog(const QFileInfoList &files, QWidget *parent = nullptr);

private slots:
    void showSelectedFile();
    void openSelectedFile();

private:
    void displayReport(const QString &filePath);

    QFileInfoList m_files;
    QListWidget *m_fileList;
    QLabel *m_metaLabel;
    QPlainTextEdit *m_previewEdit;
};

#endif // DOCXPREVIEWDIALOG_H
