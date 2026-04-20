#ifndef DOCUMENT_FUSION_H
#define DOCUMENT_FUSION_H

#include <QObject>
#include <QStringList>
#include <QJsonObject>
#include <QJsonArray>
#include <QMap>

class DocumentFusion : public QObject
{
    Q_OBJECT
public:
    explicit DocumentFusion(QObject *parent = nullptr);
    
    // 生成多文档对比表
    QJsonObject generateComparisonTable(const QStringList &docPaths, const QStringList &keyFields);
    
    // 检测文档间的冲突信息
    QJsonObject detectConflicts(const QStringList &docPaths, const QStringList &keyFields);
    
    // 生成时间线
    QJsonObject generateTimeline(const QStringList &docPaths);
    
    // 分析文档类型
    QString detectDocumentType(const QString &content);
    
signals:
    // 分析进度信号
    void analysisProgress(int progress, int total);
    
    // 分析完成信号
    void analysisCompleted(const QJsonObject &result);
    
private:
    // 提取文档内容
    QString extractDocumentContent(const QString &docPath);
    
    // 从文档中提取关键信息
    QJsonObject extractKeyInfo(const QString &content, const QStringList &keyFields);
    
    // 提取时间节点
    QJsonArray extractTimeNodes(const QString &content);
    
    // 检测字段冲突
    QJsonArray detectFieldConflicts(const QMap<QString, QJsonObject> &docInfos, const QString &field);
    
    // 生成甘特图数据
    QJsonObject generateGanttData(const QJsonArray &timeNodes);
};

#endif // DOCUMENT_FUSION_H
