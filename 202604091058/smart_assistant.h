#ifndef SMART_ASSISTANT_H
#define SMART_ASSISTANT_H

#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QMap>

class SmartAssistant : public QObject
{
    Q_OBJECT
public:
    static SmartAssistant* instance();
    
    // 文档类型自动识别
    QString identifyDocumentType(const QString &content);
    
    // 生成智能建议
    QJsonObject generateSuggestions(const QString &docType, const QString &content);
    
    // 生成批量处理结果汇总
    QJsonObject generateBatchSummary(const QJsonArray &batchResults);
    
    // 添加指令到历史记录
    void addCommandToHistory(const QString &command);
    
    // 获取指令历史记录
    QJsonArray getCommandHistory();
    
    // 执行复合指令
    QJsonObject executeCompoundCommand(const QString &command, const QString &docPath);
    
signals:
    // 智能建议信号
    void suggestionsGenerated(const QJsonObject &suggestions);
    
    // 批量处理汇总信号
    void batchSummaryGenerated(const QJsonObject &summary);
    
    // 指令执行结果信号
    void commandExecuted(const QJsonObject &result);
    
private:
    SmartAssistant(QObject *parent = nullptr);
    ~SmartAssistant();
    
    static SmartAssistant* m_instance;
    
    // 指令历史记录
    QJsonArray m_commandHistory;
    
    // 文档类型与建议的映射
    QMap<QString, QStringList> m_docTypeSuggestions;
    
    // 初始化文档类型建议
    void initDocTypeSuggestions();
    
    // 解析复合指令
    QJsonArray parseCompoundCommand(const QString &command);
};

#endif // SMART_ASSISTANT_H
