#include "local_model.h"
#include <QRegularExpression>
#include <QStringList>
#include <QDebug>

LocalModel* LocalModel::m_instance = nullptr;

LocalModel::LocalModel(QObject *parent) : QObject(parent)
{
    m_initialized = false;
}

LocalModel::~LocalModel()
{
}

LocalModel* LocalModel::instance()
{
    if (!m_instance) {
        m_instance = new LocalModel();
    }
    return m_instance;
}

bool LocalModel::initialize()
{
    // 初始化本地模型
    // 这里可以加载预训练的模型或初始化规则库
    m_initialized = true;
    return m_initialized;
}

double LocalModel::matchFields(const QString &field1, const QString &field2)
{
    if (!m_initialized) {
        initialize();
    }
    
    return calculateSimilarity(field1, field2);
}

QString LocalModel::classifyDocument(const QString &content)
{
    if (!m_initialized) {
        initialize();
    }
    
    return classifyByRules(content);
}

QJsonObject LocalModel::extractEntities(const QString &content)
{
    if (!m_initialized) {
        initialize();
    }
    
    return extractEntitiesByRules(content);
}

bool LocalModel::isAvailable()
{
    return m_initialized;
}

double LocalModel::calculateSimilarity(const QString &s1, const QString &s2)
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

QString LocalModel::classifyByRules(const QString &content)
{
    // 合同文档
    QRegularExpression contractRegex("合同|协议|条款|甲方|乙方|违约责任", QRegularExpression::CaseInsensitiveOption);
    if (contractRegex.match(content).hasMatch()) {
        return "contract";
    }
    
    // 报告文档
    QRegularExpression reportRegex("报告|总结|摘要|分析|结论", QRegularExpression::CaseInsensitiveOption);
    if (reportRegex.match(content).hasMatch()) {
        return "report";
    }
    
    // 表格文档
    QRegularExpression tableRegex("表格|数据|统计|汇总", QRegularExpression::CaseInsensitiveOption);
    if (tableRegex.match(content).hasMatch()) {
        return "table";
    }
    
    // 其他文档
    return "other";
}

QJsonObject LocalModel::extractEntitiesByRules(const QString &content)
{
    QJsonObject entities;
    
    // 提取日期
    QRegularExpression dateRegex("(\\d{4})[-/年](\\d{1,2})[-/月](\\d{1,2})[日]?");
    QRegularExpressionMatchIterator dateIt = dateRegex.globalMatch(content);
    QStringList dates;
    while (dateIt.hasNext()) {
        QRegularExpressionMatch match = dateIt.next();
        dates << match.captured(0);
    }
    if (!dates.isEmpty()) {
        entities["dates"] = QJsonArray::fromStringList(dates);
    }
    
    // 提取金额
    QRegularExpression moneyRegex("(\\d+(\\.\\d+)?)[元|¥|$]");
    QRegularExpressionMatchIterator moneyIt = moneyRegex.globalMatch(content);
    QStringList amounts;
    while (moneyIt.hasNext()) {
        QRegularExpressionMatch match = moneyIt.next();
        amounts << match.captured(0);
    }
    if (!amounts.isEmpty()) {
        entities["amounts"] = QJsonArray::fromStringList(amounts);
    }
    
    // 提取姓名
    QRegularExpression nameRegex("(?:先生|女士|同志|老师)\s*([\u4e00-\u9fa5]{2,4})");
    QRegularExpressionMatchIterator nameIt = nameRegex.globalMatch(content);
    QStringList names;
    while (nameIt.hasNext()) {
        QRegularExpressionMatch match = nameIt.next();
        names << match.captured(1);
    }
    if (!names.isEmpty()) {
        entities["names"] = QJsonArray::fromStringList(names);
    }
    
    return entities;
}
