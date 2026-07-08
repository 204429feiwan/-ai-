#ifndef AISCORE_H
#define AISCORE_H

#include <QString>
#include <QVector>

struct ScoreDimension
{
    QString name;
    int score = 0;
    int maxScore = 20;
    QString comment;
};

struct AiScoreResult
{
    bool ok = false;
    int totalScore = 0;
    QString summary;
    QVector<ScoreDimension> dimensions;
};

#endif // AISCORE_H
