#include "document_fusion.h"
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QRegularExpression>
#include <QDebug>

DocumentFusion::DocumentFusion(QObject *parent) : QObject(parent)
{
}

QJsonObject DocumentFusion::generateComparisonTable(const QStringList &docPaths, const QStringList &keyFields)
{
    QJsonObject result;
    QJsonArray comparisonData;
    
    int total = docPaths.size();
    int current = 0;
    
    for (const QString &docPath : docPaths) {
        emit analysisProgress(current++, total);
        
        QString content = extractDocumentContent(docPath);
        QJsonObject info = extractKeyInfo(content, keyFields);
        
        QJsonObject docData;
        docData["document"] = QFileInfo(docPath).fileName();
        
        for (const QString &field : keyFields) {
            if (info.contains(field)) {
                docData[field] = info[field];
            } else {
                docData[field] = "";
            }
        }
        
        comparisonData.append(docData);
    }
    
    result["comparisonTable"] = comparisonData;
    result["keyFields"] = QJsonArray::fromStringList(keyFields);
    
    emit analysisCompleted(result);
    return result;
}

QJsonObject DocumentFusion::detectConflicts(const QStringList &docPaths, const QStringList &keyFields)
{
    QJsonObject result;
    QJsonArray conflicts;
    
    // 提取所有文档的关键信息
    QMap<QString, QJsonObject> docInfos;
    int total = docPaths.size();
    int current = 0;
    
    for (const QString &docPath : docPaths) {
        emit analysisProgress(current++, total);
        
        QString content = extractDocumentContent(docPath);
        QJsonObject info = extractKeyInfo(content, keyFields);
        docInfos[QFileInfo(docPath).fileName()] = info;
    }
    
    // 检测每个字段的冲突
    for (const QString &field : keyFields) {
        QJsonArray fieldConflicts = detectFieldConflicts(docInfos, field);
        if (!fieldConflicts.isEmpty()) {
            QJsonObject conflictObj;
            conflictObj["field"] = field;
            conflictObj["conflicts"] = fieldConflicts;
            conflicts.append(conflictObj);
        }
    }
    
    result["conflicts"] = conflicts;
    result["documents"] = QJsonArray::fromStringList(docPaths);
    
    emit analysisCompleted(result);
    return result;
}

QJsonObject DocumentFusion::generateTimeline(const QStringList &docPaths)
{
    QJsonObject result;
    QJsonArray allTimeNodes;
    
    int total = docPaths.size();
    int current = 0;
    
    for (const QString &docPath : docPaths) {
        emit analysisProgress(current++, total);
        
        QString content = extractDocumentContent(docPath);
        QJsonArray timeNodes = extractTimeNodes(content);
        
        // 为每个时间节点添加文档信息
        for (int i = 0; i < timeNodes.size(); i++) {
            QJsonObject node = timeNodes[i].toObject();
            node["document"] = QFileInfo(docPath).fileName();
            allTimeNodes.append(node);
        }
    }
    
    // 按时间排序
    // 这里简化处理，实际应该解析时间并排序
    
    result["timeline"] = allTimeNodes;
    result["ganttData"] = generateGanttData(allTimeNodes);
    
    emit analysisCompleted(result);
    return result;
}

QString DocumentFusion::detectDocumentType(const QString &content)
{
    // 合同文档
    QRegularExpression contractRegex("合同|协议|条款|甲方|乙方|违约责任", QRegularExpression::CaseInsensitiveOption);
    if (contractRegex.match(content).hasMatch()) {
        return "contract";
    }
    
    // 简历文档
    QRegularExpression resumeRegex("简历|个人简历|求职|工作经历|教育背景", QRegularExpression::CaseInsensitiveOption);
    if (resumeRegex.match(content).hasMatch()) {
        return "resume";
    }
    
    // 报告文档
    QRegularExpression reportRegex("报告|总结|摘要|分析|结论", QRegularExpression::CaseInsensitiveOption);
    if (reportRegex.match(content).hasMatch()) {
        return "report";
    }
    
    // 财报文档
    QRegularExpression financialRegex("财务报表|资产负债表|利润表|现金流量表", QRegularExpression::CaseInsensitiveOption);
    if (financialRegex.match(content).hasMatch()) {
        return "financial";
    }
    
    // 其他文档
    return "other";
}

QString DocumentFusion::extractDocumentContent(const QString &docPath)
{
    QFileInfo info(docPath);
    QString suffix = info.suffix().toLower();
    
    if (suffix == "txt" || suffix == "md") {
        QFile file(docPath);
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&file);
            QString content = in.readAll();
            file.close();
            return content;
        }
    }
    
    // 对于其他格式，返回空字符串或使用专门的解析库
    return "";
}

QJsonObject DocumentFusion::extractKeyInfo(const QString &content, const QStringList &keyFields)
{
    QJsonObject result;
    
    for (const QString &field : keyFields) {
        if (field == "甲方" || field == "乙方") {
            // 提取甲乙双方（整行须在同一字符串内，禁止在 [^ 与 \n 之间换行）
            QRegularExpression regex(field + QStringLiteral("[：:]([^\\n]+)"));
            QRegularExpressionMatch match = regex.match(content);
            if (match.hasMatch()) {
                result[field] = match.captured(1).trimmed();
            }
        } else if (field == "金额") {
            // 提取金额（C++ 字符串里正则的 \d 须写成 \\d）
            QRegularExpression regex(QStringLiteral("金额[：:]([\\d.]+)(?:元|¥)"));
            QRegularExpressionMatch match = regex.match(content);
            if (match.hasMatch()) {
                result[field] = match.captured(1).trimmed();
            }
        } else if (field == "签署日期" || field == "日期") {
            // 提取日期
            QRegularExpression regex(QStringLiteral("日期[：:](\\d{4}[-/年]\\d{1,2}[-/月]\\d{1,2}[日]?)"));
            QRegularExpressionMatch match = regex.match(content);
            if (match.hasMatch()) {
                result[field] = match.captured(1).trimmed();
            }
        }
        // 可以添加更多字段的提取逻辑
    }
    
    return result;
}

QJsonArray DocumentFusion::extractTimeNodes(const QString &content)
{
    QJsonArray timeNodes;
    
    // 提取日期
    QRegularExpression dateRegex(QStringLiteral("(\\d{4}[-/年]\\d{1,2}[-/月]\\d{1,2}[日]?)\\s*[：:]?\\s*([^\\n]+)"));
    QRegularExpressionMatchIterator it = dateRegex.globalMatch(content);
    
    while (it.hasNext()) {
        QRegularExpressionMatch match = it.next();
        QJsonObject node;
        node["date"] = match.captured(1);
        node["event"] = match.captured(2).trimmed();
        timeNodes.append(node);
    }
    
    return timeNodes;
}

QJsonArray DocumentFusion::detectFieldConflicts(const QMap<QString, QJsonObject> &docInfos, const QString &field)
{
    QJsonArray conflicts;
    QMap<QString, QStringList> valueDocsMap;
    
    // 收集每个值对应的文档列表
    for (auto it = docInfos.begin(); it != docInfos.end(); ++it) {
        const QString &docName = it.key();
        const QJsonObject &info = it.value();
        
        if (info.contains(field)) {
            QString value = info[field].toString();
            if (!value.isEmpty()) {
                valueDocsMap[value].append(docName);
            }
        }
    }
    
    // 如果有多个不同的值，说明存在冲突
    if (valueDocsMap.size() > 1) {
        for (auto it = valueDocsMap.begin(); it != valueDocsMap.end(); ++it) {
            QJsonObject conflict;
            conflict["value"] = it.key();
            conflict["documents"] = QJsonArray::fromStringList(it.value());
            conflicts.append(conflict);
        }
    }
    
    return conflicts;
}

QJsonObject DocumentFusion::generateGanttData(const QJsonArray &timeNodes)
{
    QJsonObject ganttData;
    QJsonArray tasks;
    
    for (int i = 0; i < timeNodes.size(); i++) {
        QJsonObject node = timeNodes[i].toObject();
        QJsonObject task;
        task["id"] = i;
        task["name"] = node["event"].toString();
        task["start"] = node["date"].toString();
        task["end"] = node["date"].toString();
        task["document"] = node["document"].toString();
        tasks.append(task);
    }
    
    ganttData["tasks"] = tasks;
    return ganttData;
}
