#include "prompttemplates.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

namespace {

QVector<PromptTemplate> builtinTemplates()
{
    return {
        {QStringLiteral("通用实验报告（通用模板）"),
         QStringLiteral(
             "本次为课程实验报告评阅。\n"
             "请结合学生在实验目的理解、操作步骤完整性、"
             "结果分析深度、问题总结与改进建议等方面进行评价。\n"
             "评语应具体、客观，并根据分数体现不同层次的肯定与改进要求。"),
         false},

        {QStringLiteral("自动模板"),
         QStringLiteral(
             "（自动模板：开始处理时将根据每份报告中的实验名称与实验内容自动生成提示词，无需手动编辑。）"),
         false},
    };
}

} // namespace

QString PromptTemplates::generalTemplateName()
{
    return QStringLiteral("通用实验报告（通用模板）");
}

QString PromptTemplates::autoTemplateName()
{
    return QStringLiteral("自动模板");
}

bool PromptTemplates::isAutoTemplate(const QString &name)
{
    return name == autoTemplateName();
}

QVector<PromptTemplate> PromptTemplates::builtin()
{
    return builtinTemplates();
}

bool PromptTemplates::isBuiltinName(const QString &name)
{
    for (const PromptTemplate &item : builtinTemplates()) {
        if (item.name == name) {
            return true;
        }
    }
    return false;
}

QVector<PromptTemplate> PromptTemplates::loadCustom()
{
    QSettings settings;
    const QJsonDocument doc = QJsonDocument::fromJson(
        settings.value(QStringLiteral("customPromptTemplates")).toByteArray());
    if (!doc.isArray()) {
        return {};
    }

    QVector<PromptTemplate> templates;
    for (const QJsonValue &value : doc.array()) {
        const QJsonObject obj = value.toObject();
        const QString name = obj.value(QStringLiteral("name")).toString().trimmed();
        const QString content = obj.value(QStringLiteral("content")).toString().trimmed();
        if (name.isEmpty() || content.isEmpty()) {
            continue;
        }
        templates.push_back({name, content, true});
    }
    return templates;
}

void PromptTemplates::saveCustom(const QVector<PromptTemplate> &templates)
{
    QJsonArray array;
    for (const PromptTemplate &item : templates) {
        QJsonObject obj;
        obj.insert(QStringLiteral("name"), item.name);
        obj.insert(QStringLiteral("content"), item.content);
        array.append(obj);
    }

    QSettings settings;
    settings.setValue(QStringLiteral("customPromptTemplates"),
                     QJsonDocument(array).toJson(QJsonDocument::Compact));
}

QVector<PromptTemplate> PromptTemplates::merged()
{
    QVector<PromptTemplate> templates = builtinTemplates();
    templates += loadCustom();
    return templates;
}
