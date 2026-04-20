#ifndef EXPLAINABLE_OUTPUT_H
#define EXPLAINABLE_OUTPUT_H

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>

class ExplainableOutput : public QObject
{
    Q_OBJECT
public:
    explicit ExplainableOutput(QObject *parent = nullptr);
    
    // 为提取结果添加置信度标注
    QJsonObject addConfidenceScores(const QJsonObject &extractedData, const QString &content);
    
    // 为提取结果添加来源定位
    QJsonObject addSourceLocation(const QJsonObject &extractedData, const QString &content);
    
    // 生成低置信度高亮的HTML
    QString generateHighlightedHtml(const QJsonObject &extractedData);
    
    // 设置置信度阈值
    void setConfidenceThreshold(double threshold);
    
    // 获取置信度阈值
    double getConfidenceThreshold();
    
signals:
    // 输出生成完成信号
    void outputGenerated(const QJsonObject &output);
    
private:
    // 置信度阈值
    double m_confidenceThreshold;
    
    // 计算文本相似度
    double calculateSimilarity(const QString &s1, const QString &s2);
    
    // 定位文本在原文中的位置
    QJsonObject findTextLocation(const QString &text, const QString &content);
    
    // 生成HTML高亮
    QString generateHtmlHighlight(const QString &text, double confidence);
};

#endif // EXPLAINABLE_OUTPUT_H
