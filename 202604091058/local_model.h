#ifndef LOCAL_MODEL_H
#define LOCAL_MODEL_H

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>

class LocalModel : public QObject
{
    Q_OBJECT
public:
    static LocalModel* instance();
    
    // 初始化本地模型
    bool initialize();
    
    // 字段匹配
    double matchFields(const QString &field1, const QString &field2);
    
    // 简单文本分类
    QString classifyDocument(const QString &content);
    
    // 提取简单实体
    QJsonObject extractEntities(const QString &content);
    
    // 检查是否可用
    bool isAvailable();
    
private:
    LocalModel(QObject *parent = nullptr);
    ~LocalModel();
    
    static LocalModel* m_instance;
    bool m_initialized;
    
    // 简单的字符串相似度计算
    double calculateSimilarity(const QString &s1, const QString &s2);
    
    // 文档类型分类规则
    QString classifyByRules(const QString &content);
    
    // 简单实体提取规则
    QJsonObject extractEntitiesByRules(const QString &content);
};

#endif // LOCAL_MODEL_H
