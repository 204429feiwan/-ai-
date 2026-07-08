#include "commentreviewdialog.h"

#include "mainwindow.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

QPushButton *createBatchControlButton(const QString &text, QWidget *parent)
{
    auto *button = new QPushButton(text, parent);
    button->setObjectName(QStringLiteral("batchControlButton"));
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

} // namespace

CommentReviewDialog::CommentReviewDialog(const QString &fileName,
                                         int score,
                                         const QString &comment,
                                         QWidget *parent,
                                         bool showBatchControls,
                                         bool aiScored)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("reviewDialog"));
    setWindowTitle(QStringLiteral("评语预览"));
    setModal(true);
    resize(560, showBatchControls ? 468 : 420);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 18, 18, 18);
    root->setSpacing(14);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("reviewCard"));
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(15, 15, 15, 15);
    cardLayout->setSpacing(10);

    auto *fileLabel = new QLabel(QStringLiteral("文件：%1").arg(fileName), card);
    fileLabel->setObjectName(QStringLiteral("paramTitle"));
    auto *scoreLabel = new QLabel(
        aiScored ? QStringLiteral("成绩：%1 分（AI 多维度评分，可下方确认评语）").arg(score)
                 : QStringLiteral("成绩：%1 分").arg(score),
        card);
    scoreLabel->setObjectName(QStringLiteral("paramDesc"));
    auto *hintLabel = new QLabel(QStringLiteral("请确认评语内容，可手动修改后再写入文档。"), card);
    hintLabel->setObjectName(QStringLiteral("cardHint"));

    m_commentEdit = new QPlainTextEdit(card);
    m_commentEdit->setObjectName(QStringLiteral("reviewCommentEdit"));
    m_commentEdit->setPlainText(comment);
    m_commentEdit->setMinimumHeight(200);

    cardLayout->addWidget(fileLabel);
    cardLayout->addWidget(scoreLabel);
    cardLayout->addWidget(hintLabel);
    cardLayout->addWidget(m_commentEdit);
    root->addWidget(card, 1);

    if (showBatchControls) {
        m_batchControlRow = new QWidget(this);
        auto *batchLayout = new QHBoxLayout(m_batchControlRow);
        batchLayout->setContentsMargins(0, 0, 0, 0);
        batchLayout->setSpacing(10);

        auto *batchHint = new QLabel(QStringLiteral("批处理控制："), m_batchControlRow);
        batchHint->setObjectName(QStringLiteral("cardHint"));
        m_pauseBatchButton = createBatchControlButton(QStringLiteral("暂停"), m_batchControlRow);
        m_resumeBatchButton = createBatchControlButton(QStringLiteral("继续"), m_batchControlRow);
        m_stopBatchButton = createBatchControlButton(QStringLiteral("终止任务"), m_batchControlRow);

        batchLayout->addWidget(batchHint);
        batchLayout->addWidget(m_pauseBatchButton);
        batchLayout->addWidget(m_resumeBatchButton);
        batchLayout->addWidget(m_stopBatchButton);
        batchLayout->addStretch();
        root->addWidget(m_batchControlRow);

        if (auto *mainWindow = qobject_cast<MainWindow *>(parent)) {
            connect(m_pauseBatchButton, &QPushButton::clicked, mainWindow, &MainWindow::pauseBatchProcessing);
            connect(m_resumeBatchButton, &QPushButton::clicked, mainWindow, &MainWindow::resumeBatchProcessing);
            connect(m_stopBatchButton, &QPushButton::clicked, mainWindow, &MainWindow::stopBatchProcessing);
            connect(mainWindow, &MainWindow::batchControlStateChanged, this, [this, mainWindow]() {
                syncBatchControlButtons(mainWindow->isBatchRunning(), mainWindow->isBatchPaused());
            });
            syncBatchControlButtons(mainWindow->isBatchRunning(), mainWindow->isBatchPaused());
        }
    }

    auto *buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(10);
    auto *writeButton = new QPushButton(QStringLiteral("写入文档"), this);
    writeButton->setObjectName(QStringLiteral("writeButton"));
    auto *writeAllButton = new QPushButton(QStringLiteral("一键写入"), this);
    writeAllButton->setObjectName(QStringLiteral("batchControlButton"));
    writeAllButton->setVisible(showBatchControls);
    writeAllButton->setToolTip(QStringLiteral("写入当前评语，并对剩余文件自动写入 AI 评语"));
    auto *regenButton = new QPushButton(QStringLiteral("重新生成"), this);
    regenButton->setObjectName(QStringLiteral("regenButton"));
    auto *skipButton = new QPushButton(QStringLiteral("跳过"), this);
    skipButton->setObjectName(QStringLiteral("skipButton"));

    buttonLayout->addWidget(writeButton, 1);
    if (showBatchControls) {
        buttonLayout->addWidget(writeAllButton, 1);
    }
    buttonLayout->addWidget(regenButton, 1);
    buttonLayout->addWidget(skipButton, 1);
    root->addLayout(buttonLayout);

    connect(writeButton, &QPushButton::clicked, this, [this]() {
        m_action = ReviewAction::Write;
        accept();
    });
    connect(writeAllButton, &QPushButton::clicked, this, [this]() {
        m_action = ReviewAction::WriteAll;
        accept();
    });
    connect(regenButton, &QPushButton::clicked, this, [this]() {
        m_action = ReviewAction::Regenerate;
        accept();
    });
    connect(skipButton, &QPushButton::clicked, this, [this]() {
        m_action = ReviewAction::Skip;
        reject();
    });
}

void CommentReviewDialog::syncBatchControlButtons(bool running, bool paused)
{
    if (!m_pauseBatchButton || !m_resumeBatchButton || !m_stopBatchButton) {
        return;
    }
    m_pauseBatchButton->setEnabled(running && !paused);
    m_resumeBatchButton->setEnabled(running && paused);
    m_stopBatchButton->setEnabled(running);
}

QString CommentReviewDialog::comment() const
{
    return m_commentEdit->toPlainText().trimmed();
}
