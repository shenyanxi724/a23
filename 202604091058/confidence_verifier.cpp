#include "confidence_verifier.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDebug>

ConfidenceVerifier::ConfidenceVerifier(QObject *parent) : QObject(parent)
{}

void ConfidenceVerifier::setApiClient(ApiClient *client)
{
    m_apiClient = client;
    if (m_apiClient) {
        connect(m_apiClient, &ApiClient::chatSuccess, this, &ConfidenceVerifier::onChatSuccess);
        connect(m_apiClient, &ApiClient::error, this, &ConfidenceVerifier::onError);
    }
}

void ConfidenceVerifier::setConfidenceThreshold(double threshold)
{
    m_confidenceThreshold = threshold;
}

void ConfidenceVerifier::verifyLowConfidenceMatches(const QMap<QString, QString> &lowConfidenceMatches, const QJsonObject &data)
{
    if (lowConfidenceMatches.isEmpty()) {
        emit verificationComplete(QMap<QString, QString>());
        return;
    }
    
    m_pendingMatches = lowConfidenceMatches;
    m_data = data;
    
    QString prompt = buildVerificationPrompt(lowConfidenceMatches, data);
    
    if (m_apiClient) {
        QString systemPrompt = "你是一个专业的文档信息提取助手，负责验证字段匹配的准确性。请分析以下字段匹配是否正确，并返回修正后的匹配结果。";
        m_apiClient->sendChat(systemPrompt, prompt);
    } else {
        qWarning() << "API client not set";
        emit verificationComplete(QMap<QString, QString>());
    }
}

QString ConfidenceVerifier::buildVerificationPrompt(const QMap<QString, QString> &matches, const QJsonObject &data)
{
    QString prompt = "请验证以下字段匹配是否正确：\n";
    
    for (auto it = matches.begin(); it != matches.end(); ++it) {
        QString header = it.key();
        QString field = it.value();
        QString value = data.contains(field) ? data[field].toString() : "[无对应值]";
        prompt += QString("- 表头：%1，匹配字段：%2，字段值：%3\n").arg(header).arg(field).arg(value);
    }
    
    prompt += "\n请返回修正后的匹配结果，格式为：\n";
    prompt += "{\n";
    prompt += "  \"表头1\": \"正确的字段名1\",\n";
    prompt += "  \"表头2\": \"正确的字段名2\"\n";
    prompt += "}\n";
    prompt += "如果某个表头没有正确的匹配字段，请将其值设为null。";
    
    return prompt;
}

void ConfidenceVerifier::onChatSuccess(const QString &content)
{
    QMap<QString, QString> verifiedMatches = parseModelResponse(content);
    emit verificationComplete(verifiedMatches);
}

void ConfidenceVerifier::onError(const QString &errorMsg)
{
    qWarning() << "Verification error:" << errorMsg;
    // 出错时返回空结果，使用原始匹配
    emit verificationComplete(QMap<QString, QString>());
}

QMap<QString, QString> ConfidenceVerifier::parseModelResponse(const QString &response)
{
    QMap<QString, QString> verifiedMatches;
    
    // 尝试解析JSON响应
    QJsonDocument doc = QJsonDocument::fromJson(response.toUtf8());
    if (doc.isObject()) {
        QJsonObject obj = doc.object();
        for (auto it = obj.begin(); it != obj.end(); ++it) {
            QString header = it.key();
            QJsonValue value = it.value();
            if (value.isString() && !value.toString().isEmpty() && value.toString() != "null") {
                verifiedMatches[header] = value.toString();
            }
        }
    } else {
        // 如果不是JSON格式，尝试从文本中提取
        qWarning() << "Invalid JSON response, using original matches";
        verifiedMatches = m_pendingMatches;
    }
    
    return verifiedMatches;
}
