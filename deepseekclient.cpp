#include "deepseekclient.h"

#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSslSocket>
#include <QTimer>
#include <QUrl>

namespace {

QString buildContextBlock(const QString &teacherName, const QString &experimentDate)
{
    QString contextBlock;
    if (!teacherName.trimmed().isEmpty()) {
        contextBlock += QStringLiteral("实验老师：%1\n").arg(teacherName.trimmed());
    }
    if (!experimentDate.trimmed().isEmpty()) {
        contextBlock += QStringLiteral("实验日期：%1\n").arg(experimentDate.trimmed());
    }
    return contextBlock;
}

bool validateApiInputs(const QString &apiUrl, const QString &apiKey, QString &error)
{
    const QString trimmedUrl = apiUrl.trimmed();
    if (trimmedUrl.isEmpty()) {
        error = QStringLiteral("API 地址不能为空");
        return false;
    }

    const QUrl url(trimmedUrl);
    if (!url.isValid() || url.scheme().isEmpty() || url.host().isEmpty()) {
        error = QStringLiteral("API 地址格式无效");
        return false;
    }

    if (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https")) {
        error = QStringLiteral("API 地址仅支持 http 或 https 协议");
        return false;
    }

    if (url.scheme() == QStringLiteral("https") && !QSslSocket::supportsSsl()) {
        error = QStringLiteral(
            "HTTPS 不可用：未检测到 TLS 后端。\n"
            "请重新编译项目，并确认程序目录下存在：\n"
            "plugins/tls/qschannelbackend.dll\n"
            "或在 CLion 中对 exe 运行 windeployqt。");
        return false;
    }

    if (apiKey.trimmed().isEmpty()) {
        error = QStringLiteral("DeepSeek API Key 不能为空");
        return false;
    }

    return true;
}

AiScoreResult parseAiScoreJson(const QString &content, QString &error)
{
    AiScoreResult result;
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(content.toUtf8(), &parseError);
    if (!doc.isObject()) {
        error = QStringLiteral("AI 评分返回格式无效：%1").arg(parseError.errorString());
        return result;
    }

    const QJsonObject root = doc.object();
    const QJsonArray dimensions = root.value(QStringLiteral("dimensions")).toArray();
    if (dimensions.isEmpty()) {
        error = QStringLiteral("AI 评分缺少维度结果");
        return result;
    }

    int totalFromDimensions = 0;
    for (const QJsonValue &value : dimensions) {
        const QJsonObject item = value.toObject();
        ScoreDimension dimension;
        dimension.name = item.value(QStringLiteral("name")).toString().trimmed();
        dimension.score = item.value(QStringLiteral("score")).toInt();
        dimension.maxScore = item.value(QStringLiteral("max_score")).toInt(20);
        dimension.comment = item.value(QStringLiteral("comment")).toString().trimmed();
        if (dimension.name.isEmpty()) {
            continue;
        }
        dimension.score = qBound(0, dimension.score, dimension.maxScore > 0 ? dimension.maxScore : 20);
        totalFromDimensions += dimension.score;
        result.dimensions.push_back(dimension);
    }

    if (result.dimensions.isEmpty()) {
        error = QStringLiteral("AI 评分维度解析失败");
        return result;
    }

    result.totalScore = root.value(QStringLiteral("total_score")).toInt(totalFromDimensions);
    if (result.totalScore <= 0) {
        result.totalScore = totalFromDimensions;
    }
    result.totalScore = qBound(0, result.totalScore, 100);
    result.summary = root.value(QStringLiteral("summary")).toString().trimmed();
    result.ok = true;
    return result;
}

} // namespace

DeepSeekClient::DeepSeekClient(QObject *parent)
    : QObject(parent)
    , m_manager(new QNetworkAccessManager(this))
{
}

QString DeepSeekClient::postChatCompletion(const QString &apiUrl,
                                           const QString &apiKey,
                                           const QJsonObject &payload,
                                           QString &error) const
{
    if (!validateApiInputs(apiUrl, apiKey, error)) {
        return {};
    }

    const QUrl url(apiUrl.trimmed());
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Authorization", QByteArray("Bearer ") + apiKey.trimmed().toUtf8());
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply *reply = m_manager->post(request, QJsonDocument(payload).toJson(QJsonDocument::Compact));

    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    timer.start(90000);
    loop.exec();

    const QByteArray responseBody = reply->readAll();

    if (!timer.isActive()) {
        reply->abort();
        error = QStringLiteral("API 请求超时");
        reply->deleteLater();
        return {};
    }

    if (reply->error() != QNetworkReply::NoError) {
        const QJsonDocument errDoc = QJsonDocument::fromJson(responseBody);
        const QString apiError = errDoc.object()
                                       .value(QStringLiteral("error"))
                                       .toObject()
                                       .value(QStringLiteral("message"))
                                       .toString();
        if (reply->error() == QNetworkReply::SslHandshakeFailedError
            || reply->error() == QNetworkReply::UnknownNetworkError) {
            error = QStringLiteral(
                "SSL/TLS 连接失败：%1\n"
                "请确认 plugins/tls/qschannelbackend.dll 已部署，"
                "或改用 http:// 代理地址。")
                        .arg(reply->errorString());
        } else {
            error = apiError.isEmpty()
                        ? QStringLiteral("API 请求失败：%1").arg(reply->errorString())
                        : apiError;
        }
        reply->deleteLater();
        return {};
    }

    reply->deleteLater();

    QJsonParseError responseParseError;
    const QJsonDocument doc = QJsonDocument::fromJson(responseBody, &responseParseError);
    if (!doc.isObject()) {
        error = QStringLiteral("API 返回了无效 JSON：%1").arg(responseParseError.errorString());
        return {};
    }

    const QJsonArray choices = doc.object().value(QStringLiteral("choices")).toArray();
    if (choices.isEmpty()) {
        const QString apiError = doc.object().value(QStringLiteral("error"))
                                     .toObject()
                                     .value(QStringLiteral("message"))
                                     .toString();
        error = apiError.isEmpty() ? QStringLiteral("API 返回内容为空") : apiError;
        return {};
    }

    const QString content = choices.first()
                                .toObject()
                                .value(QStringLiteral("message"))
                                .toObject()
                                .value(QStringLiteral("content"))
                                .toString()
                                .trimmed();
    if (content.isEmpty()) {
        error = QStringLiteral("API 返回内容为空");
    }
    return content;
}

AiScoreResult DeepSeekClient::evaluateReport(const QString &apiUrl,
                                              const QString &apiKey,
                                              const QString &prompt,
                                              const QString &reportText,
                                              const QString &teacherName,
                                              const QString &experimentDate,
                                              QString &error)
{
    AiScoreResult result;
    if (reportText.trimmed().isEmpty()) {
        error = QStringLiteral("报告正文为空，无法 AI 评分");
        return result;
    }

    const QString contextBlock = buildContextBlock(teacherName, experimentDate);
    const QString trimmedReport =
        reportText.length() > 12000 ? reportText.left(12000) + QStringLiteral("\n\n……（正文过长，已截断）")
                                    : reportText;

    const QString userMessage = QStringLiteral(
                                    "%1"
                                    "实验说明/提示词：\n%2\n\n"
                                    "学生实验报告正文：\n%3\n\n"
                                    "请作为实验课教师，从以下 5 个维度独立评分（每项 0~20 分，满分 100）：\n"
                                    "1. 实验完成度与步骤规范性\n"
                                    "2. 核心内容与理解准确性\n"
                                    "3. 分析总结与问题反思\n"
                                    "4. 实践操作与过程证据\n"
                                    "5. 报告结构与文字表达\n\n"
                                    "要求：\n"
                                    "- 各维度评分依据须不同，避免重复同一角度\n"
                                    "- 结合报告具体内容给出 brief 评语\n"
                                    "- total_score 为五维得分之和（0~100）\n"
                                    "- 报告基本完整时总分不应低于 70 分\n"
                                    "- 仅输出 JSON，不要 markdown 代码块\n\n"
                                    "JSON 格式：\n"
                                    "{\n"
                                    "  \"dimensions\": [\n"
                                    "    {\"name\":\"维度名\",\"score\":0,\"max_score\":20,\"comment\":\"...\"}\n"
                                    "  ],\n"
                                    "  \"total_score\": 0,\n"
                                    "  \"summary\": \"一句话综合说明\"\n"
                                    "}")
                                    .arg(contextBlock.isEmpty() ? QString() : contextBlock + QStringLiteral("\n"),
                                         prompt.trimmed(),
                                         trimmedReport);

    QJsonObject payload;
    payload.insert(QStringLiteral("model"), QStringLiteral("deepseek-chat"));
    payload.insert(QStringLiteral("messages"),
                   QJsonArray{
                       QJsonObject{
                           {QStringLiteral("role"), QStringLiteral("system")},
                           {QStringLiteral("content"), QStringLiteral("你是严谨的实验报告评阅助手，只返回合法 JSON。")},
                       },
                       QJsonObject{
                           {QStringLiteral("role"), QStringLiteral("user")},
                           {QStringLiteral("content"), userMessage},
                       },
                   });
    payload.insert(QStringLiteral("temperature"), 0.3);
    payload.insert(QStringLiteral("response_format"), QJsonObject{{QStringLiteral("type"), QStringLiteral("json_object")}});

    const QString content = postChatCompletion(apiUrl, apiKey, payload, error);
    if (content.isEmpty()) {
        return result;
    }

    return parseAiScoreJson(content, error);
}

QString DeepSeekClient::generateComment(const QString &apiUrl,
                                        const QString &apiKey,
                                        const QString &prompt,
                                        int score,
                                        int wordMin,
                                        int wordMax,
                                        const QString &teacherName,
                                        const QString &experimentDate,
                                        const QString &scoreSummary,
                                        QString &error)
{
    const QString contextBlock = buildContextBlock(teacherName, experimentDate);
    const QString scoreBlock =
        scoreSummary.trimmed().isEmpty()
            ? QString()
            : QStringLiteral("评分依据（多维度参考）：\n%1\n\n").arg(scoreSummary.trimmed());

    const QString userMessage = QStringLiteral(
                                    "%1"
                                    "%2"
                                    "实验说明/提示词：\n%3\n\n"
                                    "学生实验成绩：%4 分（满分 100 分）\n\n"
                                    "请根据上述实验内容和成绩，写一段教师评语。"
                                    "要求：\n"
                                    "1. %5~%6 字，语气专业、客观\n"
                                    "2. 分数越高越肯定，分数越低越要指出不足与改进方向\n"
                                    "3. 结合实验内容，不要空泛\n"
                                    "4. 只输出评语正文，不要标题、序号或多余说明")
                                    .arg(contextBlock.isEmpty() ? QString() : contextBlock + QStringLiteral("\n"),
                                         scoreBlock,
                                         prompt.trimmed(),
                                         QString::number(score),
                                         QString::number(wordMin),
                                         QString::number(wordMax));

    QJsonObject payload;
    payload.insert(QStringLiteral("model"), QStringLiteral("deepseek-chat"));
    payload.insert(QStringLiteral("messages"),
                   QJsonArray{QJsonObject{{QStringLiteral("role"), QStringLiteral("user")},
                                           {QStringLiteral("content"), userMessage}}});
    payload.insert(QStringLiteral("temperature"), 0.7);

    const QString content = postChatCompletion(apiUrl, apiKey, payload, error);
    if (content.isEmpty()) {
        return {};
    }

    return content;
}
