#include "semantic_matcher.h"
#include <QRegularExpression>
#include <QStringList>
#include <algorithm>

SemanticMatcher::SemanticMatcher()
{
    initSynonyms();
    initStandardMap();
}

void SemanticMatcher::initSynonyms()
{
    // 初始化同义词表
    synonymMap["甲方"] = {"合同甲方", "出租方", "发包方", "采购方", "买方"};
    synonymMap["乙方"] = {"合同乙方", "承租方", "承包方", "供应商", "卖方"};
    synonymMap["日期"] = {"时间", "年月日", "日期时间", "发生时间"};
    synonymMap["金额"] = {"费用", "价格", "价款", "金额"};
    synonymMap["项目"] = {"工程", "任务", "事项", "内容"};
    synonymMap["负责人"] = {"联系人", "对接人", "负责人"};
    synonymMap["地址"] = {"地点", "位置", "场所"};
    synonymMap["电话"] = {"联系方式", "手机号", "电话号码"};
    synonymMap["邮箱"] = {"电子邮箱", "邮件地址"};
    synonymMap["公司"] = {"企业", "单位", "组织"};
    synonymMap["姓名"] = {"名称", "名字", "称谓"};
    synonymMap["编号"] = {"序号", "编码", "ID", "识别码"};
    synonymMap["数量"] = {"数目", "个数", "件数"};
    synonymMap["规格"] = {"型号", "尺寸", "规格型号"};
    synonymMap["备注"] = {"说明", "备注信息", "附加信息"};
    synonymMap["状态"] = {"情况", "状况", "进度"};
    synonymMap["开始时间"] = {"启动时间", "开始日期", "起始时间"};
    synonymMap["结束时间"] = {"完成时间", "结束日期", "终止时间"};
}

void SemanticMatcher::initStandardMap()
{
    // 初始化标准化映射表
    standardMap["合同甲方"] = "甲方";
    standardMap["出租方"] = "甲方";
    standardMap["发包方"] = "甲方";
    standardMap["采购方"] = "甲方";
    standardMap["买方"] = "甲方";
    standardMap["合同乙方"] = "乙方";
    standardMap["承租方"] = "乙方";
    standardMap["承包方"] = "乙方";
    standardMap["供应商"] = "乙方";
    standardMap["卖方"] = "乙方";
    standardMap["时间"] = "日期";
    standardMap["年月日"] = "日期";
    standardMap["日期时间"] = "日期";
    standardMap["发生时间"] = "日期";
    standardMap["费用"] = "金额";
    standardMap["价格"] = "金额";
    standardMap["价款"] = "金额";
    standardMap["工程"] = "项目";
    standardMap["任务"] = "项目";
    standardMap["事项"] = "项目";
    standardMap["内容"] = "项目";
    standardMap["联系人"] = "负责人";
    standardMap["对接人"] = "负责人";
    standardMap["地点"] = "地址";
    standardMap["位置"] = "地址";
    standardMap["场所"] = "地址";
    standardMap["联系方式"] = "电话";
    standardMap["手机号"] = "电话";
    standardMap["电话号码"] = "电话";
    standardMap["电子邮箱"] = "邮箱";
    standardMap["邮件地址"] = "邮箱";
    standardMap["企业"] = "公司";
    standardMap["单位"] = "公司";
    standardMap["组织"] = "公司";
    standardMap["名称"] = "姓名";
    standardMap["名字"] = "姓名";
    standardMap["称谓"] = "姓名";
    standardMap["序号"] = "编号";
    standardMap["编码"] = "编号";
    standardMap["ID"] = "编号";
    standardMap["识别码"] = "编号";
    standardMap["数目"] = "数量";
    standardMap["个数"] = "数量";
    standardMap["件数"] = "数量";
    standardMap["型号"] = "规格";
    standardMap["尺寸"] = "规格";
    standardMap["规格型号"] = "规格";
    standardMap["说明"] = "备注";
    standardMap["备注信息"] = "备注";
    standardMap["附加信息"] = "备注";
    standardMap["情况"] = "状态";
    standardMap["状况"] = "状态";
    standardMap["进度"] = "状态";
    standardMap["启动时间"] = "开始时间";
    standardMap["开始日期"] = "开始时间";
    standardMap["起始时间"] = "开始时间";
    standardMap["完成时间"] = "结束时间";
    standardMap["结束日期"] = "结束时间";
    standardMap["终止时间"] = "结束时间";
}

double SemanticMatcher::calculateSimilarity(const QString &s1, const QString &s2)
{
    QString lowerS1 = s1.toLower();
    QString lowerS2 = s2.toLower();
    
    // 完全匹配
    if (lowerS1 == lowerS2) return 1.0;
    
    // 检查是否为同义词
    if (synonymMap.contains(lowerS1)) {
        if (synonymMap[lowerS1].contains(lowerS2)) {
            return 0.95;
        }
    }
    if (synonymMap.contains(lowerS2)) {
        if (synonymMap[lowerS2].contains(lowerS1)) {
            return 0.95;
        }
    }
    
    // 检查是否有标准化映射
    QString standardS1 = getStandardName(lowerS1);
    QString standardS2 = getStandardName(lowerS2);
    if (standardS1 == standardS2 && !standardS1.isEmpty()) {
        return 0.9;
    }
    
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
    
    return similarity * 0.6; // 编辑距离匹配权重较低
}

QString SemanticMatcher::getStandardName(const QString &fieldName)
{
    QString lowerName = fieldName.toLower();
    if (standardMap.contains(lowerName)) {
        return standardMap[lowerName];
    }
    return lowerName;
}

QString SemanticMatcher::findBestMatch(const QString &input, const QVector<QString> &candidates)
{
    double bestScore = 0.0;
    QString bestMatch;
    
    for (const QString &candidate : candidates) {
        double score = calculateSimilarity(input, candidate);
        if (score > bestScore) {
            bestScore = score;
            bestMatch = candidate;
        }
    }
    
    return bestMatch;
}

QMap<QString, QString> SemanticMatcher::matchFields(const QVector<QString> &headers, const QVector<QString> &fields)
{
    QMap<QString, QString> matches;
    SemanticMatcher matcher;
    
    for (const QString &header : headers) {
        QString bestMatch = matcher.findBestMatch(header, fields);
        if (!bestMatch.isEmpty()) {
            matches[header] = bestMatch;
        }
    }
    
    return matches;
}
