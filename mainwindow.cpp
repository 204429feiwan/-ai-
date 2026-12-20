#include "mainwindow.h"

#include "commentreviewdialog.h"
#include "deepseekclient.h"
#include "docxhandler.h"
#include "prompttemplates.h"
#include "scoreviewdialog.h"

#include "appstyle.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QAbstractItemView>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <functional>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QImage>
#include <QMouseEvent>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QTextCursor>
#include <QTextImageFormat>
#include <QRegularExpression>
#include <QSettings>
#include <QSizePolicy>
#include <QSpinBox>
#include <QScreen>
#include <QSaveFile>
#include <QStyle>
#include <QTextEdit>
#include <QTextOption>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace {

struct CommentFontPreset {
    const char *family;
    int sizePt;
    bool handwriting;
};

const CommentFontPreset kCommentFontPresets[] = {
    {"宋体", 14, false},
    {"微软雅黑", 14, false},
    {"仿宋", 14, false},
    {"楷体", 12, true},
    {"华文楷体", 12, true},
    {"华文行楷", 12, true},
    {"方正硬笔楷书", 12, true},
};

QString csvEscapeField(const QString &value)
{
    QString escaped = value;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    if (escaped.contains(QLatin1Char(',')) || escaped.contains(QLatin1Char('"'))
        || escaped.contains(QLatin1Char('\n')) || escaped.contains(QLatin1Char('\r'))) {
        return QStringLiteral("\"%1\"").arg(escaped);
    }
    return escaped;
}

void fillStudentInfoFromFilename(const QString &fileName, QString &studentId, QString &studentName)
{
    const QString base = QFileInfo(fileName).completeBaseName();
    const int firstDash = base.indexOf(QLatin1Char('-'));
    if (firstDash <= 0) {
        return;
    }
    const int secondDash = base.indexOf(QLatin1Char('-'), firstDash + 1);
    if (secondDash <= firstDash + 1) {
        return;
    }
    if (studentId.isEmpty()) {
        studentId = base.left(firstDash);
    }
    if (studentName.isEmpty()) {
        studentName = base.mid(firstDash + 1, secondDash - firstDash - 1);
    }
}

} // namespace

namespace {

QLabel *createFieldLabel(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("fieldLabel"));
    return label;
}

void setupComboPopup(QComboBox *combo)
{
    combo->setMaxVisibleItems(8);
    combo->setMinimumWidth(0);
    combo->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    if (QAbstractItemView *view = combo->view()) {
        view->setObjectName(QStringLiteral("comboPopupList"));
    }
}

void setupPreviewFileCombo(QComboBox *combo)
{
    combo->setMaxVisibleItems(12);
    combo->setMinimumWidth(0);
    combo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    if (QAbstractItemView *view = combo->view()) {
        view->setObjectName(QStringLiteral("comboPopupList"));
        view->setTextElideMode(Qt::ElideNone);
    }
}

class PreviewFileCombo : public QComboBox
{
public:
    using QComboBox::QComboBox;

protected:
    void showPopup() override
    {
        const QFontMetrics fm(font());
        int popupWidth = width();
        for (int i = 0; i < count(); ++i) {
            popupWidth = qMax(popupWidth, fm.horizontalAdvance(itemText(i)) + 48);
        }
        if (QAbstractItemView *itemView = view()) {
            itemView->setMinimumWidth(popupWidth);
        }
        QComboBox::showPopup();

        QTimer::singleShot(0, this, [this]() {
            if (QAbstractItemView *itemView = view()) {
                QWidget *popup = itemView->window();
                if (!popup || popup == window()) {
                    return;
                }
                popup->move(mapToGlobal(QPoint(0, height())));
            }
        });
    }
};

void setupEqualWidthPanel(QWidget *widget)
{
    widget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    widget->setMinimumWidth(0);
}

void setupExpandingEditor(QWidget *widget)
{
    widget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    widget->setMinimumWidth(0);
}

QString previewImageResourceName(int imageIndex)
{
    return QStringLiteral("preview://%1").arg(imageIndex);
}

bool previewImageIndexAt(const QTextEdit *editor, const QPoint &position, int *imageIndex)
{
    if (!editor || !imageIndex) {
        return false;
    }

    QTextCursor cursor = editor->cursorForPosition(position);
    if (cursor.isNull()) {
        return false;
    }

    const auto tryCursor = [&](const QTextCursor &candidate) -> bool {
        if (candidate.isNull() || !candidate.charFormat().isImageFormat()) {
            return false;
        }
        const QString name = candidate.charFormat().toImageFormat().name();
        if (!name.startsWith(QStringLiteral("preview://"))) {
            return false;
        }
        bool ok = false;
        const int index = name.mid(10).toInt(&ok);
        if (!ok || index < 0) {
            return false;
        }
        *imageIndex = index;
        return true;
    };

    if (tryCursor(cursor)) {
        return true;
    }

    for (int offset : {-1, 1}) {
        QTextCursor nearby = cursor;
        const int pos = nearby.position() + offset;
        if (pos < 0 || pos > editor->document()->characterCount()) {
            continue;
        }
        nearby.setPosition(pos);
        if (tryCursor(nearby)) {
            return true;
        }
    }

    return false;
}

class PreviewTextEdit : public QTextEdit
{
public:
    using QTextEdit::QTextEdit;

    std::function<void(int)> onImageClicked;

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            int imageIndex = -1;
            if (previewImageIndexAt(this, event->pos(), &imageIndex) && onImageClicked) {
                onImageClicked(imageIndex);
                return;
            }
        }
        QTextEdit::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        int imageIndex = -1;
        if (previewImageIndexAt(this, event->pos(), &imageIndex)) {
            viewport()->setCursor(Qt::PointingHandCursor);
            setToolTip(QStringLiteral("点击查看大图"));
        } else {
            viewport()->unsetCursor();
            setToolTip({});
        }
        QTextEdit::mouseMoveEvent(event);
    }
};

} // namespace

QFrame *MainWindow::createConfigCard(const QString &title, QWidget *parent)
{
    auto *card = new QFrame(parent);
    card->setObjectName(QStringLiteral("configCard"));
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(12, 10, 12, 10);
    layout->setSpacing(8);
    auto *titleLabel = new QLabel(title, card);
    titleLabel->setObjectName(QStringLiteral("configCardTitle"));
    layout->addWidget(titleLabel);
    card->setProperty("cardLayout", QVariant::fromValue(static_cast<void *>(layout)));
    return card;
}

QPushButton *MainWindow::createSmallButton(const QString &text, QWidget *parent)
{
    auto *button = new QPushButton(text, parent);
    button->setObjectName(QStringLiteral("smallButton"));
    button->setCursor(Qt::PointingHandCursor);
    button->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    return button;
}

static QVBoxLayout *cardLayout(QFrame *card)
{
    return static_cast<QVBoxLayout *>(card->property("cardLayout").value<void *>());
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("实验报告评语生成工具"));
    resize(1320, 920);
    setMinimumSize(1024, 740);

    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("centralWidget"));
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(16, 12, 16, 12);
    root->setSpacing(12);

    auto *header = new QFrame(central);
    header->setObjectName(QStringLiteral("headerCard"));
    header->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    header->setMaximumHeight(52);
    auto *headerGrid = new QGridLayout(header);
    headerGrid->setContentsMargins(10, 6, 10, 6);
    headerGrid->setHorizontalSpacing(8);
    headerGrid->setVerticalSpacing(0);
    m_themeToggleButton = new QPushButton(QStringLiteral("深色模式"), header);
    m_themeToggleButton->setObjectName(QStringLiteral("themeToggleButton"));
    m_themeToggleButton->setCursor(Qt::PointingHandCursor);
    auto *titleLabel = new QLabel(QStringLiteral("实验报告评语生成工具"), header);
    titleLabel->setObjectName(QStringLiteral("titleLabel"));
    titleLabel->setAlignment(Qt::AlignCenter);
    auto *subtitleLabel = new QLabel(QStringLiteral("读取 docx 成绩 · DeepSeek 生成评语 · 写入 Word"), header);
    subtitleLabel->setObjectName(QStringLiteral("subtitleLabel"));
    subtitleLabel->setAlignment(Qt::AlignCenter);
    auto *titleColumn = new QVBoxLayout();
    titleColumn->setSpacing(0);
    titleColumn->addWidget(titleLabel);
    titleColumn->addWidget(subtitleLabel);
    headerGrid->addLayout(titleColumn, 0, 1, 2, 1, Qt::AlignCenter);
    headerGrid->addWidget(m_themeToggleButton, 0, 2, 2, 1, Qt::AlignRight | Qt::AlignVCenter);
    headerGrid->setColumnStretch(0, 1);
    headerGrid->setColumnStretch(1, 0);
    headerGrid->setColumnStretch(2, 1);
    root->addWidget(header);

    auto *mainGrid = new QGridLayout();
    mainGrid->setHorizontalSpacing(14);
    mainGrid->setVerticalSpacing(14);

    auto *fileCard = createConfigCard(QStringLiteral("文件处理设置"), central);
    auto *fileLayout = cardLayout(fileCard);
    m_modeCombo = new QComboBox(fileCard);
    m_modeCombo->setObjectName(QStringLiteral("configInput"));
    m_modeCombo->addItem(QStringLiteral("批量文件夹"), QStringLiteral("folder"));
    m_modeCombo->addItem(QStringLiteral("单个文件"), QStringLiteral("file"));
    setupComboPopup(m_modeCombo);
    fileLayout->addWidget(createFieldLabel(QStringLiteral("处理模式"), fileCard));
    fileLayout->addWidget(m_modeCombo);
    m_pathEdit = new QLineEdit(fileCard);
    m_pathEdit->setObjectName(QStringLiteral("configInput"));
    fileLayout->addWidget(createFieldLabel(QStringLiteral("报告路径"), fileCard));
    fileLayout->addWidget(m_pathEdit);
    auto *fileBtnRow = new QHBoxLayout();
    fileBtnRow->setSpacing(8);
    m_browseButton = createSmallButton(QStringLiteral("选文件"), fileCard);
    m_openFolderButton = createSmallButton(QStringLiteral("打开目录"), fileCard);
    m_clearPathButton = createSmallButton(QStringLiteral("清空路径"), fileCard);
    fileBtnRow->addWidget(m_browseButton);
    fileBtnRow->addWidget(m_openFolderButton);
    fileBtnRow->addWidget(m_clearPathButton);
    fileLayout->addLayout(fileBtnRow);
    m_teacherNameEdit = new QLineEdit(fileCard);
    m_teacherNameEdit->setObjectName(QStringLiteral("configInput"));
    m_teacherNameEdit->setPlaceholderText(QStringLiteral("填写指导教师姓名"));
    fileLayout->addWidget(createFieldLabel(QStringLiteral("老师"), fileCard));
    fileLayout->addWidget(m_teacherNameEdit);
    m_experimentDateEdit = new QDateEdit(fileCard);
    m_experimentDateEdit->setObjectName(QStringLiteral("configInput"));
    m_experimentDateEdit->setCalendarPopup(true);
    m_experimentDateEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_experimentDateEdit->setDate(QDate::currentDate());
    fileLayout->addWidget(createFieldLabel(QStringLiteral("实验日期"), fileCard));
    fileLayout->addWidget(m_experimentDateEdit);

    auto *apiCard = createConfigCard(QStringLiteral("AI 接口鉴权设置"), central);
    auto *apiLayout = cardLayout(apiCard);
    m_apiUrlEdit = new QLineEdit(apiCard);
    m_apiUrlEdit->setObjectName(QStringLiteral("configInput"));
    m_apiUrlEdit->setText(QStringLiteral("https://api.deepseek.com/chat/completions"));
    apiLayout->addWidget(createFieldLabel(QStringLiteral("API 地址"), apiCard));
    apiLayout->addWidget(m_apiUrlEdit);
    m_apiKeyEdit = new QLineEdit(apiCard);
    m_apiKeyEdit->setObjectName(QStringLiteral("configInput"));
    m_apiKeyEdit->setEchoMode(QLineEdit::Password);
    m_apiKeyEdit->setPlaceholderText(QStringLiteral("sk- 开头，保存后自动加载"));
    apiLayout->addWidget(createFieldLabel(QStringLiteral("API Key"), apiCard));
    apiLayout->addWidget(m_apiKeyEdit);
    m_apiKeyErrorLabel = new QLabel(apiCard);
    m_apiKeyErrorLabel->setObjectName(QStringLiteral("errorHint"));
    m_apiKeyErrorLabel->hide();
    apiLayout->addWidget(m_apiKeyErrorLabel);
    auto *apiBtnRow = new QHBoxLayout();
    apiBtnRow->setSpacing(8);
    m_toggleKeyButton = createSmallButton(QStringLiteral("显示密钥"), apiCard);
    m_copyKeyButton = createSmallButton(QStringLiteral("复制密钥"), apiCard);
    apiBtnRow->addWidget(m_toggleKeyButton);
    apiBtnRow->addWidget(m_copyKeyButton);
    apiBtnRow->addStretch();
    apiLayout->addLayout(apiBtnRow);
    m_signaturePathEdit = new QLineEdit(apiCard);
    m_signaturePathEdit->setObjectName(QStringLiteral("configInput"));
    m_signaturePathEdit->setReadOnly(true);
    m_signaturePathEdit->setPlaceholderText(QStringLiteral("可选：png / jpg 签名图片"));
    auto *signatureBtnRow = new QHBoxLayout();
    signatureBtnRow->setSpacing(8);
    m_browseSignatureButton = createSmallButton(QStringLiteral("选择签名"), apiCard);
    m_clearSignatureButton = createSmallButton(QStringLiteral("清除签名"), apiCard);
    signatureBtnRow->addWidget(m_browseSignatureButton);
    signatureBtnRow->addWidget(m_clearSignatureButton);
    signatureBtnRow->addStretch();
    m_signaturePreviewLabel = new QLabel(apiCard);
    m_signaturePreviewLabel->setObjectName(QStringLiteral("signaturePreview"));
    m_signaturePreviewLabel->setFixedHeight(52);
    m_signaturePreviewLabel->setAlignment(Qt::AlignCenter);
    m_signaturePreviewLabel->hide();
    m_signatureCheckBox = new QCheckBox(QStringLiteral("写入评语时附加签名"), apiCard);
    m_signatureCheckBox->setObjectName(QStringLiteral("signatureAttachCheck"));
    m_signatureCheckBox->setEnabled(false);
    apiLayout->addWidget(createFieldLabel(QStringLiteral("教师签名"), apiCard));
    apiLayout->addWidget(m_signaturePathEdit);
    apiLayout->addLayout(signatureBtnRow);
    apiLayout->addWidget(m_signaturePreviewLabel);
    apiLayout->addWidget(m_signatureCheckBox);

    auto *rulesCard = createConfigCard(QStringLiteral("评语规则设置"), central);
    auto *rulesLayout = cardLayout(rulesCard);
    m_templateCombo = new QComboBox(rulesCard);
    m_templateCombo->setObjectName(QStringLiteral("configInput"));
    setupComboPopup(m_templateCombo);
    rulesLayout->addWidget(createFieldLabel(QStringLiteral("提示词模板"), rulesCard));
    rulesLayout->addWidget(m_templateCombo);
    auto *templateBtnRow = new QHBoxLayout();
    templateBtnRow->setSpacing(8);
    m_addTemplateButton = createSmallButton(QStringLiteral("添加"), rulesCard);
    m_editTemplateButton = createSmallButton(QStringLiteral("编辑"), rulesCard);
    m_deleteTemplateButton = createSmallButton(QStringLiteral("删除"), rulesCard);
    templateBtnRow->addWidget(m_addTemplateButton);
    templateBtnRow->addWidget(m_editTemplateButton);
    templateBtnRow->addWidget(m_deleteTemplateButton);
    templateBtnRow->addStretch();
    rulesLayout->addLayout(templateBtnRow);
    auto *wordRow = new QHBoxLayout();
    wordRow->setSpacing(8);
    m_wordMinSpin = new QSpinBox(rulesCard);
    m_wordMaxSpin = new QSpinBox(rulesCard);
    m_wordMinSpin->setObjectName(QStringLiteral("configInput"));
    m_wordMaxSpin->setObjectName(QStringLiteral("configInput"));
    m_wordMinSpin->setRange(20, 1000);
    m_wordMaxSpin->setRange(20, 1000);
    m_wordMinSpin->setValue(100);
    m_wordMaxSpin->setValue(150);
    m_wordMinSpin->setSuffix(QStringLiteral(" 字"));
    m_wordMaxSpin->setSuffix(QStringLiteral(" 字"));
    wordRow->addWidget(createFieldLabel(QStringLiteral("最少"), rulesCard));
    wordRow->addWidget(m_wordMinSpin, 1);
    wordRow->addWidget(createFieldLabel(QStringLiteral("最多"), rulesCard));
    wordRow->addWidget(m_wordMaxSpin, 1);
    rulesLayout->addLayout(wordRow);
    m_wordCountErrorLabel = new QLabel(rulesCard);
    m_wordCountErrorLabel->setObjectName(QStringLiteral("errorHint"));
    m_wordCountErrorLabel->hide();
    rulesLayout->addWidget(m_wordCountErrorLabel);
    auto *presetRow = new QHBoxLayout();
    presetRow->setSpacing(6);
    for (const QString &label : {QStringLiteral("60-100"), QStringLiteral("100-150"), QStringLiteral("150-200")}) {
        auto *btn = createSmallButton(label, rulesCard);
        btn->setProperty("preset", label);
        connect(btn, &QPushButton::clicked, this, &MainWindow::applyWordPreset);
        presetRow->addWidget(btn);
    }
    presetRow->addStretch();
    rulesLayout->addLayout(presetRow);
    m_commentFontCombo = new QComboBox(rulesCard);
    m_commentFontCombo->setObjectName(QStringLiteral("configInput"));
    setupComboPopup(m_commentFontCombo);
    rulesLayout->addWidget(createFieldLabel(QStringLiteral("评语字体"), rulesCard));
    rulesLayout->addWidget(m_commentFontCombo);
    m_commentFontHintLabel = new QLabel(
        QStringLiteral("写入 Word「教师评语」栏；打开文档的电脑需已安装所选字体"), rulesCard);
    m_commentFontHintLabel->setObjectName(QStringLiteral("fieldLabel"));
    m_commentFontHintLabel->setWordWrap(true);
    rulesLayout->addWidget(m_commentFontHintLabel);

    auto *leftWorkCard = new QFrame(central);
    leftWorkCard->setObjectName(QStringLiteral("promptCard"));
    auto *leftWorkLayout = new QVBoxLayout(leftWorkCard);
    leftWorkLayout->setContentsMargins(16, 14, 16, 12);
    leftWorkLayout->setSpacing(10);

    auto *promptTitle = new QLabel(QStringLiteral("实验提示词"), leftWorkCard);
    promptTitle->setObjectName(QStringLiteral("sectionTitle"));
    leftWorkLayout->addWidget(promptTitle);
    auto *toolGrid = new QGridLayout();
    toolGrid->setHorizontalSpacing(8);
    toolGrid->setVerticalSpacing(8);
    auto *formatBtn = createSmallButton(QStringLiteral("格式化"), leftWorkCard);
    auto *clearBtn = createSmallButton(QStringLiteral("清空"), leftWorkCard);
    auto *importBtn = createSmallButton(QStringLiteral("导入 txt"), leftWorkCard);
    auto *exportBtn = createSmallButton(QStringLiteral("导出 txt"), leftWorkCard);
    auto *fullBtn = createSmallButton(QStringLiteral("全屏编辑"), leftWorkCard);
    connect(formatBtn, &QPushButton::clicked, this, &MainWindow::formatPrompt);
    connect(clearBtn, &QPushButton::clicked, this, &MainWindow::clearPrompt);
    connect(importBtn, &QPushButton::clicked, this, &MainWindow::importPrompt);
    connect(exportBtn, &QPushButton::clicked, this, &MainWindow::exportPrompt);
    connect(fullBtn, &QPushButton::clicked, this, &MainWindow::openFullscreenPrompt);
    toolGrid->addWidget(formatBtn, 0, 0);
    toolGrid->addWidget(clearBtn, 0, 1);
    toolGrid->addWidget(importBtn, 0, 2);
    toolGrid->addWidget(exportBtn, 1, 0);
    toolGrid->addWidget(fullBtn, 1, 1);
    m_charCountLabel = new QLabel(QStringLiteral("0 字"), leftWorkCard);
    m_charCountLabel->setObjectName(QStringLiteral("charCountLabel"));
    m_charCountLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    toolGrid->addWidget(m_charCountLabel, 1, 2);
    leftWorkLayout->addLayout(toolGrid);
    m_promptEdit = new QPlainTextEdit(leftWorkCard);
    m_promptEdit->setObjectName(QStringLiteral("promptEdit"));
    m_promptEdit->setPlaceholderText(QStringLiteral("切换上方模板自动填充，或在此编辑 AI 规则核心提示词..."));
    m_promptEdit->setMinimumHeight(260);
    setupExpandingEditor(m_promptEdit);
    leftWorkLayout->addWidget(m_promptEdit, 1);

    auto *logPanel = new QFrame(central);
    logPanel->setObjectName(QStringLiteral("logPanel"));
    auto *logPanelLayout = new QVBoxLayout(logPanel);
    logPanelLayout->setContentsMargins(16, 14, 16, 12);
    logPanelLayout->setSpacing(10);
    auto *logTitle = new QLabel(QStringLiteral("进度与运行日志"), logPanel);
    logTitle->setObjectName(QStringLiteral("sectionTitle"));
    logPanelLayout->addWidget(logTitle);
    m_progressDetailLabel = new QLabel(QStringLiteral("等待开始..."), logPanel);
    m_progressDetailLabel->setObjectName(QStringLiteral("progressDetail"));
    m_progressDetailLabel->setFixedHeight(36);
    m_progressDetailLabel->setWordWrap(false);
    m_progressBar = new QProgressBar(logPanel);
    m_progressBar->setObjectName(QStringLiteral("progressBar"));
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setTextVisible(false);
    logPanelLayout->addWidget(m_progressDetailLabel);
    logPanelLayout->addWidget(m_progressBar);
    auto *logToolRow = new QHBoxLayout();
    logToolRow->addStretch();
    m_exportResultsButton = createSmallButton(QStringLiteral("导出成绩表"), logPanel);
    m_exportResultsButton->setEnabled(false);
    m_exportResultsButton->setToolTip(QStringLiteral("批量批改完成后，导出学号、姓名、成绩的 CSV 表格"));
    auto *clearLogBtn = createSmallButton(QStringLiteral("清空日志"), logPanel);
    auto *copyLogBtn = createSmallButton(QStringLiteral("复制日志"), logPanel);
    auto *exportLogBtn = createSmallButton(QStringLiteral("导出日志"), logPanel);
    logToolRow->addWidget(m_exportResultsButton);
    logToolRow->addWidget(clearLogBtn);
    logToolRow->addWidget(copyLogBtn);
    logToolRow->addWidget(exportLogBtn);
    logPanelLayout->addLayout(logToolRow);
    m_logEdit = new QTextEdit(logPanel);
    m_logEdit->setObjectName(QStringLiteral("logEdit"));
    m_logEdit->setReadOnly(true);
    m_logEdit->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    m_logEdit->setMinimumHeight(260);
    setupExpandingEditor(m_logEdit);
    logPanelLayout->addWidget(m_logEdit, 1);

    auto *previewCard = new QFrame(central);
    previewCard->setObjectName(QStringLiteral("previewCard"));
    auto *previewLayout = new QVBoxLayout(previewCard);
    previewLayout->setContentsMargins(16, 14, 16, 12);
    previewLayout->setSpacing(10);
    auto *previewTitle = new QLabel(QStringLiteral("文件预览"), previewCard);
    previewTitle->setObjectName(QStringLiteral("sectionTitle"));
    auto *previewHeaderRow = new QHBoxLayout();
    previewHeaderRow->setSpacing(8);
    m_previewRefreshButton = createSmallButton(QStringLiteral("刷新"), previewCard);
    m_previewOpenButton = createSmallButton(QStringLiteral("打开"), previewCard);
    previewHeaderRow->addWidget(previewTitle);
    previewHeaderRow->addStretch();
    previewHeaderRow->addWidget(m_previewRefreshButton);
    previewHeaderRow->addWidget(m_previewOpenButton);
    previewLayout->addLayout(previewHeaderRow);
    m_previewFileCombo = new PreviewFileCombo(previewCard);
    m_previewFileCombo->setObjectName(QStringLiteral("configInput"));
    setupPreviewFileCombo(m_previewFileCombo);
    previewLayout->addWidget(m_previewFileCombo);
    m_previewMetaLabel = new QLabel(QStringLiteral("请选择报告路径后预览"), previewCard);
    m_previewMetaLabel->setObjectName(QStringLiteral("previewMeta"));
    m_previewMetaLabel->setWordWrap(true);
    previewLayout->addWidget(m_previewMetaLabel);
    auto *previewEdit = new PreviewTextEdit(previewCard);
    previewEdit->setObjectName(QStringLiteral("previewEdit"));
    previewEdit->setReadOnly(true);
    previewEdit->setLineWrapMode(QTextEdit::WidgetWidth);
    previewEdit->setPlaceholderText(QStringLiteral("此处显示 docx 正文与图片，点击可放大"));
    previewEdit->setMinimumHeight(260);
    previewEdit->onImageClicked = [this](int imageIndex) { showPreviewImageDialog(imageIndex); };
    setupExpandingEditor(previewEdit);
    m_previewEdit = previewEdit;
    previewLayout->addWidget(m_previewEdit, 1);

    for (QWidget *panel :
         {static_cast<QWidget *>(fileCard), static_cast<QWidget *>(apiCard), static_cast<QWidget *>(rulesCard),
          static_cast<QWidget *>(leftWorkCard), static_cast<QWidget *>(logPanel),
          static_cast<QWidget *>(previewCard)}) {
        setupEqualWidthPanel(panel);
    }

    mainGrid->addWidget(fileCard, 0, 0);
    mainGrid->addWidget(apiCard, 0, 1);
    mainGrid->addWidget(rulesCard, 0, 2);
    mainGrid->addWidget(leftWorkCard, 1, 0);
    mainGrid->addWidget(logPanel, 1, 1);
    mainGrid->addWidget(previewCard, 1, 2);
    mainGrid->setColumnStretch(0, 1);
    mainGrid->setColumnStretch(1, 1);
    mainGrid->setColumnStretch(2, 1);
    mainGrid->setColumnMinimumWidth(0, 0);
    mainGrid->setColumnMinimumWidth(1, 0);
    mainGrid->setColumnMinimumWidth(2, 0);
    mainGrid->setRowStretch(0, 0);
    mainGrid->setRowStretch(1, 1);
    root->addLayout(mainGrid, 1);

    auto *startRow = new QHBoxLayout();
    startRow->addStretch();
    m_startButton = new QPushButton(QStringLiteral("开始生成评语"), central);
    m_startButton->setObjectName(QStringLiteral("primaryButton"));
    m_startButton->setCursor(Qt::PointingHandCursor);
    m_startButton->setFixedWidth(220);
    startRow->addWidget(m_startButton);
    startRow->addStretch();
    root->addLayout(startRow);

    setCentralWidget(central);

    connect(m_modeCombo, &QComboBox::currentIndexChanged, this, &MainWindow::updatePathPlaceholder);
    connect(m_modeCombo, &QComboBox::currentIndexChanged, this, &MainWindow::updateStartButtonState);
    connect(m_browseButton, &QPushButton::clicked, this, &MainWindow::onBrowseClicked);
    connect(m_openFolderButton, &QPushButton::clicked, this, &MainWindow::openFolder);
    connect(m_clearPathButton, &QPushButton::clicked, this, &MainWindow::clearPath);
    connect(m_templateCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                applySelectedTemplate();
                updateTemplateActionStates();
            });
    connect(m_addTemplateButton, &QPushButton::clicked, this, &MainWindow::addPromptTemplate);
    connect(m_editTemplateButton, &QPushButton::clicked, this, &MainWindow::editPromptTemplate);
    connect(m_deleteTemplateButton, &QPushButton::clicked, this, &MainWindow::deletePromptTemplate);
    connect(m_toggleKeyButton, &QPushButton::clicked, this, &MainWindow::toggleApiKeyVisible);
    connect(m_copyKeyButton, &QPushButton::clicked, this, &MainWindow::copyApiKey);
    connect(clearLogBtn, &QPushButton::clicked, this, &MainWindow::clearLog);
    connect(copyLogBtn, &QPushButton::clicked, this, &MainWindow::copyLog);
    connect(m_exportResultsButton, &QPushButton::clicked, this, &MainWindow::exportBatchResults);
    connect(exportLogBtn, &QPushButton::clicked, this, &MainWindow::exportLog);
    connect(m_previewRefreshButton, &QPushButton::clicked, this, &MainWindow::refreshFilePreview);
    connect(m_previewOpenButton, &QPushButton::clicked, this, &MainWindow::openPreviewFile);
    connect(m_previewFileCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &MainWindow::showPreviewForCurrentFile);
    connect(m_startButton, &QPushButton::clicked, this, &MainWindow::startProcessing);
    connect(m_themeToggleButton, &QPushButton::clicked, this, &MainWindow::toggleDarkMode);
    connect(m_apiUrlEdit, &QLineEdit::textChanged, this, &MainWindow::saveSettings);
    connect(m_apiKeyEdit, &QLineEdit::textChanged, this, &MainWindow::validateApiKeyInput);
    connect(m_apiKeyEdit, &QLineEdit::textChanged, this, &MainWindow::saveSettings);
    connect(m_pathEdit, &QLineEdit::textChanged, this, &MainWindow::updateStartButtonState);
    connect(m_pathEdit, &QLineEdit::textChanged, this, &MainWindow::saveSettings);
    connect(m_pathEdit, &QLineEdit::textChanged, this, &MainWindow::refreshFilePreview);
    connect(m_modeCombo, &QComboBox::currentIndexChanged, this, &MainWindow::refreshFilePreview);
    connect(m_teacherNameEdit, &QLineEdit::textChanged, this, &MainWindow::saveSettings);
    connect(m_browseSignatureButton, &QPushButton::clicked, this, &MainWindow::browseTeacherSignature);
    connect(m_clearSignatureButton, &QPushButton::clicked, this, &MainWindow::clearTeacherSignature);
    connect(m_signatureCheckBox, &QCheckBox::toggled, this, &MainWindow::saveSettings);
    connect(m_experimentDateEdit, &QDateEdit::dateChanged, this, &MainWindow::saveSettings);
    connect(m_wordMinSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &MainWindow::validateWordCountUI);
    connect(m_wordMaxSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, &MainWindow::validateWordCountUI);
    connect(m_commentFontCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &MainWindow::saveSettings);
    connect(m_promptEdit, &QPlainTextEdit::textChanged, this, &MainWindow::updateCharCount);
    connect(m_promptEdit, &QPlainTextEdit::textChanged, this, &MainWindow::saveSettings);

    reloadPromptTemplates();
    loadSettings();
    updatePathPlaceholder();
    validateApiKeyInput();
    validateWordCountUI();
    updateCharCount();
    updateStartButtonState();
    centerOnScreen();
}

void MainWindow::centerOnScreen()
{
    const QScreen *screen = QGuiApplication::primaryScreen();
    if (!screen) {
        return;
    }

    const QRect available = screen->availableGeometry();
    const int x = available.x() + (available.width() - width()) / 2;
    const int y = available.y() + (available.height() - height()) / 2;
    move(x, y);
}

void MainWindow::loadSettings()
{
    m_loadingSettings = true;
    QSettings settings;
    applyTheme(settings.value(QStringLiteral("darkMode"), false).toBool());
    m_pathEdit->setText(settings.value(QStringLiteral("pathValue")).toString());
    m_apiUrlEdit->setText(settings.value(QStringLiteral("apiUrl"),
                                           QStringLiteral("https://api.deepseek.com/chat/completions"))
                            .toString());
    m_apiKeyEdit->setText(settings.value(QStringLiteral("apiKey")).toString());
    m_modeCombo->setCurrentIndex(settings.value(QStringLiteral("modeIndex"), 0).toInt());
    m_templateCombo->blockSignals(true);
    const QString savedTemplateName = settings.value(QStringLiteral("templateName")).toString();
    int templateIndex = -1;
    if (!savedTemplateName.isEmpty()) {
        templateIndex = m_templateCombo->findData(savedTemplateName);
    }
    if (templateIndex < 0) {
        templateIndex = m_templateCombo->findData(PromptTemplates::generalTemplateName());
    }
    if (templateIndex < 0) {
        templateIndex = qBound(0, settings.value(QStringLiteral("templateIndex"), 0).toInt(),
                               qMax(0, m_templateCombo->count() - 1));
    }
    m_templateCombo->setCurrentIndex(templateIndex);
    m_templateCombo->blockSignals(false);
    m_wordMinSpin->setValue(settings.value(QStringLiteral("wordMin"), 100).toInt());
    m_wordMaxSpin->setValue(settings.value(QStringLiteral("wordMax"), 150).toInt());
    reloadCommentFontCombo();
    const QString savedCommentFont = settings.value(QStringLiteral("commentFontFamily"), QStringLiteral("宋体")).toString();
    const int commentFontIndex = m_commentFontCombo->findData(savedCommentFont);
    if (commentFontIndex >= 0) {
        m_commentFontCombo->setCurrentIndex(commentFontIndex);
    }
    m_teacherNameEdit->setText(settings.value(QStringLiteral("teacherName")).toString());
    m_signaturePathEdit->setText(settings.value(QStringLiteral("teacherSignaturePath")).toString());
    m_signatureCheckBox->setChecked(settings.value(QStringLiteral("teacherSignatureEnabled"), true).toBool());
    updateTeacherSignaturePreview();
    const QDate savedDate = QDate::fromString(settings.value(QStringLiteral("experimentDate")).toString(),
                                              QStringLiteral("yyyy-MM-dd"));
    if (savedDate.isValid()) {
        m_experimentDateEdit->setDate(savedDate);
    }

    const QString savedPrompt = settings.value(QStringLiteral("promptText")).toString();
    if (!savedPrompt.isEmpty()) {
        m_promptEdit->setPlainText(savedPrompt);
    } else {
        applySelectedTemplate();
    }
    m_loadingSettings = false;
    updateTemplateActionStates();
    refreshFilePreview();
}

QString MainWindow::currentExperimentDateText() const
{
    return m_experimentDateEdit->date().toString(QStringLiteral("yyyy-MM-dd"));
}

void MainWindow::saveSettings()
{
    if (m_loadingSettings) {
        return;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("pathValue"), m_pathEdit->text());
    settings.setValue(QStringLiteral("apiUrl"), m_apiUrlEdit->text());
    settings.setValue(QStringLiteral("apiKey"), m_apiKeyEdit->text());
    settings.setValue(QStringLiteral("modeIndex"), m_modeCombo->currentIndex());
    settings.setValue(QStringLiteral("templateIndex"), m_templateCombo->currentIndex());
    if (m_templateCombo->currentIndex() >= 0) {
        settings.setValue(QStringLiteral("templateName"), m_templateCombo->currentData().toString());
    }
    settings.setValue(QStringLiteral("wordMin"), m_wordMinSpin->value());
    settings.setValue(QStringLiteral("wordMax"), m_wordMaxSpin->value());
    if (m_commentFontCombo && m_commentFontCombo->count() > 0) {
        settings.setValue(QStringLiteral("commentFontFamily"), m_commentFontCombo->currentData().toString());
    }
    settings.setValue(QStringLiteral("promptText"), m_promptEdit->toPlainText());
    settings.setValue(QStringLiteral("teacherName"), m_teacherNameEdit->text());
    settings.setValue(QStringLiteral("teacherSignaturePath"), m_signaturePathEdit->text());
    settings.setValue(QStringLiteral("teacherSignatureEnabled"), m_signatureCheckBox->isChecked());
    settings.setValue(QStringLiteral("experimentDate"), currentExperimentDateText());
    settings.setValue(QStringLiteral("darkMode"), m_darkMode);
}

void MainWindow::applyTheme(bool darkMode)
{
    m_darkMode = darkMode;
    qApp->setStyleSheet(AppStyle::stylesheet(darkMode));
    if (m_themeToggleButton) {
        m_themeToggleButton->setText(darkMode ? QStringLiteral("浅色模式") : QStringLiteral("深色模式"));
    }
}

void MainWindow::toggleDarkMode()
{
    applyTheme(!m_darkMode);
    saveSettings();
}

void MainWindow::updatePathPlaceholder()
{
    const bool singleFile = m_modeCombo->currentData().toString() == QStringLiteral("file");
    m_pathEdit->setPlaceholderText(singleFile ? QStringLiteral("选择 docx 文件") : QStringLiteral("选择包含 docx 的文件夹"));
    m_browseButton->setText(singleFile ? QStringLiteral("选文件") : QStringLiteral("浏览"));
    m_openFolderButton->setVisible(!singleFile);
}

void MainWindow::clearPath()
{
    m_pathEdit->clear();
    saveSettings();
    updateStartButtonState();
}

void MainWindow::openFolder()
{
    const QString path = m_pathEdit->text().trimmed();
    if (path.isEmpty()) {
        return;
    }
    QFileInfo info(path);
    const QString folder = info.isDir() ? path : info.absolutePath();
    QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
}

void MainWindow::refreshFilePreview()
{
    if (m_loadingSettings) {
        return;
    }

    QString error;
    const QFileInfoList files = collectTargetFiles(error);

    const int previousIndex = m_previewFileCombo->currentIndex();
    m_previewFileCombo->blockSignals(true);
    m_previewFileCombo->clear();
    for (const QFileInfo &fileInfo : files) {
        m_previewFileCombo->addItem(fileInfo.fileName(), fileInfo.absoluteFilePath());
        m_previewFileCombo->setItemData(m_previewFileCombo->count() - 1, fileInfo.fileName(), Qt::ToolTipRole);
    }
    if (m_previewFileCombo->count() > 0) {
        m_previewFileCombo->setCurrentIndex(qBound(0, previousIndex, m_previewFileCombo->count() - 1));
    }
    m_previewFileCombo->blockSignals(false);

    showPreviewForCurrentFile();
}

void MainWindow::setRichPreviewContent(const QString &previewText, const QVector<DocxPreviewImage> &images)
{
    if (!m_previewEdit) {
        return;
    }

    m_previewEdit->clear();
    if (previewText.isEmpty() && images.isEmpty()) {
        return;
    }

    QTextCursor cursor(m_previewEdit->document());
    const int maxWidth = qMax(180, m_previewEdit->viewport()->width() - 24);
    const QStringList parts = previewText.split(QStringLiteral("[图片]"));
    int imageIndex = 0;

    for (int i = 0; i < parts.size(); ++i) {
        if (!parts.at(i).isEmpty()) {
            cursor.insertText(parts.at(i));
        }

        if (i >= parts.size() - 1) {
            continue;
        }

        if (imageIndex < images.size()) {
            QImage image;
            if (image.loadFromData(images.at(imageIndex).data)) {
                QImage displayImage = image;
                if (displayImage.width() > maxWidth) {
                    displayImage = displayImage.scaledToWidth(maxWidth, Qt::SmoothTransformation);
                }
                const QString resourceName = previewImageResourceName(imageIndex);
                m_previewEdit->document()->addResource(QTextDocument::ImageResource, QUrl(resourceName),
                                                         QVariant::fromValue(image));
                QTextImageFormat imageFormat;
                imageFormat.setName(resourceName);
                imageFormat.setWidth(displayImage.width());
                imageFormat.setHeight(displayImage.height());
                cursor.insertBlock();
                cursor.insertImage(imageFormat);
                cursor.insertBlock();
            } else {
                cursor.insertText(QStringLiteral("\n[图片无法预览：%1]\n").arg(images.at(imageIndex).name));
            }
            ++imageIndex;
        } else {
            cursor.insertText(QStringLiteral("\n[图片]\n"));
        }
    }

    while (imageIndex < images.size()) {
        QImage image;
        if (image.loadFromData(images.at(imageIndex).data)) {
            QImage displayImage = image;
            if (displayImage.width() > maxWidth) {
                displayImage = displayImage.scaledToWidth(maxWidth, Qt::SmoothTransformation);
            }
            const QString resourceName = previewImageResourceName(imageIndex);
            m_previewEdit->document()->addResource(QTextDocument::ImageResource, QUrl(resourceName),
                                                     QVariant::fromValue(image));
            QTextImageFormat imageFormat;
            imageFormat.setName(resourceName);
            imageFormat.setWidth(displayImage.width());
            imageFormat.setHeight(displayImage.height());
            cursor.insertBlock();
            cursor.insertText(QStringLiteral("[图片]"));
            cursor.insertBlock();
            cursor.insertImage(imageFormat);
            cursor.insertBlock();
        }
        ++imageIndex;
    }

    m_previewEdit->moveCursor(QTextCursor::Start);
}

void MainWindow::showPreviewImageDialog(int imageIndex)
{
    if (imageIndex < 0 || imageIndex >= m_previewImageData.size()) {
        return;
    }

    QImage image;
    if (!image.loadFromData(m_previewImageData.at(imageIndex).data)) {
        QMessageBox::warning(this, QStringLiteral("图片预览"), QStringLiteral("无法加载该图片。"));
        return;
    }

    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("previewImageDialog"));
    dialog.setWindowTitle(m_previewImageData.at(imageIndex).name.isEmpty()
                              ? QStringLiteral("图片预览")
                              : m_previewImageData.at(imageIndex).name);
    dialog.resize(860, 640);

    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(12);

    auto *scroll = new QScrollArea(&dialog);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setAlignment(Qt::AlignCenter);

    auto *imageLabel = new QLabel(scroll);
    imageLabel->setAlignment(Qt::AlignCenter);
    imageLabel->setObjectName(QStringLiteral("previewImageZoom"));

    QPixmap pixmap = QPixmap::fromImage(image);
    const QScreen *screen = dialog.screen() ? dialog.screen() : QGuiApplication::primaryScreen();
    const QSize maxSize = screen ? screen->availableGeometry().size() * 0.82 : QSize(1200, 900);
    if (pixmap.width() > maxSize.width() || pixmap.height() > maxSize.height()) {
        pixmap = pixmap.scaled(maxSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    imageLabel->setPixmap(pixmap);
    scroll->setWidget(imageLabel);
    layout->addWidget(scroll, 1);

    auto *buttonRow = new QHBoxLayout();
    buttonRow->addStretch();
    auto *closeButton = new QPushButton(QStringLiteral("关闭"), &dialog);
    closeButton->setObjectName(QStringLiteral("skipButton"));
    connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::accept);
    buttonRow->addWidget(closeButton);
    layout->addLayout(buttonRow);

    dialog.exec();
}

void MainWindow::showPreviewForCurrentFile()
{
    if (m_previewFileCombo->count() == 0) {
        const QString pathValue = m_pathEdit->text().trimmed();
        if (pathValue.isEmpty()) {
            m_previewMetaLabel->setText(QStringLiteral("请选择报告路径后预览"));
        } else {
            m_previewMetaLabel->setText(QStringLiteral("当前路径下没有可预览的 docx 文件"));
        }
        m_previewEdit->clear();
        return;
    }

    const QString filePath = m_previewFileCombo->currentData().toString();
    DocxReportInfo info;
    QString error;
    if (!DocxHandler::readReportInfo(filePath, info, error)) {
        m_previewMetaLabel->setText(QStringLiteral("读取失败：%1").arg(error));
        m_previewEdit->clear();
        return;
    }

    QString meta = QStringLiteral("文件：%1").arg(m_previewFileCombo->currentText());
    if (!info.studentName.isEmpty()) {
        meta += QStringLiteral(" | 姓名：%1").arg(info.studentName);
    }
    if (!info.studentId.isEmpty()) {
        meta += QStringLiteral(" | 学号：%1").arg(info.studentId);
    }
    if (info.hasScore) {
        meta += QStringLiteral(" | 成绩：%1 分").arg(info.score);
    }
    m_previewMetaLabel->setText(meta);
    m_previewFileCombo->setToolTip(m_previewFileCombo->currentText());

    QString preview = info.previewText;
    if (preview.length() > 4000) {
        preview = preview.left(4000) + QStringLiteral("\n\n……（内容过长，已截断）");
    }

    QString imageError;
    m_previewImageData = DocxHandler::extractPreviewImages(filePath, imageError);
    setRichPreviewContent(preview, m_previewImageData);
}

void MainWindow::openPreviewFile()
{
    if (m_previewFileCombo->count() == 0) {
        return;
    }
    const QString path = m_previewFileCombo->currentData().toString();
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        QMessageBox::warning(this, QStringLiteral("打开失败"), QStringLiteral("无法用系统默认程序打开该文件"));
    }
}

void MainWindow::onBrowseClicked()
{
    const bool singleFile = m_modeCombo->currentData().toString() == QStringLiteral("file");
    if (singleFile) {
        const QString file = QFileDialog::getOpenFileName(
            this, QStringLiteral("选择实验报告"), m_pathEdit->text(), QStringLiteral("Word (*.docx)"));
        if (!file.isEmpty()) {
            m_pathEdit->setText(QDir::toNativeSeparators(file));
        }
    } else {
        const QString folder = QFileDialog::getExistingDirectory(
            this, QStringLiteral("选择文件夹"), m_pathEdit->text());
        if (!folder.isEmpty()) {
            m_pathEdit->setText(QDir::toNativeSeparators(folder));
        }
    }
    saveSettings();
    updateStartButtonState();
    refreshFilePreview();
}

void MainWindow::applySelectedTemplate()
{
    if (m_loadingSettings) {
        return;
    }
    const int index = m_templateCombo->currentIndex();
    if (index < 0 || index >= m_promptTemplates.size()) {
        return;
    }
    m_promptEdit->setPlainText(m_promptTemplates.at(index).content);
    updateCharCount();
    saveSettings();
}

void MainWindow::reloadPromptTemplates(int preferredIndex)
{
    const QString currentName =
        m_templateCombo && m_templateCombo->currentIndex() >= 0
            ? m_templateCombo->itemData(m_templateCombo->currentIndex()).toString()
            : QString();

    m_promptTemplates = PromptTemplates::merged();
    m_templateCombo->blockSignals(true);
    m_templateCombo->clear();
    for (const PromptTemplate &item : m_promptTemplates) {
        QString label = item.name;
        if (item.custom) {
            label += QStringLiteral(" (自定义)");
        }
        m_templateCombo->addItem(label, item.name);
    }

    int newIndex = preferredIndex;
    if (newIndex < 0 || newIndex >= m_promptTemplates.size()) {
        newIndex = -1;
        for (int i = 0; i < m_promptTemplates.size(); ++i) {
            if (m_promptTemplates.at(i).name == currentName) {
                newIndex = i;
                break;
            }
        }
        if (newIndex < 0) {
            for (int i = 0; i < m_promptTemplates.size(); ++i) {
                if (m_promptTemplates.at(i).name == PromptTemplates::generalTemplateName()) {
                    newIndex = i;
                    break;
                }
            }
        }
        if (newIndex < 0) {
            newIndex = 0;
        }
    }

    if (!m_promptTemplates.isEmpty()) {
        m_templateCombo->setCurrentIndex(qBound(0, newIndex, m_promptTemplates.size() - 1));
    }
    m_templateCombo->blockSignals(false);
    updateTemplateActionStates();
}

bool MainWindow::openTemplateEditor(PromptTemplate &item, bool nameReadOnly, const QString &title)
{
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("templateEditorDialog"));
    dialog.setWindowTitle(title);
    dialog.resize(580, 460);

    auto *root = new QVBoxLayout(&dialog);
    root->setContentsMargins(18, 18, 18, 18);
    root->setSpacing(14);

    auto *card = new QFrame(&dialog);
    card->setObjectName(QStringLiteral("templateEditorCard"));
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(15, 15, 15, 15);
    layout->setSpacing(10);

    auto *nameLabel = new QLabel(QStringLiteral("模板名称"), card);
    nameLabel->setObjectName(QStringLiteral("templateEditorLabel"));
    auto *nameEdit = new QLineEdit(item.name, card);
    nameEdit->setObjectName(QStringLiteral("templateEditorNameInput"));
    nameEdit->setReadOnly(nameReadOnly);

    auto *contentLabel = new QLabel(QStringLiteral("模板内容"), card);
    contentLabel->setObjectName(QStringLiteral("templateEditorLabel"));
    auto *contentEdit = new QPlainTextEdit(item.content, card);
    contentEdit->setObjectName(QStringLiteral("templateEditorContent"));
    contentEdit->setMinimumHeight(240);

    layout->addWidget(nameLabel);
    layout->addWidget(nameEdit);
    layout->addWidget(contentLabel);
    layout->addWidget(contentEdit, 1);
    root->addWidget(card, 1);

    auto *buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(10);
    auto *saveButton = new QPushButton(QStringLiteral("保存"), &dialog);
    saveButton->setObjectName(QStringLiteral("writeButton"));
    auto *cancelButton = new QPushButton(QStringLiteral("取消"), &dialog);
    cancelButton->setObjectName(QStringLiteral("skipButton"));
    buttonLayout->addWidget(saveButton, 1);
    buttonLayout->addWidget(cancelButton, 1);
    root->addLayout(buttonLayout);

    connect(saveButton, &QPushButton::clicked, &dialog, [&dialog, nameEdit, contentEdit]() {
        if (nameEdit->text().trimmed().isEmpty() || contentEdit->toPlainText().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, QStringLiteral("无效模板"),
                                 QStringLiteral("模板名称和内容不能为空。"));
            return;
        }
        dialog.accept();
    });
    connect(cancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }

    item.name = nameEdit->text().trimmed();
    item.content = contentEdit->toPlainText().trimmed();
    return true;
}

void MainWindow::updateTemplateActionStates()
{
    const int index = m_templateCombo->currentIndex();
    const bool hasItem = index >= 0 && index < m_promptTemplates.size();
    m_editTemplateButton->setEnabled(hasItem);
    m_deleteTemplateButton->setEnabled(hasItem && m_promptTemplates.at(index).custom);
}

void MainWindow::addPromptTemplate()
{
    PromptTemplate item;
    item.custom = true;
    if (!openTemplateEditor(item, false, QStringLiteral("添加提示词模板"))) {
        return;
    }

    for (const PromptTemplate &existing : m_promptTemplates) {
        if (existing.name == item.name) {
            QMessageBox::warning(this, QStringLiteral("名称重复"),
                                 QStringLiteral("已存在同名模板，请换一个名称。"));
            return;
        }
    }

    auto custom = PromptTemplates::loadCustom();
    custom.push_back(item);
    PromptTemplates::saveCustom(custom);
    reloadPromptTemplates(-1);
    for (int i = 0; i < m_promptTemplates.size(); ++i) {
        if (m_promptTemplates.at(i).name == item.name) {
            m_templateCombo->setCurrentIndex(i);
            break;
        }
    }
    applySelectedTemplate();
}

void MainWindow::editPromptTemplate()
{
    const int index = m_templateCombo->currentIndex();
    if (index < 0 || index >= m_promptTemplates.size()) {
        return;
    }

    PromptTemplate item = m_promptTemplates.at(index);
    const QString originalName = item.name;
    const bool wasCustom = item.custom;

    if (!wasCustom) {
        const auto answer = QMessageBox::question(
            this, QStringLiteral("编辑模板"),
            QStringLiteral("内置模板不能直接修改。是否基于当前模板创建自定义副本？"));
        if (answer != QMessageBox::Yes) {
            return;
        }
        item.custom = true;
        item.name = originalName + QStringLiteral(" (自定义)");
    }

    if (!openTemplateEditor(item, false,
                            wasCustom ? QStringLiteral("编辑提示词模板")
                                      : QStringLiteral("创建自定义模板"))) {
        return;
    }

    for (const PromptTemplate &existing : m_promptTemplates) {
        if (existing.name == item.name && existing.name != originalName) {
            QMessageBox::warning(this, QStringLiteral("名称重复"),
                                 QStringLiteral("已存在同名模板，请换一个名称。"));
            return;
        }
    }

    auto custom = PromptTemplates::loadCustom();
    if (!wasCustom) {
        custom.push_back(item);
    } else {
        bool updated = false;
        for (PromptTemplate &stored : custom) {
            if (stored.name == originalName) {
                stored = item;
                updated = true;
                break;
            }
        }
        if (!updated) {
            return;
        }
    }

    PromptTemplates::saveCustom(custom);
    reloadPromptTemplates(index);
    for (int i = 0; i < m_promptTemplates.size(); ++i) {
        if (m_promptTemplates.at(i).name == item.name) {
            m_templateCombo->setCurrentIndex(i);
            break;
        }
    }
    applySelectedTemplate();
}

void MainWindow::deletePromptTemplate()
{
    const int index = m_templateCombo->currentIndex();
    if (index < 0 || index >= m_promptTemplates.size() || !m_promptTemplates.at(index).custom) {
        return;
    }

    const QString name = m_promptTemplates.at(index).name;
    const auto answer = QMessageBox::question(
        this, QStringLiteral("删除模板"),
        QStringLiteral("确定删除自定义模板「%1」吗？").arg(name));
    if (answer != QMessageBox::Yes) {
        return;
    }

    auto custom = PromptTemplates::loadCustom();
    QVector<PromptTemplate> remaining;
    remaining.reserve(custom.size());
    for (const PromptTemplate &stored : custom) {
        if (stored.name != name) {
            remaining.push_back(stored);
        }
    }
    PromptTemplates::saveCustom(remaining);
    reloadPromptTemplates(qMax(0, index - 1));
    applySelectedTemplate();
}

void MainWindow::toggleApiKeyVisible()
{
    const bool hidden = m_apiKeyEdit->echoMode() == QLineEdit::Password;
    m_apiKeyEdit->setEchoMode(hidden ? QLineEdit::Normal : QLineEdit::Password);
    m_toggleKeyButton->setText(hidden ? QStringLiteral("隐藏密钥") : QStringLiteral("显示密钥"));
}

void MainWindow::copyApiKey()
{
    const QString key = m_apiKeyEdit->text().trimmed();
    if (key.isEmpty()) {
        return;
    }
    QApplication::clipboard()->setText(key);
    appendLog(QStringLiteral("API Key 已复制到剪贴板"));
}

void MainWindow::validateApiKeyInput()
{
    const QString key = m_apiKeyEdit->text().trimmed();
    if (key.isEmpty()) {
        m_apiKeyErrorLabel->hide();
        m_apiKeyEdit->setProperty("invalid", QVariant(false));
    } else if (key.length() < 20 || !key.startsWith(QStringLiteral("sk-"))) {
        m_apiKeyErrorLabel->setText(QStringLiteral("密钥格式可能不正确，请检查是否为 DeepSeek API Key"));
        m_apiKeyErrorLabel->show();
        m_apiKeyEdit->setProperty("invalid", QVariant(true));
    } else {
        m_apiKeyErrorLabel->hide();
        m_apiKeyEdit->setProperty("invalid", QVariant(false));
    }
    m_apiKeyEdit->style()->unpolish(m_apiKeyEdit);
    m_apiKeyEdit->style()->polish(m_apiKeyEdit);
    updateStartButtonState();
}

void MainWindow::applyWordPreset()
{
    const auto *button = qobject_cast<QPushButton *>(sender());
    if (!button) {
        return;
    }
    const QString preset = button->property("preset").toString();
    const auto parts = preset.split('-');
    if (parts.size() != 2) {
        return;
    }
    m_wordMinSpin->setValue(parts.at(0).toInt());
    m_wordMaxSpin->setValue(parts.at(1).toInt());
    validateWordCountUI();
    saveSettings();
}

void MainWindow::validateWordCountUI()
{
    const int minWords = m_wordMinSpin->value();
    const int maxWords = m_wordMaxSpin->value();
    const bool invalid = minWords > maxWords;
    m_wordCountErrorLabel->setVisible(invalid);
    if (invalid) {
        m_wordCountErrorLabel->setText(QStringLiteral("最少字数不能大于最多字数"));
    }
    m_wordMinSpin->setProperty("invalid", invalid);
    m_wordMaxSpin->setProperty("invalid", invalid);
    m_wordMinSpin->style()->unpolish(m_wordMinSpin);
    m_wordMinSpin->style()->polish(m_wordMinSpin);
    m_wordMaxSpin->style()->unpolish(m_wordMaxSpin);
    m_wordMaxSpin->style()->polish(m_wordMaxSpin);
    updateStartButtonState();
    saveSettings();
}

void MainWindow::updateCharCount()
{
    const int count = m_promptEdit->toPlainText().size();
    m_charCountLabel->setText(QStringLiteral("%1 字").arg(count));
}

void MainWindow::formatPrompt()
{
    QString text = m_promptEdit->toPlainText().trimmed();
    text.replace(QRegularExpression(QStringLiteral("[\\r\\n]{3,}")), QStringLiteral("\n\n"));
    m_promptEdit->setPlainText(text);
    updateCharCount();
    saveSettings();
}

void MainWindow::clearPrompt()
{
    m_promptEdit->clear();
    updateCharCount();
    saveSettings();
}

void MainWindow::importPrompt()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("导入提示词"), {}, QStringLiteral("文本文件 (*.txt)"));
    if (path.isEmpty()) {
        return;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("导入失败"), QStringLiteral("无法读取文件"));
        return;
    }
    m_promptEdit->setPlainText(QString::fromUtf8(file.readAll()));
    updateCharCount();
    saveSettings();
}

void MainWindow::exportPrompt()
{
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出提示词"), QStringLiteral("prompt.txt"), QStringLiteral("文本文件 (*.txt)"));
    if (path.isEmpty()) {
        return;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)
        || file.write(m_promptEdit->toPlainText().toUtf8()) < 0
        || !file.commit()) {
        QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("无法安全写入文件：%1").arg(file.errorString()));
    }
}

void MainWindow::openFullscreenPrompt()
{
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("全屏编辑提示词"));
    dialog.resize(960, 640);
    auto *layout = new QVBoxLayout(&dialog);
    auto *edit = new QPlainTextEdit(m_promptEdit->toPlainText(), &dialog);
    edit->setObjectName(QStringLiteral("promptEdit"));
    layout->addWidget(edit);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() == QDialog::Accepted) {
        m_promptEdit->setPlainText(edit->toPlainText());
        updateCharCount();
        saveSettings();
    }
}

void MainWindow::clearLog()
{
    m_logEdit->clear();
}

void MainWindow::copyLog()
{
    QApplication::clipboard()->setText(m_logEdit->toPlainText());
}

void MainWindow::exportLog()
{
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出日志"), QStringLiteral("run-log.txt"), QStringLiteral("文本文件 (*.txt)"));
    if (path.isEmpty()) {
        return;
    }
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)
        || file.write(m_logEdit->toPlainText().toUtf8()) < 0
        || !file.commit()) {
        QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("无法安全写入文件：%1").arg(file.errorString()));
    }
}

void MainWindow::updateExportResultsButtonState()
{
    if (!m_exportResultsButton) {
        return;
    }
    m_exportResultsButton->setEnabled(!m_batchResults.isEmpty());
}

void MainWindow::recordBatchResult(const QFileInfo &fileInfo, int score)
{
    if (m_batchFileCount <= 1) {
        return;
    }

    BatchResultRecord record;
    record.score = score;

    DocxReportInfo info;
    QString readError;
    if (DocxHandler::readReportInfo(fileInfo.absoluteFilePath(), info, readError)) {
        record.studentId = info.studentId.trimmed();
        record.studentName = info.studentName.trimmed();
    }
    fillStudentInfoFromFilename(fileInfo.fileName(), record.studentId, record.studentName);

    m_batchResults.append(record);
    updateExportResultsButtonState();
}

void MainWindow::exportBatchResults()
{
    if (m_batchResults.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("导出成绩表"),
                                 QStringLiteral("当前没有可导出的批处理成绩记录。"));
        return;
    }

    QString defaultName = QStringLiteral("实验报告成绩表.csv");
    const QString pathValue = m_pathEdit->text().trimmed();
    if (!pathValue.isEmpty()) {
        const QFileInfo pathInfo(pathValue);
        const QString baseName = pathInfo.isDir() ? pathInfo.fileName() : pathInfo.completeBaseName();
        if (!baseName.isEmpty()) {
            defaultName = QStringLiteral("%1-成绩表.csv").arg(baseName);
        }
    }

    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出成绩表"), defaultName, QStringLiteral("CSV 表格 (*.csv)"));
    if (path.isEmpty()) {
        return;
    }

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("无法写入文件"));
        return;
    }

    QByteArray content;
    content.append("\xEF\xBB\xBF");
    content.append(QStringLiteral("学号,姓名,成绩\n").toUtf8());
    for (const BatchResultRecord &record : m_batchResults) {
        const QString line = QStringLiteral("%1,%2,%3\n")
                                 .arg(csvEscapeField(record.studentId),
                                      csvEscapeField(record.studentName),
                                      QString::number(record.score));
        content.append(line.toUtf8());
    }

    if (file.write(content) != content.size() || !file.commit()) {
        QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("无法安全写入文件：%1").arg(file.errorString()));
        return;
    }

    appendLog(QStringLiteral("成绩表已导出：%1（共 %2 条）").arg(path).arg(m_batchResults.size()),
              QStringLiteral("success"));
    QMessageBox::information(this, QStringLiteral("导出成功"),
                             QStringLiteral("已导出 %1 条记录到：\n%2")
                                 .arg(m_batchResults.size())
                                 .arg(path));
}

void MainWindow::offerBatchResultsExport()
{
    updateExportResultsButtonState();
    if (m_batchResults.isEmpty()) {
        return;
    }

    const auto answer = QMessageBox::question(
        this,
        QStringLiteral("导出成绩表"),
        QStringLiteral("批处理已完成，是否导出 CSV 成绩表？\n共 %1 条成功记录。").arg(m_batchResults.size()),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::Yes);
    if (answer == QMessageBox::Yes) {
        exportBatchResults();
    }
}

void MainWindow::updateStartButtonState()
{
    const bool hasKey = !m_apiKeyEdit->text().trimmed().isEmpty();
    const bool hasPath = !m_pathEdit->text().trimmed().isEmpty();
    QString wordError;
    const bool validWords = validateWordCountRange(wordError);
    const bool canStart = hasKey && hasPath && validWords;

    m_startButton->setEnabled(canStart);
    if (!hasKey) {
        m_startButton->setToolTip(QStringLiteral("请填写 DeepSeek API Key"));
    } else if (!hasPath) {
        m_startButton->setToolTip(QStringLiteral("请选择 docx 文件或文件夹"));
    } else if (!validWords) {
        m_startButton->setToolTip(wordError);
    } else {
        m_startButton->setToolTip(QString());
    }
}

bool MainWindow::validateWordCountRange(QString &error) const
{
    const int minWords = m_wordMinSpin->value();
    const int maxWords = m_wordMaxSpin->value();
    if (minWords <= 0 || maxWords <= 0) {
        error = QStringLiteral("评语字数必须大于 0");
        return false;
    }
    if (minWords > maxWords) {
        error = QStringLiteral("最少字数不能大于最多字数");
        return false;
    }
    return true;
}

MainWindow::WordCountRange MainWindow::currentWordCountRange() const
{
    return {m_wordMinSpin->value(), m_wordMaxSpin->value()};
}

void MainWindow::reloadCommentFontCombo()
{
    if (!m_commentFontCombo) {
        return;
    }

    const QString currentFamily = m_commentFontCombo->currentData().toString();
    m_commentFontCombo->blockSignals(true);
    m_commentFontCombo->clear();

    const QFontDatabase fontDb;
    bool hasPreset = false;
    for (const CommentFontPreset &preset : kCommentFontPresets) {
        const QString family = QString::fromUtf8(preset.family);
        if (!fontDb.hasFamily(family)) {
            continue;
        }

        hasPreset = true;
        QString label = family;
        if (preset.handwriting) {
            label += QStringLiteral(" · 手写");
        }
        m_commentFontCombo->addItem(label, family);
        const int index = m_commentFontCombo->count() - 1;
        m_commentFontCombo->setItemData(index, preset.sizePt, Qt::UserRole + 1);
    }

    if (!hasPreset) {
        m_commentFontCombo->addItem(QStringLiteral("宋体"), QStringLiteral("宋体"));
        m_commentFontCombo->setItemData(0, 14, Qt::UserRole + 1);
    }

    int index = m_commentFontCombo->findData(currentFamily);
    if (index < 0) {
        index = m_commentFontCombo->findData(QStringLiteral("宋体"));
    }
    if (index < 0) {
        index = 0;
    }
    m_commentFontCombo->setCurrentIndex(index);
    m_commentFontCombo->blockSignals(false);
}

CommentFontStyle MainWindow::currentCommentFontStyle() const
{
    CommentFontStyle style;
    if (!m_commentFontCombo || m_commentFontCombo->count() == 0) {
        return style;
    }

    style.family = m_commentFontCombo->currentData().toString();
    style.sizePt = m_commentFontCombo->currentData(Qt::UserRole + 1).toInt();
    if (style.family.isEmpty()) {
        style.family = QStringLiteral("宋体");
    }
    if (style.sizePt <= 0) {
        style.sizePt = 14;
    }
    return style;
}

TeacherSignatureOptions MainWindow::currentTeacherSignatureOptions() const
{
    TeacherSignatureOptions options;
    if (!m_signaturePathEdit || !m_signatureCheckBox) {
        return options;
    }

    options.imagePath = m_signaturePathEdit->text().trimmed();
    options.enabled = m_signatureCheckBox->isChecked() && !options.imagePath.isEmpty();
    return options;
}

void MainWindow::updateTeacherSignaturePreview()
{
    if (!m_signaturePreviewLabel || !m_signatureCheckBox || !m_signaturePathEdit) {
        return;
    }

    const QString path = m_signaturePathEdit->text().trimmed();
    const bool hasPath = !path.isEmpty() && QFileInfo::exists(path);
    m_signatureCheckBox->setEnabled(hasPath);
    if (!hasPath) {
        m_signatureCheckBox->setChecked(false);
        m_signaturePreviewLabel->hide();
        m_signaturePreviewLabel->clear();
        return;
    }

    QPixmap pixmap(path);
    if (pixmap.isNull()) {
        m_signaturePreviewLabel->setText(QStringLiteral("无法预览该图片"));
        m_signaturePreviewLabel->show();
        return;
    }

    m_signaturePreviewLabel->setPixmap(
        pixmap.scaled(160, 48, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    m_signaturePreviewLabel->show();
}

void MainWindow::browseTeacherSignature()
{
    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("选择教师签名图片"),
        m_signaturePathEdit->text().trimmed(),
        QStringLiteral("图片文件 (*.png *.jpg *.jpeg)"));
    if (path.isEmpty()) {
        return;
    }

    m_signaturePathEdit->setText(path);
    m_signatureCheckBox->setChecked(true);
    updateTeacherSignaturePreview();
    saveSettings();
}

void MainWindow::clearTeacherSignature()
{
    m_signaturePathEdit->clear();
    m_signatureCheckBox->setChecked(false);
    updateTeacherSignaturePreview();
    saveSettings();
}

void MainWindow::appendLog(const QString &text, const QString &level)
{
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    const QString timestampColor = m_darkMode ? QStringLiteral("#64748b") : QStringLiteral("#94a3b8");
    QString color = m_darkMode ? QStringLiteral("#94a3b8") : QStringLiteral("#475569");
    if (level == QStringLiteral("success")) {
        color = m_darkMode ? QStringLiteral("#4ade80") : QStringLiteral("#16a34a");
    } else if (level == QStringLiteral("error")) {
        color = m_darkMode ? QStringLiteral("#f87171") : QStringLiteral("#dc2626");
    } else if (level == QStringLiteral("warn")) {
        color = m_darkMode ? QStringLiteral("#fbbf24") : QStringLiteral("#d97706");
    }
    m_logEdit->append(QStringLiteral("<span style='color:%1;'>[%2]</span> <span style='color:%3;'>%4</span>")
                          .arg(timestampColor, timestamp, color, text.toHtmlEscaped()));
}

void MainWindow::setProcessingEnabled(bool enabled)
{
    m_batchRunning = !enabled;
    if (enabled) {
        m_batchPaused = false;
        m_batchCancelled = false;
    }

    m_modeCombo->setEnabled(enabled);
    m_teacherNameEdit->setEnabled(enabled);
    m_experimentDateEdit->setEnabled(enabled);
    m_pathEdit->setEnabled(enabled);
    m_browseButton->setEnabled(enabled);
    m_openFolderButton->setEnabled(enabled);
    m_clearPathButton->setEnabled(enabled);
    m_apiUrlEdit->setEnabled(enabled);
    m_apiKeyEdit->setEnabled(enabled);
    m_templateCombo->setEnabled(enabled);
    m_commentFontCombo->setEnabled(enabled);
    m_wordMinSpin->setEnabled(enabled);
    m_wordMaxSpin->setEnabled(enabled);
    m_promptEdit->setEnabled(enabled);
    m_toggleKeyButton->setEnabled(enabled);
    m_copyKeyButton->setEnabled(enabled);
    if (m_signaturePathEdit) {
        m_signaturePathEdit->setEnabled(enabled);
    }
    if (m_browseSignatureButton) {
        m_browseSignatureButton->setEnabled(enabled);
    }
    if (m_clearSignatureButton) {
        m_clearSignatureButton->setEnabled(enabled);
    }
    if (m_signatureCheckBox) {
        m_signatureCheckBox->setEnabled(enabled && !m_signaturePathEdit->text().trimmed().isEmpty());
    }
    m_addTemplateButton->setEnabled(enabled);
    m_previewFileCombo->setEnabled(enabled);
    m_previewRefreshButton->setEnabled(enabled);
    m_previewOpenButton->setEnabled(enabled);

    if (enabled) {
        updateTemplateActionStates();
        updateStartButtonState();
        updateExportResultsButtonState();
    } else {
        m_editTemplateButton->setEnabled(false);
        m_deleteTemplateButton->setEnabled(false);
        m_startButton->setEnabled(false);
        if (m_exportResultsButton) {
            m_exportResultsButton->setEnabled(false);
        }
    }
    updateBatchControlState();
}

void MainWindow::updateBatchControlState()
{
    emit batchControlStateChanged();
}

void MainWindow::waitWhilePaused()
{
    while (m_batchPaused && !m_batchCancelled) {
        QApplication::processEvents();
        QThread::msleep(50);
    }
}

bool MainWindow::confirmBatchProcessing(int fileCount) const
{
    constexpr int kBatchConfirmThreshold = 5;
    if (fileCount < kBatchConfirmThreshold) {
        return true;
    }

    const auto answer = QMessageBox::question(
        const_cast<MainWindow *>(this),
        QStringLiteral("确认批量处理"),
        QStringLiteral("即将批量处理 %1 个 docx 文件。\n\n"
                       "此操作将逐份调用 DeepSeek API，并写入 Word 文档中的教师评语、"
                       "指导教师与日期字段。\n\n"
                       "是否继续？")
            .arg(fileCount),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    return answer == QMessageBox::Yes;
}

void MainWindow::pauseBatchProcessing()
{
    if (!m_batchRunning || m_batchPaused) {
        return;
    }
    m_batchPaused = true;
    appendLog(QStringLiteral("任务已暂停，点击「继续」恢复处理"), QStringLiteral("warn"));
    updateBatchControlState();
    refreshProgressDetail();
}

void MainWindow::resumeBatchProcessing()
{
    if (!m_batchRunning || !m_batchPaused) {
        return;
    }
    m_batchPaused = false;
    appendLog(QStringLiteral("任务已继续"));
    updateBatchControlState();
    refreshProgressDetail();
}

void MainWindow::stopBatchProcessing()
{
    if (!m_batchRunning) {
        return;
    }

    const auto answer = QMessageBox::question(
        this,
        QStringLiteral("终止任务"),
        QStringLiteral("确定终止剩余文件的批处理吗？\n\n"
                       "当前正在处理的文件会完成后停止，不会关闭软件。"),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }

    m_batchCancelled = true;
    m_batchPaused = false;
    appendLog(QStringLiteral("正在终止任务，当前文件处理完成后停止…"), QStringLiteral("warn"));
    updateBatchControlState();
}

void MainWindow::updateProgress(int current, int total, const QString &currentFile)
{
    const int percent = total <= 0 ? 0 : (current * 100) / total;
    m_progressBar->setValue(percent);

    QString detail = QStringLiteral("等待开始...");
    if (total > 0 && current < total && !currentFile.isEmpty()) {
        int remainSec = 0;
        if (current > 0) {
            const qint64 elapsedMs = m_processTimer.elapsed();
            remainSec = static_cast<int>((elapsedMs / current) * (total - current) / 1000);
        }
        detail = QStringLiteral("正在处理：%1 | 已完成 %2/%3 份 | 预估剩余 %4 秒")
                     .arg(currentFile)
                     .arg(current)
                     .arg(total)
                     .arg(remainSec);
    } else if (total > 0 && current >= total) {
        detail = QStringLiteral("全部完成：%1/%2 份").arg(current).arg(total);
    } else if (m_batchCancelled && total > 0) {
        detail = QStringLiteral("任务已终止：已完成 %1/%2 份").arg(current).arg(total);
    }

    if (m_batchPaused && m_batchRunning) {
        detail = QStringLiteral("已暂停 | %1").arg(detail);
    }

    const int labelWidth = m_progressDetailLabel->width() > 0 ? m_progressDetailLabel->width() : 480;
    m_progressDetailLabel->setText(
        QFontMetrics(m_progressDetailLabel->font()).elidedText(detail, Qt::ElideMiddle, labelWidth));

    m_lastProgressCurrent = current;
    m_lastProgressTotal = total;
    m_lastProgressFile = currentFile;
}

void MainWindow::refreshProgressDetail()
{
    updateProgress(m_lastProgressCurrent, m_lastProgressTotal, m_lastProgressFile);
}

QFileInfoList MainWindow::collectTargetFiles(QString &error) const
{
    const QString pathValue = m_pathEdit->text().trimmed();
    if (pathValue.isEmpty()) {
        error = QStringLiteral("请先选择报告路径");
        return {};
    }

    const bool singleFile = m_modeCombo->currentData().toString() == QStringLiteral("file");
    if (singleFile) {
        QFileInfo fileInfo(pathValue);
        if (!fileInfo.exists() || !fileInfo.isFile()) {
            error = QStringLiteral("文件不存在");
            return {};
        }
        if (fileInfo.suffix().compare(QStringLiteral("docx"), Qt::CaseInsensitive) != 0) {
            error = QStringLiteral("请选择 docx 格式文件");
            return {};
        }
        return {fileInfo};
    }

    QDir dir(pathValue);
    if (!dir.exists()) {
        error = QStringLiteral("文件夹不存在");
        return {};
    }

    const QFileInfoList files = dir.entryInfoList(
        QStringList{QStringLiteral("*.docx")}, QDir::Files, QDir::Name);
    if (files.isEmpty()) {
        error = QStringLiteral("该文件夹中没有 docx 文件");
    }
    return files;
}

bool MainWindow::isAutoTemplateSelected() const
{
    const int index = m_templateCombo->currentIndex();
    return index >= 0 && index < m_promptTemplates.size()
           && PromptTemplates::isAutoTemplate(m_promptTemplates.at(index).name);
}

QString MainWindow::resolvePromptForFile(const QString &filePath, QString &error) const
{
    if (isAutoTemplateSelected()) {
        DocxReportInfo info;
        if (!DocxHandler::readReportInfo(filePath, info, error)) {
            return {};
        }
        return DocxHandler::buildAutoPromptFromReport(info);
    }
    return m_promptEdit->toPlainText().trimmed();
}

bool MainWindow::processSingleFile(const QFileInfo &fileInfo,
                                   const QString &apiUrl,
                                   const QString &apiKey,
                                   const QString &teacherName,
                                   const QString &experimentDate,
                                   const WordCountRange &range,
                                   DeepSeekClient &client,
                                   bool &success)
{
    const QString filePath = fileInfo.absoluteFilePath();
    appendLog(QStringLiteral("正在处理：%1").arg(fileInfo.fileName()));

    QString resolveError;
    const QString effectivePrompt = resolvePromptForFile(filePath, resolveError);
    if (effectivePrompt.isEmpty()) {
        appendLog(QStringLiteral("读取报告失败：%1").arg(resolveError), QStringLiteral("error"));
        QMessageBox::warning(this, QStringLiteral("读取失败"),
                             QStringLiteral("文件 %1 无法读取正文：%2")
                                 .arg(fileInfo.fileName(), resolveError));
        return false;
    }
    if (isAutoTemplateSelected()) {
        appendLog(QStringLiteral("已根据报告内容自动生成提示词"), QStringLiteral("info"));
    }

    int score = 0;
    QString error;
    QString scoreSummary;
    bool aiScored = false;
    bool shouldWriteScore = false;

    const bool batchMode = m_batchFileCount > 1;

    if (DocxHandler::extractScore(filePath, score, error)) {
        appendLog(QStringLiteral("读取成绩：%1 分").arg(score));
    } else {
        appendLog(QStringLiteral("文档尚无成绩，启动 AI 多维度评分…"));
        DocxReportInfo reportInfo;
        QString readError;
        if (!DocxHandler::readReportInfo(filePath, reportInfo, readError)) {
            appendLog(QStringLiteral("读取报告失败：%1").arg(readError), QStringLiteral("error"));
            QMessageBox::warning(this, QStringLiteral("读取失败"),
                                 QStringLiteral("文件 %1 无法读取正文：%2")
                                     .arg(fileInfo.fileName(), readError));
            return false;
        }

        while (true) {
            AiScoreResult aiResult =
                client.evaluateReport(apiUrl, apiKey, effectivePrompt, reportInfo.previewText, teacherName,
                                      experimentDate, error);
            if (!aiResult.ok) {
                appendLog(QStringLiteral("AI 评分失败：%1").arg(error), QStringLiteral("error"));
                QMessageBox::warning(this, QStringLiteral("评分失败"),
                                     QStringLiteral("AI 评分失败：%1").arg(error));
                return false;
            }



            auto applyAiScore = [&](const AiScoreResult &result, int finalScore, bool writeScore) {
                score = qBound(0, finalScore, 100);
                shouldWriteScore = writeScore;
                aiScored = true;

                QStringList summaryLines;
                for (const ScoreDimension &dimension : result.dimensions) {
                    summaryLines.append(QStringLiteral("%1 %2/%3：%4")
                                            .arg(dimension.name)
                                            .arg(dimension.score)
                                            .arg(dimension.maxScore)
                                            .arg(dimension.comment));
                }
                if (!result.summary.isEmpty()) {
                    summaryLines.append(QStringLiteral("综合：%1").arg(result.summary));
                }
                scoreSummary = summaryLines.join(QStringLiteral("\n"));
                appendLog(QStringLiteral("AI 评分：%1 分").arg(score), QStringLiteral("success"));
                appendLog(scoreSummary);
            };

            if (m_batchAutoScore) {
                applyAiScore(aiResult, aiResult.totalScore, true);
                appendLog(QStringLiteral("一键评分：已自动确认 %1 分").arg(score));
                break;
            }

            ScoreReviewDialog scoreDialog(fileInfo.fileName(), aiResult, this, batchMode);
            if (scoreDialog.exec() != QDialog::Accepted) {
                appendLog(QStringLiteral("已跳过：%1").arg(fileInfo.fileName()), QStringLiteral("warn"));
                return false;
            }
            if (scoreDialog.action() == ScoreReviewAction::ReEvaluate) {
                appendLog(QStringLiteral("重新 AI 评分：%1").arg(fileInfo.fileName()));
                continue;
            }

            if (scoreDialog.action() == ScoreReviewAction::AcceptAll) {
                m_batchAutoScore = true;
                appendLog(QStringLiteral("已启用一键评分，后续文件将自动确认 AI 评分"), QStringLiteral("info"));
            }

            applyAiScore(aiResult, scoreDialog.finalScore(), scoreDialog.writeScoreToDocument());
            break;
        }
    }

    if (!DocxHandler::writeTeacherAndDate(filePath, teacherName, experimentDate, error)) {
        appendLog(QStringLiteral("写入批阅人/日期失败：%1").arg(error), QStringLiteral("error"));
        QMessageBox::warning(this, QStringLiteral("写入失败"),
                             QStringLiteral("文件 %1 写入批阅人或日期失败：%2").arg(fileInfo.fileName(), error));
        return false;
    }
    if (!teacherName.trimmed().isEmpty()) {
        appendLog(QStringLiteral("已写入批阅人/指导教师"));
    }
    if (!experimentDate.trimmed().isEmpty()) {
        appendLog(QStringLiteral("已写入批阅日期/实验日期"));
    }

    if (shouldWriteScore) {
        if (!DocxHandler::writeScore(filePath, score, error)) {
            appendLog(QStringLiteral("写入成绩失败：%1").arg(error), QStringLiteral("error"));
            QMessageBox::warning(this, QStringLiteral("写入失败"),
                                 QStringLiteral("文件 %1 写入成绩失败：%2").arg(fileInfo.fileName(), error));
            return false;
        }
        appendLog(QStringLiteral("AI 评分已写入文档：%1 分").arg(score), QStringLiteral("success"));
    }

    QString comment;
    while (true) {
        comment = client.generateComment(apiUrl, apiKey, effectivePrompt, score, range.minWords, range.maxWords,
                                         teacherName, experimentDate, scoreSummary, error);
        if (comment.isEmpty()) {
            appendLog(QStringLiteral("生成评语失败：%1").arg(error), QStringLiteral("error"));
            QMessageBox::warning(this, QStringLiteral("接口错误"),
                                 QStringLiteral("生成评语失败：%1").arg(error));
            return false;
        }

        if (m_batchAutoWrite) {
            appendLog(QStringLiteral("一键写入：%1").arg(comment));
            break;
        }

        CommentReviewDialog dialog(fileInfo.fileName(), score, comment, this, batchMode, aiScored);
        if (dialog.exec() != QDialog::Accepted) {
            appendLog(QStringLiteral("已跳过：%1").arg(fileInfo.fileName()), QStringLiteral("warn"));
            return false;
        }

        if (dialog.action() == ReviewAction::Regenerate) {
            appendLog(QStringLiteral("重新生成评语：%1").arg(fileInfo.fileName()));
            continue;
        }

        if (dialog.action() == ReviewAction::WriteAll) {
            m_batchAutoWrite = true;
            appendLog(QStringLiteral("已启用一键写入，后续文件将自动写入 AI 评语"), QStringLiteral("info"));
        }

        comment = dialog.comment();
        if (comment.isEmpty()) {
            appendLog(QStringLiteral("评语为空，已跳过：%1").arg(fileInfo.fileName()), QStringLiteral("warn"));
            return false;
        }
        break;
    }

    QString signatureNote;
    if (!DocxHandler::writeComment(filePath, comment, error, currentCommentFontStyle(),
                                   currentTeacherSignatureOptions(), experimentDate, &signatureNote)) {
        appendLog(QStringLiteral("写入评语失败：%1").arg(error), QStringLiteral("error"));
        QMessageBox::warning(this, QStringLiteral("写入失败"),
                             QStringLiteral("写入 %1 失败：%2").arg(fileInfo.fileName(), error));
        return false;
    }

    appendLog(QStringLiteral("评语已写入：%1").arg(comment), QStringLiteral("success"));
    if (!signatureNote.isEmpty()) {
        appendLog(signatureNote, QStringLiteral("warn"));
    } else if (currentTeacherSignatureOptions().enabled) {
        appendLog(QStringLiteral("教师签名已附加到评语下方"), QStringLiteral("info"));
    }
    success = true;
    recordBatchResult(fileInfo, score);
    showPreviewForCurrentFile();
    return true;
}

void MainWindow::startProcessing()
{
    const QString apiUrl = m_apiUrlEdit->text().trimmed();
    const QString apiKey = m_apiKeyEdit->text().trimmed();

    if (apiUrl.isEmpty() || apiKey.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请完善 API 配置"));
        return;
    }
    if (!isAutoTemplateSelected() && m_promptEdit->toPlainText().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请完善 API 与提示词配置"));
        return;
    }

    QString wordCountError;
    if (!validateWordCountRange(wordCountError)) {
        QMessageBox::warning(this, QStringLiteral("提示"), wordCountError);
        return;
    }

    QString collectError;
    const QFileInfoList files = collectTargetFiles(collectError);
    if (files.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), collectError);
        return;
    }

    if (!confirmBatchProcessing(files.size())) {
        return;
    }

    saveSettings();
    m_logEdit->clear();
    m_batchResults.clear();
    updateExportResultsButtonState();
    m_batchAutoScore = false;
    m_batchAutoWrite = false;
    appendLog(QStringLiteral("共 %1 个文件，评语 %2~%3 字，开始处理...")
                  .arg(files.size())
                  .arg(m_wordMinSpin->value())
                  .arg(m_wordMaxSpin->value()));
    setProcessingEnabled(false);
    m_batchFileCount = files.size();
    m_processTimer.start();
    updateProgress(0, files.size());

    DeepSeekClient client(this);
    const WordCountRange range = currentWordCountRange();
    const QString teacherName = m_teacherNameEdit->text().trimmed();
    const QString experimentDate = currentExperimentDateText();
    int successCount = 0;
    int processedCount = 0;

    for (int i = 0; i < files.size(); ++i) {
        if (m_batchCancelled) {
            break;
        }
        waitWhilePaused();
        if (m_batchCancelled) {
            break;
        }

        updateProgress(processedCount, files.size(), files.at(i).fileName());
        bool success = false;
        processSingleFile(files.at(i), apiUrl, apiKey, teacherName, experimentDate, range, client,
                          success);
        ++processedCount;
        if (success) {
            ++successCount;
        }
        updateProgress(processedCount, files.size(), files.at(i).fileName());
    }

    const bool cancelled = m_batchCancelled;
    const bool multiFileBatch = files.size() > 1;
    m_batchFileCount = 0;
    setProcessingEnabled(true);

    if (cancelled) {
        appendLog(QStringLiteral("任务已终止：成功 %1，已完成 %2/%3")
                      .arg(successCount)
                      .arg(processedCount)
                      .arg(files.size()),
                  QStringLiteral("warn"));
        QMessageBox::information(
            this,
            QStringLiteral("任务已终止"),
            QStringLiteral("批处理已终止。\n成功 %1 个，已完成 %2/%3 个。")
                .arg(successCount)
                .arg(processedCount)
                .arg(files.size()));
        if (multiFileBatch) {
            offerBatchResultsExport();
        }
        return;
    }

    appendLog(QStringLiteral("处理完成：成功 %1，失败/跳过 %2")
                  .arg(successCount)
                  .arg(files.size() - successCount),
              successCount == files.size() ? QStringLiteral("success") : QStringLiteral("info"));

    QMessageBox::information(
        this,
        QStringLiteral("完成"),
        QStringLiteral("成功 %1 个，失败/跳过 %2 个。")
            .arg(successCount)
            .arg(files.size() - successCount));

    if (multiFileBatch) {
        offerBatchResultsExport();
    }
}
