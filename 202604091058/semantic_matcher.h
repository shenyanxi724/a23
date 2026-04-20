#ifndef SEMANTIC_MATCHER_H
#define SEMANTIC_MATCHER_H

#include <QString>
#include <QMap>
#include <QVector>
#include <QJsonObject>

class SemanticMatcher
{
private:
    // 同义词表
    QMap<QString, QVector<QString>> synonymMap;
    // 标准化映射表
    QMap<QString, QString> standardMap;
    
    // 初始化同义词表
    void initSynonyms();
    // 初始化标准化映射表
    void initStandardMap();
    
public:
    SemanticMatcher();
    
    // 计算两个字符串的语义相似度
    double calculateSimilarity(const QString &s1, const QString &s2);
    
    // 获取字段的标准名称
    QString getStandardName(const QString &fieldName);
    
    // 查找最匹配的字段名
    QString findBestMatch(const QString &input, const QVector<QString> &candidates);
    
    // 批量匹配字段
    QMap<QString, QString> matchFields(const QVector<QString> &headers, const QVector<QString> &fields);
};

#endif // SEMANTIC_MATCHER_H
