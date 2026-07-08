#ifndef SCOREVIEWDIALOG_H
#define SCOREVIEWDIALOG_H

#include "aiscore.h"

#include <QCheckBox>
#include <QDialog>
#include <QString>

class QSpinBox;

enum class ScoreReviewAction
{
    Accept,
    AcceptAll,
    ReEvaluate,
    Skip
};

class ScoreReviewDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ScoreReviewDialog(const QString &fileName,
                               const AiScoreResult &result,
                               QWidget *parent = nullptr,
                               bool showBatchControls = false);

    ScoreReviewAction action() const { return m_action; }
    int finalScore() const;
    bool writeScoreToDocument() const;

private:
    ScoreReviewAction m_action = ScoreReviewAction::Skip;
    QSpinBox *m_totalSpin = nullptr;
    QCheckBox *m_writeScoreCheck = nullptr;
};

#endif // SCOREVIEWDIALOG_H
