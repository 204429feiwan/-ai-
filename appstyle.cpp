#include "appstyle.h"

namespace {

QString lightStylesheet()
{
    return QStringLiteral(R"(
QMainWindow {
    background: #f0f2f5;
}

QWidget#centralWidget {
    background: transparent;
}

QLabel {
    color: #334155;
    font-family: "Microsoft YaHei UI", "Source Han Sans SC", sans-serif;
}

/* ===== 顶部标题 ===== */
QFrame#headerCard {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                                stop:0 #5086ff, stop:1 #6b9dff);
    border-radius: 8px;
}

QLabel#titleLabel {
    color: #ffffff;
    font-size: 12pt;
    font-weight: 700;
    qproperty-alignment: AlignCenter;
}

QLabel#subtitleLabel {
    color: rgba(255, 255, 255, 0.9);
    font-size: 8pt;
    qproperty-alignment: AlignCenter;
}

QPushButton#themeToggleButton {
    min-height: 26px;
    max-height: 26px;
    background: rgba(255, 255, 255, 0.14);
    color: #ffffff;
    border: 1px solid rgba(255, 255, 255, 0.35);
    border-radius: 6px;
    padding: 0 12px;
    font-size: 9pt;
    font-weight: 600;
}

QPushButton#themeToggleButton:hover {
    background: rgba(255, 255, 255, 0.24);
}

/* ===== 配置卡片 ===== */
QFrame#configCard {
    background: #f7f8fa;
    border: 1px solid #e4e7ec;
    border-radius: 8px;
}

QLabel#configCardTitle {
    color: #1e293b;
    font-size: 10.5pt;
    font-weight: 700;
    padding-bottom: 2px;
    border-bottom: 1px solid #e4e7ec;
    margin-bottom: 4px;
}

QLabel#fieldLabel {
    color: #64748b;
    font-size: 9pt;
    font-weight: 600;
}

QLabel#errorHint {
    color: #dc2626;
    font-size: 8.5pt;
}

QLabel#sectionTitle {
    color: #1e293b;
    font-size: 11pt;
    font-weight: 700;
}

QLabel#charCountLabel {
    color: #64748b;
    font-size: 9pt;
}

/* ===== 提示词区 ===== */
QFrame#promptCard {
    background: #ffffff;
    border: 1px solid #e4e7ec;
    border-radius: 8px;
}

QPlainTextEdit#promptEdit {
    background: #ffffff;
    border: 1px solid #d0d5dd;
    border-radius: 6px;
    padding: 12px;
    color: #1e293b;
    font-size: 10.5pt;
    selection-background-color: #bfdbfe;
}

QPlainTextEdit#promptEdit:focus {
    border: 1px solid #5086ff;
}

/* ===== 输入控件 ===== */
QLineEdit#configInput, QComboBox#configInput, QSpinBox#configInput, QDateEdit#configInput {
    min-height: 36px;
    max-height: 36px;
    background: #ffffff;
    border: 1px solid #d0d5dd;
    border-radius: 6px;
    padding: 0 10px;
    color: #1e293b;
    font-size: 10pt;
}

QLineEdit#configInput:focus, QComboBox#configInput:focus, QSpinBox#configInput:focus,
QDateEdit#configInput:focus {
    border: 1px solid #5086ff;
}

QDateEdit#configInput QLineEdit {
    color: #1e293b;
    background: transparent;
    border: none;
    padding: 0;
    selection-background-color: #bfdbfe;
}

QLineEdit#configInput[invalid="true"], QSpinBox#configInput[invalid="true"] {
    border: 1px solid #dc2626;
}

QComboBox::drop-down {
    border: none;
    width: 24px;
}

QComboBox::down-arrow {
    image: none;
    border-left: 5px solid transparent;
    border-right: 5px solid transparent;
    border-top: 6px solid #64748b;
    margin-right: 8px;
}

QComboBox QAbstractItemView,
QListView#comboPopupList {
    background-color: #ffffff;
    color: #1e293b;
    border: 2px solid #5086ff;
    border-radius: 6px;
    padding: 4px;
    outline: none;
    selection-background-color: #5086ff;
    selection-color: #ffffff;
}

QComboBox QAbstractItemView::item,
QListView#comboPopupList::item {
    min-height: 32px;
    padding: 6px 12px;
    color: #1e293b;
    border-radius: 4px;
}

QComboBox QAbstractItemView::item:hover,
QListView#comboPopupList::item:hover {
    background-color: #eff6ff;
    color: #1e293b;
}

QComboBox QAbstractItemView::item:selected,
QListView#comboPopupList::item:selected {
    background-color: #5086ff;
    color: #ffffff;
}

/* ===== 按钮 ===== */
QPushButton#smallButton {
    min-height: 34px;
    max-height: 34px;
    background: #ffffff;
    color: #5086ff;
    border: 1px solid #bfdbfe;
    border-radius: 6px;
    padding: 0 12px;
    font-size: 9.5pt;
    font-weight: 600;
}

QPushButton#smallButton:hover {
    background: #eff6ff;
}

QPushButton#smallButton:pressed {
    background: #dbeafe;
}

QPushButton#smallButton:disabled {
    color: #94a3b8;
    background: #f8fafc;
    border: 1px solid #e2e8f0;
}

QPushButton#primaryButton {
    min-height: 42px;
    max-height: 42px;
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                                stop:0 #5086ff, stop:1 #7b61ff);
    color: #ffffff;
    border: none;
    border-radius: 6px;
    font-size: 11pt;
    font-weight: 700;
}

QPushButton#primaryButton:hover {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                                stop:0 #6a98ff, stop:1 #9278ff);
}

QPushButton#primaryButton:disabled {
    background: #cbd5e1;
    color: #94a3b8;
}

/* ===== 日志面板 ===== */
QFrame#logPanel {
    background: #ffffff;
    border: 1px solid #e4e7ec;
    border-radius: 8px;
}

QLabel#progressDetail {
    color: #475569;
    font-size: 9.5pt;
    min-height: 36px;
    max-height: 36px;
    padding: 0;
}

QProgressBar#progressBar {
    min-height: 10px;
    max-height: 10px;
    background: #e2e8f0;
    border: none;
    border-radius: 5px;
}

QProgressBar#progressBar::chunk {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                                stop:0 #3dd6c6, stop:1 #5086ff);
    border-radius: 5px;
}

QTextEdit#logEdit {
    background: #f8fafc;
    border: 1px solid #e2e8f0;
    border-radius: 6px;
    padding: 8px;
    color: #334155;
    font-family: "Consolas", "Courier New", monospace;
    font-size: 9.5pt;
}

QScrollBar:vertical {
    background: #f1f5f9;
    width: 8px;
    border-radius: 4px;
}

QScrollBar::handle:vertical {
    background: #cbd5e1;
    min-height: 20px;
    border-radius: 4px;
}

QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0;
}

/* ===== 老师 / 实验日期窗格 ===== */
QFrame#metaCard {
    background: #ffffff;
    border: 1px solid #e4e7ec;
    border-radius: 8px;
}

QLabel#metaLabel {
    color: #1e293b;
    font-size: 10.5pt;
    font-weight: 600;
    min-width: 72px;
}

QLineEdit#metaInput, QDateEdit#metaInput {
    min-height: 36px;
    max-height: 36px;
    background: #ffffff;
    border: 1px solid #5086ff;
    border-radius: 6px;
    padding: 0 10px;
    color: #1e293b;
    font-size: 10pt;
}

QLineEdit#metaInput:focus, QDateEdit#metaInput:focus {
    border: 1px solid #5086ff;
}

/* ===== 文件预览窗格 ===== */
QFrame#previewCard {
    background: #ffffff;
    border: 1px solid #e4e7ec;
    border-radius: 8px;
}

QLabel#previewMeta {
    color: #475569;
    font-size: 9.5pt;
}

QTextEdit#previewEdit {
    background: #f8fafc;
    border: 1px solid #e2e8f0;
    border-radius: 6px;
    padding: 10px 12px;
    color: #334155;
    font-size: 9.5pt;
    line-height: 1.55;
}

QLabel#signaturePreview {
    background: #ffffff;
    border: 1px dashed #cbd5e1;
    border-radius: 6px;
    padding: 4px;
}

QListWidget#previewFileList {
    background: #ffffff;
    border: 1px solid #e2e8f0;
    border-radius: 6px;
    color: #334155;
}

/* ===== 预览对话框 ===== */
QDialog#previewDialog, QDialog#previewImageDialog {
    background: #f5f7fb;
    color: #1e293b;
}

QLabel#previewImageZoom {
    background: #ffffff;
    border: 1px solid #e2e8f0;
    border-radius: 6px;
    padding: 8px;
}

QDialog#reviewDialog {
    background: #f5f7fb;
    color: #1e293b;
}

QFrame#reviewCard {
    background: #ffffff;
    border: 1px solid #e2e8f0;
    border-radius: 8px;
}

QDialog#reviewDialog QLabel#paramTitle {
    color: #1e293b;
    font-size: 10.5pt;
    font-weight: 700;
}

QDialog#reviewDialog QLabel#paramDesc {
    color: #475569;
    font-size: 10pt;
}

QDialog#reviewDialog QLabel#cardHint {
    color: #64748b;
    font-size: 9pt;
}

QPlainTextEdit#reviewCommentEdit {
    background: #ffffff;
    border: 1px solid #d0d5dd;
    border-radius: 6px;
    padding: 12px;
    color: #1e293b;
    font-size: 10.5pt;
    selection-background-color: #bfdbfe;
}

QPlainTextEdit#reviewCommentEdit:focus {
    border: 1px solid #5086ff;
}

QPushButton#writeButton {
    min-height: 40px;
    background: #5086ff;
    color: #ffffff;
    border: none;
    border-radius: 6px;
    font-weight: 700;
}

QPushButton#regenButton, QPushButton#skipButton {
    min-height: 40px;
    background: #ffffff;
    color: #5086ff;
    border: 1px solid #bfdbfe;
    border-radius: 6px;
    font-weight: 600;
}

QPushButton#regenButton:hover, QPushButton#skipButton:hover {
    background: #eff6ff;
}

QDialog#reviewDialog QPushButton#batchControlButton {
    min-height: 34px;
    max-height: 34px;
    min-width: 88px;
    background: #ffffff;
    color: #5086ff;
    border: 1px solid #bfdbfe;
    border-radius: 6px;
    padding: 0 12px;
    font-size: 9.5pt;
    font-weight: 600;
}

QDialog#scoreReviewDialog QPushButton#batchControlButton {
    min-height: 40px;
    background: #ffffff;
    color: #5086ff;
    border: 1px solid #bfdbfe;
    border-radius: 6px;
    font-weight: 600;
}

QDialog#reviewDialog QPushButton#batchControlButton:hover,
QDialog#scoreReviewDialog QPushButton#batchControlButton:hover {
    background: #eff6ff;
}

QDialog#reviewDialog QPushButton#batchControlButton:disabled,
QDialog#scoreReviewDialog QPushButton#batchControlButton:disabled {
    color: #94a3b8;
    background: #f8fafc;
    border: 1px solid #e2e8f0;
}

/* ===== 提示词模板编辑对话框 ===== */
QDialog#templateEditorDialog {
    background: #f5f7fb;
    color: #1e293b;
}

QFrame#templateEditorCard {
    background: #ffffff;
    border: 1px solid #e2e8f0;
    border-radius: 8px;
}

QDialog#templateEditorDialog QLabel#templateEditorLabel {
    color: #334155;
    font-size: 10pt;
    font-weight: 600;
}

QLineEdit#templateEditorNameInput {
    min-height: 36px;
    max-height: 36px;
    background: #ffffff;
    border: 1px solid #d0d5dd;
    border-radius: 6px;
    padding: 0 10px;
    color: #1e293b;
    font-size: 10pt;
}

QLineEdit#templateEditorNameInput:focus {
    border: 1px solid #5086ff;
}

QPlainTextEdit#templateEditorContent {
    background: #ffffff;
    border: 1px solid #d0d5dd;
    border-radius: 6px;
    padding: 12px;
    color: #1e293b;
    font-size: 10.5pt;
    selection-background-color: #bfdbfe;
}

QPlainTextEdit#templateEditorContent:focus {
    border: 1px solid #5086ff;
}

/* ===== AI 多维度评分对话框 ===== */
QDialog#scoreReviewDialog {
    background: #eef2f7;
    color: #1e293b;
}

QScrollArea#scoreScrollArea {
    background: transparent;
    border: none;
}

QWidget#scoreScrollContent {
    background: transparent;
}

QFrame#scoreFileBanner {
    background: #e8f0fe;
    border: 1px solid #bfdbfe;
    border-radius: 10px;
}

QLabel#scoreFileTitle {
    color: #1e40af;
    font-size: 10pt;
    font-weight: 700;
}

QLabel#scoreHintText {
    color: #475569;
    font-size: 8.5pt;
}

QFrame#scoreDimCard1 {
    background: #ffffff;
    border: 1px solid #dbeafe;
    border-left: 4px solid #5086ff;
    border-radius: 8px;
}

QFrame#scoreDimCard2 {
    background: #ffffff;
    border: 1px solid #bae6fd;
    border-left: 4px solid #0ea5e9;
    border-radius: 8px;
}

QFrame#scoreDimCard3 {
    background: #ffffff;
    border: 1px solid #ddd6fe;
    border-left: 4px solid #8b5cf6;
    border-radius: 8px;
}

QFrame#scoreDimCard4 {
    background: #ffffff;
    border: 1px solid #a7f3d0;
    border-left: 4px solid #10b981;
    border-radius: 8px;
}

QFrame#scoreDimCard5 {
    background: #ffffff;
    border: 1px solid #fde68a;
    border-left: 4px solid #f59e0b;
    border-radius: 8px;
}

QLabel#scoreDimIndex {
    color: #64748b;
    font-size: 8.5pt;
    font-weight: 600;
    min-width: 40px;
}

QLabel#scoreDimTitle {
    color: #1e293b;
    font-size: 9.5pt;
    font-weight: 700;
}

QLabel#scoreDimBadge {
    min-width: 52px;
    min-height: 24px;
    max-height: 24px;
    padding: 0 8px;
    border-radius: 12px;
    font-size: 9pt;
    font-weight: 700;
}

QFrame#scoreDimCard1 QLabel#scoreDimBadge {
    background: #eff6ff;
    color: #2563eb;
    border: 1px solid #bfdbfe;
}

QFrame#scoreDimCard2 QLabel#scoreDimBadge {
    background: #f0f9ff;
    color: #0284c7;
    border: 1px solid #bae6fd;
}

QFrame#scoreDimCard3 QLabel#scoreDimBadge {
    background: #f5f3ff;
    color: #7c3aed;
    border: 1px solid #ddd6fe;
}

QFrame#scoreDimCard4 QLabel#scoreDimBadge {
    background: #ecfdf5;
    color: #059669;
    border: 1px solid #a7f3d0;
}

QFrame#scoreDimCard5 QLabel#scoreDimBadge {
    background: #fffbeb;
    color: #d97706;
    border: 1px solid #fde68a;
}

QLabel#scoreDimComment {
    color: #475569;
    font-size: 8.5pt;
    padding-left: 0;
}

QFrame#scoreSummaryBox {
    background: #ecfdf5;
    border: 1px solid #a7f3d0;
    border-radius: 10px;
}

QLabel#scoreSummaryTitle {
    color: #047857;
    font-size: 9pt;
    font-weight: 700;
}

QLabel#scoreSummaryText {
    color: #065f46;
    font-size: 8.5pt;
}

QFrame#scoreTotalBox {
    background: #faf5ff;
    border: 1px solid #ddd6fe;
    border-radius: 10px;
}

QLabel#scoreTotalTitle {
    color: #6d28d9;
    font-size: 10pt;
    font-weight: 700;
}

QSpinBox#scoreTotalSpin {
    min-height: 32px;
    max-height: 32px;
    background: #ffffff;
    border: 2px solid #8b5cf6;
    border-radius: 8px;
    padding: 0 12px;
    color: #6d28d9;
    font-size: 12pt;
    font-weight: 700;
}

QCheckBox#scoreWriteCheck {
    color: #475569;
    font-size: 9.5pt;
    spacing: 8px;
}

QCheckBox#signatureAttachCheck {
    color: #1e293b;
    font-size: 9.5pt;
    font-weight: 600;
    spacing: 8px;
}

QCheckBox#signatureAttachCheck:disabled {
    color: #64748b;
}

QMessageBox {
    background: #ffffff;
}

QMessageBox QLabel {
    color: #1e293b;
}

QMessageBox QPushButton {
    min-width: 72px;
    min-height: 30px;
    background: #5086ff;
    color: white;
    border: none;
    border-radius: 6px;
}
)");
}

QString darkStylesheet()
{
    return QStringLiteral(R"(
QMainWindow {
    background: #12151c;
}

QWidget#centralWidget {
    background: transparent;
}

QLabel {
    color: #d8dee9;
    font-family: "Microsoft YaHei UI", "Source Han Sans SC", sans-serif;
}

QFrame#headerCard {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                                stop:0 #2f4f7a, stop:1 #3d6090);
    border-radius: 8px;
}

QLabel#titleLabel {
    color: #eef3fb;
    font-size: 12pt;
    font-weight: 700;
    qproperty-alignment: AlignCenter;
}

QLabel#subtitleLabel {
    color: rgba(238, 243, 251, 0.88);
    font-size: 8pt;
    qproperty-alignment: AlignCenter;
}

QPushButton#themeToggleButton {
    min-height: 26px;
    max-height: 26px;
    background: rgba(255, 255, 255, 0.1);
    color: #eef3fb;
    border: 1px solid rgba(255, 255, 255, 0.28);
    border-radius: 6px;
    padding: 0 12px;
    font-size: 9pt;
    font-weight: 600;
}

QPushButton#themeToggleButton:hover {
    background: rgba(255, 255, 255, 0.18);
}

QFrame#configCard {
    background: #1a1f28;
    border: 1px solid #2d3542;
    border-radius: 8px;
}

QLabel#configCardTitle {
    color: #eef3fb;
    font-size: 10.5pt;
    font-weight: 700;
    padding-bottom: 2px;
    border-bottom: 1px solid #2d3542;
    margin-bottom: 4px;
}

QLabel#fieldLabel {
    color: #94a3b8;
    font-size: 9pt;
    font-weight: 600;
}

QLabel#errorHint {
    color: #f87171;
    font-size: 8.5pt;
}

QLabel#sectionTitle {
    color: #eef3fb;
    font-size: 11pt;
    font-weight: 700;
}

QLabel#charCountLabel {
    color: #94a3b8;
    font-size: 9pt;
}

QFrame#promptCard {
    background: #1a1f28;
    border: 1px solid #2d3542;
    border-radius: 8px;
}

QPlainTextEdit#promptEdit {
    background: #141820;
    border: 1px solid #3a4354;
    border-radius: 6px;
    padding: 12px;
    color: #e2e8f0;
    font-size: 10.5pt;
    selection-background-color: #3b5998;
}

QPlainTextEdit#promptEdit:focus {
    border: 1px solid #6894ff;
}

QLineEdit#configInput, QComboBox#configInput, QSpinBox#configInput, QDateEdit#configInput {
    min-height: 36px;
    max-height: 36px;
    background: #141820;
    border: 1px solid #3a4354;
    border-radius: 6px;
    padding: 0 10px;
    color: #e2e8f0;
    font-size: 10pt;
}

QLineEdit#configInput:focus, QComboBox#configInput:focus, QSpinBox#configInput:focus,
QDateEdit#configInput:focus {
    border: 1px solid #6894ff;
}

QDateEdit#configInput QLineEdit {
    color: #e2e8f0;
    background: transparent;
    border: none;
    padding: 0;
    selection-background-color: #3b5998;
}

QLineEdit#configInput[invalid="true"], QSpinBox#configInput[invalid="true"] {
    border: 1px solid #f87171;
}

QComboBox::drop-down {
    border: none;
    width: 24px;
}

QComboBox::down-arrow {
    image: none;
    border-left: 5px solid transparent;
    border-right: 5px solid transparent;
    border-top: 6px solid #94a3b8;
    margin-right: 8px;
}

QComboBox QAbstractItemView,
QListView#comboPopupList {
    background-color: #1a1f28;
    color: #e2e8f0;
    border: 2px solid #6894ff;
    border-radius: 6px;
    padding: 4px;
    outline: none;
    selection-background-color: #5086ff;
    selection-color: #ffffff;
}

QComboBox QAbstractItemView::item,
QListView#comboPopupList::item {
    min-height: 32px;
    padding: 6px 12px;
    color: #e2e8f0;
    border-radius: 4px;
}

QComboBox QAbstractItemView::item:hover,
QListView#comboPopupList::item:hover {
    background-color: #252d3a;
    color: #eef3fb;
}

QComboBox QAbstractItemView::item:selected,
QListView#comboPopupList::item:selected {
    background-color: #5086ff;
    color: #ffffff;
}

QPushButton#smallButton {
    min-height: 34px;
    max-height: 34px;
    background: #141820;
    color: #8cb4ff;
    border: 1px solid #3d5270;
    border-radius: 6px;
    padding: 0 12px;
    font-size: 9.5pt;
    font-weight: 600;
}

QPushButton#smallButton:hover {
    background: #252d3a;
}

QPushButton#smallButton:pressed {
    background: #2f3848;
}

QPushButton#smallButton:disabled {
    color: #64748b;
    background: #181d26;
    border: 1px solid #2d3542;
}

QPushButton#primaryButton {
    min-height: 42px;
    max-height: 42px;
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                                stop:0 #5086ff, stop:1 #6b5fd4);
    color: #ffffff;
    border: none;
    border-radius: 6px;
    font-size: 11pt;
    font-weight: 700;
}

QPushButton#primaryButton:hover {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                                stop:0 #6898ff, stop:1 #8278e8);
}

QPushButton#primaryButton:disabled {
    background: #3a4354;
    color: #64748b;
}

QFrame#logPanel {
    background: #1a1f28;
    border: 1px solid #2d3542;
    border-radius: 8px;
}

QLabel#progressDetail {
    color: #94a3b8;
    font-size: 9.5pt;
    min-height: 36px;
    max-height: 36px;
    padding: 0;
}

QProgressBar#progressBar {
    min-height: 10px;
    max-height: 10px;
    background: #2d3542;
    border: none;
    border-radius: 5px;
}

QProgressBar#progressBar::chunk {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
                                stop:0 #3dd6c6, stop:1 #5086ff);
    border-radius: 5px;
}

QTextEdit#logEdit {
    background: #141820;
    border: 1px solid #2d3542;
    border-radius: 6px;
    padding: 8px;
    color: #cbd5e1;
    font-family: "Consolas", "Courier New", monospace;
    font-size: 9.5pt;
}

QScrollBar:vertical {
    background: #181d26;
    width: 8px;
    border-radius: 4px;
}

QScrollBar::handle:vertical {
    background: #475569;
    min-height: 20px;
    border-radius: 4px;
}

QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
    height: 0;
}

QLabel#metaLabel {
    color: #e2e8f0;
    font-size: 10.5pt;
    font-weight: 600;
    min-width: 72px;
}

QLineEdit#metaInput, QDateEdit#metaInput {
    min-height: 36px;
    max-height: 36px;
    background: #141820;
    border: 1px solid #5086ff;
    border-radius: 6px;
    padding: 0 10px;
    color: #e2e8f0;
    font-size: 10pt;
}

QLineEdit#metaInput:focus, QDateEdit#metaInput:focus {
    border: 1px solid #6894ff;
}

QFrame#previewCard {
    background: #1a1f28;
    border: 1px solid #2d3542;
    border-radius: 8px;
}

QLabel#previewMeta {
    color: #94a3b8;
    font-size: 9.5pt;
}

QTextEdit#previewEdit {
    background: #141820;
    border: 1px solid #2d3542;
    border-radius: 6px;
    padding: 10px 12px;
    color: #cbd5e1;
    font-size: 9.5pt;
    line-height: 1.55;
}

QLabel#signaturePreview {
    background: #141820;
    border: 1px dashed #3d5270;
    border-radius: 6px;
    padding: 4px;
}

QDialog#previewDialog, QDialog#previewImageDialog, QDialog#reviewDialog {
    background: #12151c;
    color: #e2e8f0;
}

QLabel#previewImageZoom {
    background: #141820;
    border: 1px solid #2d3542;
    border-radius: 6px;
    padding: 8px;
}

QFrame#reviewCard {
    background: #1a1f28;
    border: 1px solid #2d3542;
    border-radius: 8px;
}

QDialog#reviewDialog QLabel#paramTitle {
    color: #eef3fb;
    font-size: 10.5pt;
    font-weight: 700;
}

QDialog#reviewDialog QLabel#paramDesc {
    color: #94a3b8;
    font-size: 10pt;
}

QDialog#reviewDialog QLabel#cardHint {
    color: #64748b;
    font-size: 9pt;
}

QPlainTextEdit#reviewCommentEdit {
    background: #141820;
    border: 1px solid #3a4354;
    border-radius: 6px;
    padding: 12px;
    color: #e2e8f0;
    font-size: 10.5pt;
    selection-background-color: #3b5998;
}

QPlainTextEdit#reviewCommentEdit:focus {
    border: 1px solid #6894ff;
}

QPushButton#writeButton {
    min-height: 40px;
    background: #5086ff;
    color: #ffffff;
    border: none;
    border-radius: 6px;
    font-weight: 700;
}

QPushButton#regenButton, QPushButton#skipButton {
    min-height: 40px;
    background: #141820;
    color: #8cb4ff;
    border: 1px solid #3d5270;
    border-radius: 6px;
    font-weight: 600;
}

QPushButton#regenButton:hover, QPushButton#skipButton:hover {
    background: #252d3a;
}

QDialog#reviewDialog QPushButton#batchControlButton {
    min-height: 34px;
    max-height: 34px;
    min-width: 88px;
    background: #141820;
    color: #8cb4ff;
    border: 1px solid #3d5270;
    border-radius: 6px;
    padding: 0 12px;
    font-size: 9.5pt;
    font-weight: 600;
}

QDialog#scoreReviewDialog QPushButton#batchControlButton {
    min-height: 40px;
    background: #141820;
    color: #8cb4ff;
    border: 1px solid #3d5270;
    border-radius: 6px;
    font-weight: 600;
}

QDialog#reviewDialog QPushButton#batchControlButton:hover,
QDialog#scoreReviewDialog QPushButton#batchControlButton:hover {
    background: #252d3a;
}

QDialog#reviewDialog QPushButton#batchControlButton:disabled,
QDialog#scoreReviewDialog QPushButton#batchControlButton:disabled {
    color: #64748b;
    background: #181d26;
    border: 1px solid #2d3542;
}

QDialog#templateEditorDialog {
    background: #12151c;
    color: #e2e8f0;
}

QFrame#templateEditorCard {
    background: #1a1f28;
    border: 1px solid #2d3542;
    border-radius: 8px;
}

QDialog#templateEditorDialog QLabel#templateEditorLabel {
    color: #cbd5e1;
    font-size: 10pt;
    font-weight: 600;
}

QLineEdit#templateEditorNameInput {
    min-height: 36px;
    max-height: 36px;
    background: #252d3a;
    border: 1px solid #4b5563;
    border-radius: 6px;
    padding: 0 10px;
    color: #f1f5f9;
    font-size: 10pt;
}

QLineEdit#templateEditorNameInput:focus {
    border: 1px solid #6894ff;
}

QPlainTextEdit#templateEditorContent {
    background: #252d3a;
    border: 1px solid #4b5563;
    border-radius: 6px;
    padding: 12px;
    color: #f1f5f9;
    font-size: 10.5pt;
    selection-background-color: #3b5998;
}

QPlainTextEdit#templateEditorContent:focus {
    border: 1px solid #6894ff;
}

QDialog#scoreReviewDialog {
    background: #12151c;
    color: #e2e8f0;
}

QScrollArea#scoreScrollArea {
    background: transparent;
    border: none;
}

QWidget#scoreScrollContent {
    background: transparent;
}

QFrame#scoreFileBanner {
    background: #1e293b;
    border: 1px solid #334155;
    border-radius: 10px;
}

QLabel#scoreFileTitle {
    color: #93c5fd;
    font-size: 10pt;
    font-weight: 700;
}

QLabel#scoreHintText {
    color: #94a3b8;
    font-size: 8.5pt;
}

QFrame#scoreDimCard1 {
    background: #1a1f28;
    border: 1px solid #334155;
    border-left: 4px solid #5086ff;
    border-radius: 8px;
}

QFrame#scoreDimCard2 {
    background: #1a1f28;
    border: 1px solid #334155;
    border-left: 4px solid #38bdf8;
    border-radius: 8px;
}

QFrame#scoreDimCard3 {
    background: #1a1f28;
    border: 1px solid #334155;
    border-left: 4px solid #a78bfa;
    border-radius: 8px;
}

QFrame#scoreDimCard4 {
    background: #1a1f28;
    border: 1px solid #334155;
    border-left: 4px solid #34d399;
    border-radius: 8px;
}

QFrame#scoreDimCard5 {
    background: #1a1f28;
    border: 1px solid #334155;
    border-left: 4px solid #fbbf24;
    border-radius: 8px;
}

QLabel#scoreDimIndex {
    color: #64748b;
    font-size: 8.5pt;
    font-weight: 600;
    min-width: 40px;
}

QLabel#scoreDimTitle {
    color: #eef3fb;
    font-size: 9.5pt;
    font-weight: 700;
}

QLabel#scoreDimBadge {
    min-width: 52px;
    min-height: 24px;
    max-height: 24px;
    padding: 0 8px;
    border-radius: 12px;
    font-size: 9pt;
    font-weight: 700;
}

QFrame#scoreDimCard1 QLabel#scoreDimBadge {
    background: #1e3a5f;
    color: #93c5fd;
    border: 1px solid #5086ff;
}

QFrame#scoreDimCard2 QLabel#scoreDimBadge {
    background: #0c4a6e;
    color: #7dd3fc;
    border: 1px solid #38bdf8;
}

QFrame#scoreDimCard3 QLabel#scoreDimBadge {
    background: #4c1d95;
    color: #c4b5fd;
    border: 1px solid #a78bfa;
}

QFrame#scoreDimCard4 QLabel#scoreDimBadge {
    background: #064e3b;
    color: #6ee7b7;
    border: 1px solid #34d399;
}

QFrame#scoreDimCard5 QLabel#scoreDimBadge {
    background: #78350f;
    color: #fcd34d;
    border: 1px solid #fbbf24;
}

QLabel#scoreDimComment {
    color: #94a3b8;
    font-size: 8.5pt;
    padding-left: 0;
}

QFrame#scoreSummaryBox {
    background: #14231f;
    border: 1px solid #34d399;
    border-radius: 10px;
}

QLabel#scoreSummaryTitle {
    color: #6ee7b7;
    font-size: 9pt;
    font-weight: 700;
}

QLabel#scoreSummaryText {
    color: #a7f3d0;
    font-size: 8.5pt;
}

QFrame#scoreTotalBox {
    background: #1f1a2e;
    border: 1px solid #a78bfa;
    border-radius: 10px;
}

QLabel#scoreTotalTitle {
    color: #c4b5fd;
    font-size: 10pt;
    font-weight: 700;
}

QSpinBox#scoreTotalSpin {
    min-height: 32px;
    max-height: 32px;
    background: #141820;
    border: 2px solid #a78bfa;
    border-radius: 8px;
    padding: 0 12px;
    color: #c4b5fd;
    font-size: 12pt;
    font-weight: 700;
}

QCheckBox#scoreWriteCheck {
    color: #94a3b8;
    font-size: 9.5pt;
}

QCheckBox#signatureAttachCheck {
    color: #e2e8f0;
    font-size: 9.5pt;
    font-weight: 600;
    spacing: 8px;
}

QCheckBox#signatureAttachCheck:disabled {
    color: #64748b;
}

QMessageBox {
    background: #1a1f28;
}

QMessageBox QLabel {
    color: #e2e8f0;
}

QMessageBox QPushButton {
    min-width: 72px;
    min-height: 30px;
    background: #5086ff;
    color: white;
    border: none;
    border-radius: 6px;
}

QCalendarWidget {
    background: #1a1f28;
    color: #e2e8f0;
}

QCalendarWidget QWidget {
    alternate-background-color: #141820;
}

QCalendarWidget QAbstractItemView:enabled {
    color: #e2e8f0;
    background: #1a1f28;
    selection-background-color: #5086ff;
    selection-color: #ffffff;
}

QToolButton#qt_calendar_prevmonth, QToolButton#qt_calendar_nextmonth {
    color: #e2e8f0;
}
)");
}

} // namespace

QString AppStyle::stylesheet(bool darkMode)
{
    return darkMode ? darkStylesheet() : lightStylesheet();
}
