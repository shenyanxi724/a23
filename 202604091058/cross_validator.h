#ifndef CROSS_VALIDATOR_H
#define CROSS_VALIDATOR_H

#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QMap>
#include <QVector>

class CrossValidator
{
public:
    CrossValidator();
    
    // 添加文档数据
    void addDocumentData(const QString &docId, const QJsonObject &data);
    
    // 执行交叉验证，返回验证后的数据
    QJsonObject validate();
    
    // 设置置信度阈值
    void setConfidenceThreshold(double threshold);
    
    // 获取验证结果的置信度
    QMap<QString, double> getConfidenceScores();
    
private:
    // 存储所有文档的数据
    QMap<QString, QJsonObject> m_documents;
    
    // 置信度阈值
    double m_confidenceThreshold = 0.6;
    
    // 验证结果的置信度
    QMap<QString, double> m_confidenceScores;
    
    // 计算字段值的众数
    QString calculateMode(const QVector<QString> &values);
    
    // 计算字段值的一致性得分
    double calculateConsistencyScore(const QVector<QString> &values);
};

#endif // CROSS_VALIDATOR_H
