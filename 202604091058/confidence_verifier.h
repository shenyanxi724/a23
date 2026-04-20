#ifndef CONFIDENCE_VERIFIER_H
#define CONFIDENCE_VERIFIER_H

#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QMap>
#include "apiclient.h"

class ConfidenceVerifier : public QObject
{
    Q_OBJECT
public:
    explicit ConfidenceVerifier(QObject *parent = nullptr);
    
    // 设置API客户端
    void setApiClient(ApiClient *client);
    
    // 验证低置信度匹配
    void verifyLowConfidenceMatches(const QMap<QString, QString> &lowConfidenceMatches, 
                                   const QJsonObject &data);
    
    // 设置置信度阈值
    void setConfidenceThreshold(double threshold);
    
signals:
    // 验证完成信号
    void verificationComplete(const QMap<QString, QString> &verifiedMatches);
    
private slots:
    // 处理API响应
    void onChatSuccess(const QString &content);
    void onError(const QString &errorMsg);
    
private:
    ApiClient *m_apiClient = nullptr;
    double m_confidenceThreshold = 0.7; // 置信度阈值
    QMap<QString, QString> m_pendingMatches; // 待验证的匹配
    QJsonObject m_data; // 原始数据
    
    // 构建验证提示
    QString buildVerificationPrompt(const QMap<QString, QString> &matches, const QJsonObject &data);
    
    // 解析大模型响应
    QMap<QString, QString> parseModelResponse(const QString &response);
};

#endif // CONFIDENCE_VERIFIER_H
