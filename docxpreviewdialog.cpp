#include "docxpreviewdialog.h"

#include "docxhandler.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QUrl>
#include <QVBoxLayout>

DocxPreviewDialog::DocxPreviewDialog(const QFileInfoList &files, QWidget *parent)
    : QDialog(parent)
    , m_files(files)
{
    setObjectName(QStringLiteral("previewDialog"));
    setWindowTitle(QStringLiteral("实验报告预览"));
    resize(920, 620);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 18, 18, 18);
    root->setSpacing(12);

    auto *splitter = new QSplitter(Qt::Horizontal, this);

    auto *leftPanel = new QWidget(splitter);
    auto *leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(8);
    auto *listTitle = new QLabel(QStringLiteral("文件列表"), leftPanel);
    listTitle->setObjectName(QStringLiteral("sectionTitle"));
    leftLayout->addWidget(listTitle);
    m_fileList = new QListWidget(leftPanel);
    m_fileList->setObjectName(QStringLiteral("previewFileList"));
    for (const QFileInfo &fileInfo : m_files) {
        m_fileList->addItem(fileInfo.fileName());
    }
    leftLayout->addWidget(m_fileList, 1);

    auto *rightPanel = new QWidget(splitter);
    auto *rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(8);
    auto *previewTitle = new QLabel(QStringLiteral("报告内容预览"), rightPanel);
    previewTitle->setObjectName(QStringLiteral("sectionTitle"));
    rightLayout->addWidget(previewTitle);
    m_metaLabel = new QLabel(rightPanel);
    m_metaLabel->setObjectName(QStringLiteral("previewMeta"));
    m_metaLabel->setWordWrap(true);
    rightLayout->addWidget(m_metaLabel);
    m_previewEdit = new QPlainTextEdit(rightPanel);
    m_previewEdit->setObjectName(QStringLiteral("previewEdit"));
    m_previewEdit->setReadOnly(true);
    rightLayout->addWidget(m_previewEdit, 1);

    splitter->addWidget(leftPanel);
    splitter->addWidget(rightPanel);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);
    root->addWidget(splitter, 1);

    auto *buttonRow = new QHBoxLayout();
    buttonRow->addStretch();
    auto *openButton = new QPushButton(QStringLiteral("用系统默认程序打开"), this);
    openButton->setObjectName(QStringLiteral("smallButton"));
    auto *closeButton = new QPushButton(QStringLiteral("关闭"), this);
    closeButton->setObjectName(QStringLiteral("smallButton"));
    buttonRow->addWidget(openButton);
    buttonRow->addWidget(closeButton);
    root->addLayout(buttonRow);

    connect(m_fileList, &QListWidget::currentRowChanged, this, [this]() { showSelectedFile(); });
    connect(openButton, &QPushButton::clicked, this, &DocxPreviewDialog::openSelectedFile);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);

    if (m_fileList->count() > 0) {
        m_fileList->setCurrentRow(0);
    } else {
        m_metaLabel->setText(QStringLiteral("没有可预览的文件"));
    }
}

void DocxPreviewDialog::showSelectedFile()
{
    const int row = m_fileList->currentRow();
    if (row < 0 || row >= m_files.size()) {
        return;
    }
    displayReport(m_files.at(row).absoluteFilePath());
}

void DocxPreviewDialog::displayReport(const QString &filePath)
{
    DocxReportInfo info;
    QString error;
    if (!DocxHandler::readReportInfo(filePath, info, error)) {
        m_metaLabel->setText(QStringLiteral("读取失败：%1").arg(error));
        m_previewEdit->clear();
        return;
    }

    QString meta = QStringLiteral("文件：%1").arg(QFileInfo(filePath).fileName());
    if (!info.studentName.isEmpty()) {
        meta += QStringLiteral("\n姓名：%1").arg(info.studentName);
    }
    if (!info.studentId.isEmpty()) {
        meta += QStringLiteral("\n学号：%1").arg(info.studentId);
    }
    if (!info.className.isEmpty()) {
        meta += QStringLiteral("\n班级：%1").arg(info.className);
    }
    if (!info.experimentDate.isEmpty()) {
        meta += QStringLiteral("\n实验日期：%1").arg(info.experimentDate);
    }
    if (!info.teacherName.isEmpty()) {
        meta += QStringLiteral("\n指导教师：%1").arg(info.teacherName);
    }
    if (info.hasScore) {
        meta += QStringLiteral("\n实验成绩：%1 分").arg(info.score);
    }
    if (!info.comment.isEmpty()) {
        meta += QStringLiteral("\n已有评语：%1").arg(info.comment);
    }
    m_metaLabel->setText(meta);

    QString preview = info.previewText;
    if (preview.length() > 6000) {
        preview = preview.left(6000) + QStringLiteral("\n\n……（内容过长，已截断显示）");
    }
    m_previewEdit->setPlainText(preview);
}

void DocxPreviewDialog::openSelectedFile()
{
    const int row = m_fileList->currentRow();
    if (row < 0 || row >= m_files.size()) {
        return;
    }
    const QString path = m_files.at(row).absoluteFilePath();
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        QMessageBox::warning(this, QStringLiteral("打开失败"), QStringLiteral("无法用系统默认程序打开该文件"));
    }
}
