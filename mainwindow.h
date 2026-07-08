#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QElapsedTimer>
#include <QFileInfoList>
#include <QFrame>
#include <QMainWindow>
#include <QVector>

#include "prompttemplates.h"
#include "docxhandler.h"

class DeepSeekClient;
class QCheckBox;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTextEdit;
class QWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    bool isBatchRunning() const { return m_batchRunning; }
    bool isBatchPaused() const { return m_batchPaused; }

signals:
    void batchControlStateChanged();

public slots:
    void onBrowseClicked();
    void clearPath();
    void openFolder();
    void applySelectedTemplate();
    void addPromptTemplate();
    void editPromptTemplate();
    void deletePromptTemplate();
    void toggleApiKeyVisible();
    void copyApiKey();
    void validateApiKeyInput();
    void applyWordPreset();
    void validateWordCountUI();
    void updateCharCount();
    void formatPrompt();
    void clearPrompt();
    void importPrompt();
    void exportPrompt();
    void openFullscreenPrompt();
    void clearLog();
    void copyLog();
    void exportLog();
    void exportBatchResults();
    void refreshFilePreview();
    void showPreviewForCurrentFile();
    void setRichPreviewContent(const QString &previewText, const QVector<DocxPreviewImage> &images);
    void showPreviewImageDialog(int imageIndex);
    void openPreviewFile();
    void saveSettings();
    void updateStartButtonState();
    void startProcessing();
    void pauseBatchProcessing();
    void resumeBatchProcessing();
    void stopBatchProcessing();
    void toggleDarkMode();
    void browseTeacherSignature();
    void clearTeacherSignature();
    void updateTeacherSignaturePreview();

private:
    struct WordCountRange
    {
        int minWords;
        int maxWords;
    };

    QFrame *createConfigCard(const QString &title, QWidget *parent);
    QPushButton *createSmallButton(const QString &text, QWidget *parent);

    void loadSettings();
    void reloadPromptTemplates(int preferredIndex = -1);
    bool openTemplateEditor(PromptTemplate &item, bool nameReadOnly, const QString &title);
    void updateTemplateActionStates();
    void applyTheme(bool darkMode);
    void appendLog(const QString &text, const QString &level = QStringLiteral("info"));
    void setProcessingEnabled(bool enabled);
    void updateBatchControlState();
    void waitWhilePaused();
    bool confirmBatchProcessing(int fileCount) const;
    void updateProgress(int current, int total, const QString &currentFile = {});
    void refreshProgressDetail();
    void updatePathPlaceholder();
    void centerOnScreen();
    WordCountRange currentWordCountRange() const;
    bool validateWordCountRange(QString &error) const;
    CommentFontStyle currentCommentFontStyle() const;
    TeacherSignatureOptions currentTeacherSignatureOptions() const;
    void reloadCommentFontCombo();
    QString resolvePromptForFile(const QString &filePath, QString &error) const;
    bool isAutoTemplateSelected() const;
    QFileInfoList collectTargetFiles(QString &error) const;
    bool processSingleFile(const QFileInfo &fileInfo,
                           const QString &apiUrl,
                           const QString &apiKey,
                           const QString &teacherName,
                           const QString &experimentDate,
                           const WordCountRange &range,
                           DeepSeekClient &client,
                           bool &success);

    struct BatchResultRecord
    {
        QString studentId;
        QString studentName;
        int score = 0;
    };

    void recordBatchResult(const QFileInfo &fileInfo, int score);
    void updateExportResultsButtonState();
    void offerBatchResultsExport();

    QString currentExperimentDateText() const;

    bool m_loadingSettings = false;
    bool m_darkMode = false;
    bool m_batchRunning = false;
    bool m_batchPaused = false;
    bool m_batchCancelled = false;
    bool m_batchAutoScore = false;
    bool m_batchAutoWrite = false;
    int m_lastProgressCurrent = 0;
    int m_lastProgressTotal = 0;
    int m_batchFileCount = 0;
    QString m_lastProgressFile;
    QVector<PromptTemplate> m_promptTemplates;
    QVector<BatchResultRecord> m_batchResults;
    QVector<DocxPreviewImage> m_previewImageData;

    QPushButton *m_addTemplateButton;
    QPushButton *m_editTemplateButton;
    QPushButton *m_deleteTemplateButton;

    QLineEdit *m_teacherNameEdit;
    QDateEdit *m_experimentDateEdit;
    QLineEdit *m_signaturePathEdit;
    QPushButton *m_browseSignatureButton;
    QPushButton *m_clearSignatureButton;
    QLabel *m_signaturePreviewLabel;
    QCheckBox *m_signatureCheckBox;
    QComboBox *m_previewFileCombo;
    QLabel *m_previewMetaLabel;
    QTextEdit *m_previewEdit;
    QPushButton *m_previewOpenButton;
    QPushButton *m_previewRefreshButton;
    QComboBox *m_modeCombo;
    QLineEdit *m_pathEdit;
    QLineEdit *m_apiUrlEdit;
    QLineEdit *m_apiKeyEdit;
    QComboBox *m_templateCombo;
    QComboBox *m_commentFontCombo;
    QLabel *m_commentFontHintLabel;
    QSpinBox *m_wordMinSpin;
    QSpinBox *m_wordMaxSpin;
    QPlainTextEdit *m_promptEdit;
    QTextEdit *m_logEdit;
    QProgressBar *m_progressBar;
    QLabel *m_progressDetailLabel;
    QLabel *m_apiKeyErrorLabel;
    QLabel *m_wordCountErrorLabel;
    QLabel *m_charCountLabel;
    QPushButton *m_startButton;
    QPushButton *m_themeToggleButton;
    QPushButton *m_browseButton;
    QPushButton *m_openFolderButton;
    QPushButton *m_clearPathButton;
    QPushButton *m_toggleKeyButton;
    QPushButton *m_copyKeyButton;
    QPushButton *m_exportResultsButton;
    QElapsedTimer m_processTimer;
};

#endif // MAINWINDOW_H
