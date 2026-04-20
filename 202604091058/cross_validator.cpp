#include "cross_validator.h"
#include <QMap>
#include <QVector>
#include <algorithm>
#include <QDebug>

CrossValidator::CrossValidator()
{}

void CrossValidator::addDocumentData(const QString &docId, const QJsonObject &data)
{
    m_documents[docId] = data;
}

QJsonObject CrossValidator::validate()
{
    QJsonObject validatedData;
    m_confidenceScores.clear();
    
    // 收集所有字段
    QMap<QString, QVector<QString>> fieldValues;
    
    for (auto it = m_documents.begin(); it != m_documents.end(); ++it) {
        const QJsonObject &data = it.value();
        for (auto dataIt = data.begin(); dataIt != data.end(); ++dataIt) {
            QString field = dataIt.key();
            QString value = dataIt.value().toString();
            if (!value.isEmpty()) {
                fieldValues[field].append(value);
            }
        }
    }
    
    // 对每个字段执行交叉验证
    for (auto it = fieldValues.begin(); it != fieldValues.end(); ++it) {
        QString field = it.key();
        QVector<QString> values = it.value();
        
        if (values.size() == 1) {
            // 只有一个文档有该字段，直接使用
            validatedData[field] = values[0];
            m_confidenceScores[field] = 0.5; // 置信度较低
        } else {
            // 计算众数
            QString modeValue = calculateMode(values);
            // 计算一致性得分
            double consistencyScore = calculateConsistencyScore(values);
            
            if (consistencyScore >= m_confidenceThreshold) {
                validatedData[field] = modeValue;
                m_confidenceScores[field] = consistencyScore;
            }
        }
    }
    
    return validatedData;
}

void CrossValidator::setConfidenceThreshold(double threshold)
{
    m_confidenceThreshold = threshold;
}

QMap<QString, double> CrossValidator::getConfidenceScores()
{
    return m_confidenceScores;
}

QString CrossValidator::calculateMode(const QVector<QString> &values)
{
    QMap<QString, int> frequencyMap;
    
    // 统计每个值的出现频率
    for (const QString &value : values) {
        frequencyMap[value]++;
    }
    
    // 找到出现频率最高的值
    QString modeValue;
    int maxFrequency = 0;
    
    for (auto it = frequencyMap.begin(); it != frequencyMap.end(); ++it) {
        if (it.value() > maxFrequency) {
            maxFrequency = it.value();
            modeValue = it.key();
        }
    }
    
    return modeValue;
}

double CrossValidator::calculateConsistencyScore(const QVector<QString> &values)
{
    if (values.isEmpty()) return 0.0;
    
    // 统计每个值的出现频率
    QMap<QString, int> frequencyMap;
    for (const QString &value : values) {
        frequencyMap[value]++;
    }
    
    // 找到最高频率
    int maxFrequency = 0;
    for (auto it = frequencyMap.begin(); it != frequencyMap.end(); ++it) {
        if (it.value() > maxFrequency) {
            maxFrequency = it.value();
        }
    }
    
    // 计算一致性得分：最高频率 / 总数量
    double consistencyScore = static_cast<double>(maxFrequency) / values.size();
    
    return consistencyScore;
}
