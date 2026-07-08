#ifndef COMMENTREVIEWDIALOG_H
#define COMMENTREVIEWDIALOG_H

#include <QDialog>
#include <QString>

class QPlainTextEdit;
class QPushButton;
class QWidget;

enum class ReviewAction
{
    Write,
    WriteAll,
    Regenerate,
    Skip
};

class CommentReviewDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CommentReviewDialog(const QString &fileName,
                                 int score,
                                 const QString &comment,
                                 QWidget *parent = nullptr,
                                 bool showBatchControls = false,
                                 bool aiScored = false);

    ReviewAction action() const { return m_action; }
    QString comment() const;

public slots:
    void syncBatchControlButtons(bool running, bool paused);

private:
    ReviewAction m_action = ReviewAction::Skip;
    QPlainTextEdit *m_commentEdit;
    QPushButton *m_pauseBatchButton = nullptr;
    QPushButton *m_resumeBatchButton = nullptr;
    QPushButton *m_stopBatchButton = nullptr;
    QWidget *m_batchControlRow = nullptr;
};

#endif // COMMENTREVIEWDIALOG_H
