#ifndef DEEPSEEKCLIENT_H
#define DEEPSEEKCLIENT_H

#include <QObject>
#include <QString>

#include "aiscore.h"

class QJsonObject;
class QNetworkAccessManager;

class DeepSeekClient : public QObject
{
    Q_OBJECT

public:
    explicit DeepSeekClient(QObject *parent = nullptr);

    AiScoreResult evaluateReport(const QString &apiUrl,
                                 const QString &apiKey,
                                 const QString &prompt,
                                 const QString &reportText,
                                 const QString &teacherName,
                                 const QString &experimentDate,
                                 QString &error);

    QString generateComment(const QString &apiUrl,
                            const QString &apiKey,
                            const QString &prompt,
                            int score,
                            int wordMin,
                            int wordMax,
                            const QString &teacherName,
                            const QString &experimentDate,
                            const QString &scoreSummary,
                            QString &error);

private:
    QString postChatCompletion(const QString &apiUrl,
                               const QString &apiKey,
                               const QJsonObject &payload,
                               QString &error) const;

    QNetworkAccessManager *m_manager;
};

#endif // DEEPSEEKCLIENT_H
