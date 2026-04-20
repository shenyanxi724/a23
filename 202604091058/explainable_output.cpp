#include "explainable_output.h"
#include <QRegularExpression>
#include <QStringList>
#include <QDebug>

ExplainableOutput::ExplainableOutput(QObject *parent) : QObject(parent)
{
    m_confidenceThreshold = 0.7; // 默认置信度阈值
}

void ExplainableOutput::setConfidenceThreshold(double threshold)
{
    m_confidenceThreshold = threshold;
}

double ExplainableOutput::getConfidenceThreshold()
{
    return m_confidenceThreshold;
}

QJsonObject ExplainableOutput::addConfidenceScores(const QJsonObject &extractedData, const QString &content)
{
    QJsonObject result;
    
    for (auto it = extractedData.begin(); it != extractedData.end(); ++it) {
        QString field = it.key();
        QJsonValue value = it.value();
        
        QJsonObject fieldData;
        fieldData["value"] = value;
        
        // 计算置信度
        double confidence = 0.0;
        if (value.isString()) {
            QString strValue = value.toString();
            if (!strValue.isEmpty()) {
                // 简单的置信度计算：检查值是否在原文中存在
                if (content.contains(strValue)) {
                    confidence = 0.9;
                } else {
                    // 计算相似度
                    confidence = calculateSimilarity(strValue, content);
                }
            }
        }
        
        fieldData["confidence"] = confidence;
        result[field] = fieldData;
    }
    
    emit outputGenerated(result);
    return result;
}

QJsonObject ExplainableOutput::addSourceLocation(const QJsonObject &extractedData, const QString &content)
{
    QJsonObject result;
    
    for (auto it = extractedData.begin(); it != extractedData.end(); ++it) {
        QString field = it.key();
        QJsonValue value = it.value();
        
        QJsonObject fieldData;
        fieldData["value"] = value;
        
        // 定位来源
        if (value.isString()) {
            QString strValue = value.toString();
            if (!strValue.isEmpty()) {
                QJsonObject location = findTextLocation(strValue, content);
                fieldData["location"] = location;
            }
        }
        
        result[field] = fieldData;
    }
    
    emit outputGenerated(result);
    return result;
}

QString ExplainableOutput::generateHighlightedHtml(const QJsonObject &extractedData)
{
    QString html = "<html><body>";
    
    for (auto it = extractedData.begin(); it != extractedData.end(); ++it) {
        QString field = it.key();
        QJsonObject fieldData = it.value().toObject();
        
        QString value = fieldData["value"].toString();
        double confidence = fieldData["confidence"].toDouble();
        
        html += QString("<p><strong>%1:</strong> %2</p>").arg(field).arg(generateHtmlHighlight(value, confidence));
        
        if (fieldData.contains("location")) {
            QJsonObject location = fieldData["location"].toObject();
            int page = location["page"].toInt();
            int paragraph = location["paragraph"].toInt();
            html += QString("<p style='margin-left: 20px; color: #666;'>来源：第 %1 页，第 %2 段</p>").arg(page).arg(paragraph);
        }
    }
    
    html += "</body></html>";
    return html;
}

double ExplainableOutput::calculateSimilarity(const QString &s1, const QString &s2)
{
    QString lowerS1 = s1.toLower();
    QString lowerS2 = s2.toLower();
    
    // 完全匹配
    if (lowerS1 == lowerS2) return 1.0;
    
    // 子字符串匹配
    if (lowerS1.contains(lowerS2) || lowerS2.contains(lowerS1)) return 0.8;
    
    // 关键词匹配
    QStringList words1 = lowerS1.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
    QStringList words2 = lowerS2.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
    int commonWords = 0;
    for (const QString &word : words1) {
        if (words2.contains(word)) commonWords++;
    }
    if (commonWords > 0) {
        return static_cast<double>(commonWords) / qMax(words1.size(), words2.size()) * 0.7;
    }
    
    // 计算编辑距离
    int len1 = lowerS1.length();
    int len2 = lowerS2.length();
    QVector<QVector<int>> dp(len1 + 1, QVector<int>(len2 + 1));
    
    for (int i = 0; i <= len1; i++) dp[i][0] = i;
    for (int j = 0; j <= len2; j++) dp[0][j] = j;
    
    for (int i = 1; i <= len1; i++) {
        for (int j = 1; j <= len2; j++) {
            if (lowerS1[i-1] == lowerS2[j-1]) {
                dp[i][j] = dp[i-1][j-1];
            } else {
                dp[i][j] = 1 + qMin(qMin(dp[i-1][j], dp[i][j-1]), dp[i-1][j-1]);
            }
        }
    }
    
    double distance = dp[len1][len2];
    double maxLen = qMax(len1, len2);
    if (maxLen == 0) return 1.0;
    double similarity = 1.0 - (distance / maxLen);
    
    return similarity * 0.6;
}

QJsonObject ExplainableOutput::findTextLocation(const QString &text, const QString &content)
{
    QJsonObject location;
    
    // 简单的位置定位
    // 实际应用中应该更精确地计算页码和段落
    int index = content.indexOf(text);
    if (index != -1) {
        // 计算段落数
        QString beforeText = content.left(index);
        int paragraph = beforeText.count("\n\n") + 1;
        
        // 简单计算页码（假设每页50行）
        int lines = beforeText.count("\n");
        int page = lines / 50 + 1;
        
        location["page"] = page;
        location["paragraph"] = paragraph;
        location["position"] = index;
    } else {
        location["page"] = 0;
        location["paragraph"] = 0;
        location["position"] = -1;
    }
    
    return location;
}

QString ExplainableOutput::generateHtmlHighlight(const QString &text, double confidence)
{
    if (confidence >= m_confidenceThreshold) {
        // 高置信度，正常显示
        return QString("<span style='color: black;'>%1</span> <span style='font-size: 0.8em; color: #666;'>(%2%)</span>").arg(text).arg(qRound(confidence * 100));
    } else {
        // 低置信度，高亮显示
        return QString("<span style='color: red; background-color: #ffdddd;'>%1</span> <span style='font-size: 0.8em; color: red;'>(%2%)</span>").arg(text).arg(qRound(confidence * 100));
    }
}
