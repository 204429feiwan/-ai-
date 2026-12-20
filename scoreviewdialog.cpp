#include "scoreviewdialog.h"

#include <QCheckBox>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {

const char *dimensionCardObjectName(int index)
{
    static const char *names[] = {
        "scoreDimCard1",
        "scoreDimCard2",
        "scoreDimCard3",
        "scoreDimCard4",
        "scoreDimCard5",
    };
    return names[qBound(0, index, 4)];
}

QFrame *createDimensionCard(const ScoreDimension &dimension, int index, QWidget *parent)
{
    auto *row = new QFrame(parent);
    row->setObjectName(QString::fromLatin1(dimensionCardObjectName(index)));
    row->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto *rowLayout = new QVBoxLayout(row);
    rowLayout->setContentsMargins(10, 8, 10, 8);
    rowLayout->setSpacing(4);

    auto *headerRow = new QHBoxLayout();
    headerRow->setSpacing(8);
    auto *title = new QLabel(dimension.name, row);
    title->setObjectName(QStringLiteral("scoreDimTitle"));
    title->setWordWrap(false);
    auto *badge = new QLabel(QStringLiteral("%1/%2").arg(dimension.score).arg(dimension.maxScore), row);
    badge->setObjectName(QStringLiteral("scoreDimBadge"));
    badge->setAlignment(Qt::AlignCenter);
    headerRow->addWidget(title, 1);
    headerRow->addWidget(badge, 0, Qt::AlignVCenter);

    auto *detail = new QLabel(dimension.comment, row);
    detail->setObjectName(QStringLiteral("scoreDimComment"));
    detail->setWordWrap(true);
    detail->setToolTip(dimension.comment);
    const int commentLines = 2;
    detail->setMaximumHeight(QFontMetrics(detail->font()).lineSpacing() * commentLines + 6);

    rowLayout->addLayout(headerRow);
    rowLayout->addWidget(detail);
    return row;
}

} // namespace

ScoreReviewDialog::ScoreReviewDialog(const QString &fileName, const AiScoreResult &result, QWidget *parent,
                                     bool showBatchControls)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("scoreReviewDialog"));
    setWindowTitle(QStringLiteral("AI 多维度评分"));
    setModal(true);
    resize(820, 640);
    setMinimumSize(760, 600);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(14, 14, 14, 14);
    root->setSpacing(10);

    auto *fileBanner = new QFrame(this);
    fileBanner->setObjectName(QStringLiteral("scoreFileBanner"));
    auto *fileBannerLayout = new QHBoxLayout(fileBanner);
    fileBannerLayout->setContentsMargins(12, 8, 12, 8);
    fileBannerLayout->setSpacing(12);
    auto *fileLabel = new QLabel(
        QFontMetrics(fileBanner->font()).elidedText(QStringLiteral("文件：%1").arg(fileName), Qt::ElideMiddle, 360),
        fileBanner);
    fileLabel->setObjectName(QStringLiteral("scoreFileTitle"));
    fileLabel->setToolTip(QStringLiteral("文件：%1").arg(fileName));
    auto *hintLabel = new QLabel(QStringLiteral("AI 五维参考评分，确认后可写入 Word 并生成评语"), fileBanner);
    hintLabel->setObjectName(QStringLiteral("scoreHintText"));
    hintLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    fileBannerLayout->addWidget(fileLabel, 1);
    fileBannerLayout->addWidget(hintLabel, 0);
    root->addWidget(fileBanner);

    auto *dimGrid = new QGridLayout();
    dimGrid->setHorizontalSpacing(10);
    dimGrid->setVerticalSpacing(8);
    for (int i = 0; i < result.dimensions.size(); ++i) {
        const int gridRow = i / 2;
        const int gridCol = i % 2;
        dimGrid->addWidget(createDimensionCard(result.dimensions.at(i), i, this), gridRow, gridCol);
    }
    if (result.dimensions.size() % 2 == 1) {
        dimGrid->setColumnStretch(0, 1);
        dimGrid->setColumnStretch(1, 1);
    }
    root->addLayout(dimGrid, 1);

    auto *bottomRow = new QHBoxLayout();
    bottomRow->setSpacing(10);

    if (!result.summary.isEmpty()) {
        auto *summaryBox = new QFrame(this);
        summaryBox->setObjectName(QStringLiteral("scoreSummaryBox"));
        summaryBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        auto *summaryLayout = new QVBoxLayout(summaryBox);
        summaryLayout->setContentsMargins(10, 8, 10, 8);
        summaryLayout->setSpacing(4);
        auto *summaryTitle = new QLabel(QStringLiteral("综合说明"), summaryBox);
        summaryTitle->setObjectName(QStringLiteral("scoreSummaryTitle"));
        auto *summaryText = new QLabel(result.summary, summaryBox);
        summaryText->setObjectName(QStringLiteral("scoreSummaryText"));
        summaryText->setWordWrap(true);
        summaryText->setToolTip(result.summary);
        summaryText->setMaximumHeight(QFontMetrics(summaryText->font()).lineSpacing() * 2 + 6);
        summaryLayout->addWidget(summaryTitle);
        summaryLayout->addWidget(summaryText);
        bottomRow->addWidget(summaryBox, 2);
    }

    auto *totalBox = new QFrame(this);
    totalBox->setObjectName(QStringLiteral("scoreTotalBox"));
    totalBox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    auto *totalBoxLayout = new QVBoxLayout(totalBox);
    totalBoxLayout->setContentsMargins(10, 8, 10, 8);
    totalBoxLayout->setSpacing(6);
    auto *totalRow = new QHBoxLayout();
    totalRow->setSpacing(10);
    auto *totalLabel = new QLabel(QStringLiteral("综合总分"), totalBox);
    totalLabel->setObjectName(QStringLiteral("scoreTotalTitle"));
    m_totalSpin = new QSpinBox(totalBox);
    m_totalSpin->setObjectName(QStringLiteral("scoreTotalSpin"));
    m_totalSpin->setRange(0, 100);
    m_totalSpin->setValue(qBound(0, result.totalScore, 100));
    m_totalSpin->setSuffix(QStringLiteral(" 分"));
    m_totalSpin->setMinimumWidth(100);
    totalRow->addWidget(totalLabel);
    totalRow->addWidget(m_totalSpin);
    totalBoxLayout->addLayout(totalRow);

    m_writeScoreCheck = new QCheckBox(QStringLiteral("写入 Word 成绩栏"), totalBox);
    m_writeScoreCheck->setObjectName(QStringLiteral("scoreWriteCheck"));
    m_writeScoreCheck->setChecked(true);
    totalBoxLayout->addWidget(m_writeScoreCheck);

    bottomRow->addWidget(totalBox, 1);
    root->addLayout(bottomRow);

    auto *buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(10);
    auto *acceptButton = new QPushButton(QStringLiteral("确认评分"), this);
    acceptButton->setObjectName(QStringLiteral("writeButton"));
    auto *acceptAllButton = new QPushButton(QStringLiteral("一键评分"), this);
    acceptAllButton->setObjectName(QStringLiteral("batchControlButton"));
    acceptAllButton->setVisible(showBatchControls);
    acceptAllButton->setToolTip(QStringLiteral("确认当前评分，并对剩余文件自动采用 AI 评分结果"));
    auto *reevalButton = new QPushButton(QStringLiteral("重新评分"), this);
    reevalButton->setObjectName(QStringLiteral("regenButton"));
    auto *skipButton = new QPushButton(QStringLiteral("跳过"), this);
    skipButton->setObjectName(QStringLiteral("skipButton"));
    buttonLayout->addWidget(acceptButton, 1);
    if (showBatchControls) {
        buttonLayout->addWidget(acceptAllButton, 1);
    }
    buttonLayout->addWidget(reevalButton, 1);
    buttonLayout->addWidget(skipButton, 1);
    root->addLayout(buttonLayout);

    connect(acceptButton, &QPushButton::clicked, this, [this]() {
        m_action = ScoreReviewAction::Accept;
        accept();
    });
    connect(acceptAllButton, &QPushButton::clicked, this, [this]() {
        m_action = ScoreReviewAction::AcceptAll;
        accept();
    });
    connect(reevalButton, &QPushButton::clicked, this, [this]() {
        m_action = ScoreReviewAction::ReEvaluate;
        accept();
    });
    connect(skipButton, &QPushButton::clicked, this, [this]() {
        m_action = ScoreReviewAction::Skip;
        reject();
    });
}

int ScoreReviewDialog::finalScore() const
{
    return m_totalSpin ? m_totalSpin->value() : 0;
}

bool ScoreReviewDialog::writeScoreToDocument() const
{
    return m_writeScoreCheck && m_writeScoreCheck->isChecked();
}
