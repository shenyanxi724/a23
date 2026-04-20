#include "apiclient.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSslConfiguration>
#include <QDebug>
#include <QRegularExpression>

ApiClient::ApiClient(QObject *parent)
    : QObject{parent}
{
    m_manager = new QNetworkAccessManager(this);
    m_timeoutTimer = new QTimer(this);
    m_timeoutTimer->setSingleShot(true);
    connect(m_timeoutTimer, &QTimer::timeout, this, &ApiClient::onTimeout);

    m_speedTimer = new QTimer(this);
    m_speedTimer->setInterval(500);
    connect(m_speedTimer, &QTimer::timeout, this, &ApiClient::onSpeedUpdate);

    m_requestTimer = new QElapsedTimer();
}

void ApiClient::setTimeout(int ms) { m_timeoutMs = ms; }
void ApiClient::setApiKey(const QString &apiKey) { m_apiKey = apiKey; }
void ApiClient::setModel(const QString &model) { m_model = model; }
void ApiClient::setUrl(const QString &url) { m_url = url; }

void ApiClient::sendRequest(const QString &prompt)
{
    QJsonObject data;
    data["model"] = m_model;
    QJsonArray messages;
    QJsonObject userMsg;
    userMsg["role"] = "user";
    userMsg["content"] = prompt;
    messages.append(userMsg);
    data["messages"] = messages;
    data["stream"] = false;

    QNetworkRequest request(m_url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Authorization", "Bearer " + m_apiKey.toUtf8());
    request.setSslConfiguration(QSslConfiguration::defaultConfiguration());
    request.setTransferTimeout(m_timeoutMs);

    m_currentReply = m_manager->post(request, QJsonDocument(data).toJson());
    connect(m_currentReply, &QNetworkReply::finished, this, &ApiClient::onReplyFinished);
    m_timeoutTimer->start(m_timeoutMs);
}

void ApiClient::sendChat(const QString &systemPrompt, const QString &userPrompt)
{
    QString truncatedUser = userPrompt;
    if (truncatedUser.length() > 2000) {
        truncatedUser = truncatedUser.left(2000) + "\n...[文档内容已截断以加快处理速度]";
        qDebug() << "Document truncated to 2000 chars for API speed";
    }

    QJsonObject data;
    data["model"] = m_model;
    QJsonArray messages;

    if (!systemPrompt.isEmpty()) {
        QJsonObject sysMsg;
        sysMsg["role"] = "system";
        sysMsg["content"] = systemPrompt;
        messages.append(sysMsg);
    }

    QJsonObject userMsg;
    userMsg["role"] = "user";
    userMsg["content"] = truncatedUser;
    messages.append(userMsg);

    data["messages"] = messages;
    data["stream"] = false;

    QUrl fullUrl(m_url);
    if (!fullUrl.path().endsWith("/chat/completions")) {
        fullUrl.setPath(fullUrl.path() + "/chat/completions");
    }
    QNetworkRequest request(fullUrl);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Authorization", "Bearer " + m_apiKey.toUtf8());
    request.setSslConfiguration(QSslConfiguration::defaultConfiguration());
    request.setTransferTimeout(m_timeoutMs);

    m_currentReply = m_manager->post(request, QJsonDocument(data).toJson());
    connect(m_currentReply, &QNetworkReply::finished, this, &ApiClient::onReplyFinished);
    m_timeoutTimer->start(m_timeoutMs);
}

void ApiClient::sendChatStream(const QString &systemPrompt, const QString &userPrompt)
{
    QString truncatedUser = userPrompt;
    if (truncatedUser.length() > 2000) {
        truncatedUser = truncatedUser.left(2000) + "\n...[文档内容已截断以加快处理速度]";
        qDebug() << "Document truncated to 2000 chars for streaming API";
    }

    QJsonObject data;
    data["model"] = m_model;
    QJsonArray messages;

    if (!systemPrompt.isEmpty()) {
        QJsonObject sysMsg;
        sysMsg["role"] = "system";
        sysMsg["content"] = systemPrompt;
        messages.append(sysMsg);
    }

    QJsonObject userMsg;
    userMsg["role"] = "user";
    userMsg["content"] = truncatedUser;
    messages.append(userMsg);

    data["messages"] = messages;
    data["stream"] = true;

    QUrl fullUrl(m_url);
    if (!fullUrl.path().endsWith("/chat/completions")) {
        fullUrl.setPath(fullUrl.path() + "/chat/completions");
    }
    QNetworkRequest request(fullUrl);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Authorization", "Bearer " + m_apiKey.toUtf8());
    request.setSslConfiguration(QSslConfiguration::defaultConfiguration());
    request.setTransferTimeout(m_timeoutMs);

    m_isStreaming = true;
    m_accumulatedContent.clear();
    m_lastBytesReceived = 0;

    m_currentReply = m_manager->post(request, QJsonDocument(data).toJson());
    connect(m_currentReply, &QNetworkReply::readyRead, this, &ApiClient::onReplyReadyRead);
    connect(m_currentReply, &QNetworkReply::finished, this, &ApiClient::onReplyFinished);
    m_timeoutTimer->start(m_timeoutMs);
    m_requestTimer->start();
    m_speedTimer->start();
}

void ApiClient::onReplyReadyRead()
{
    if (!m_currentReply || !m_isStreaming) return;

    QByteArray data = m_currentReply->readAll();
    processStreamData(data);
}

void ApiClient::processStreamData(const QByteArray &data)
{
    QString text = QString::fromUtf8(data);
    QStringList lines = text.split("\n", Qt::SkipEmptyParts);

    for (const QString &line : lines) {
        if (line.startsWith("data: ")) {
            QString jsonStr = line.mid(6).trimmed();
            if (jsonStr == "[DONE]") {
                continue;
            }

            QString delta = parseDeltaFromSSE(jsonStr);
            if (!delta.isEmpty()) {
                m_accumulatedContent += delta;
                emit streamReady(delta);
            }
        }
    }
}

QString ApiClient::parseDeltaFromSSE(const QString &jsonStr)
{
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError) return "";

    QJsonObject obj = doc.object();
    if (obj.contains("choices")) {
        QJsonArray choices = obj["choices"].toArray();
        if (!choices.isEmpty()) {
            QJsonObject first = choices[0].toObject();
            if (first.contains("delta")) {
                QJsonObject delta = first["delta"].toObject();
                return delta["content"].toString();
            }
        }
    }
    return "";
}

void ApiClient::onSpeedUpdate()
{
    if (!m_requestTimer) return;

    qint64 elapsed = m_requestTimer->elapsed();
    if (elapsed > 0) {
        double seconds = elapsed / 1000.0;
        QString timeStr = QString::number(seconds, 'f', 1) + "s";
        emit speedUpdated(timeStr);
    }
}

void ApiClient::onReplyFinished()
{
    m_timeoutTimer->stop();
    m_speedTimer->stop();

    if (m_isStreaming) {
        m_isStreaming = false;
        if (m_currentReply && m_currentReply->error() == QNetworkReply::NoError) {
            emit streamFinished();
            emit chatSuccess(m_accumulatedContent);
        }
        if (m_currentReply) {
            m_currentReply->deleteLater();
            m_currentReply = nullptr;
        }
        return;
    }

    QNetworkReply *reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;

    if (reply->error() == QNetworkReply::NoError) {
        QByteArray ba = reply->readAll();
        emit requestSuccess(ba);

        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(ba, &err);
        if (err.error == QJsonParseError::NoError && doc.isObject()) {
            QJsonObject obj = doc.object();

            if (obj.contains("error")) {
                QJsonObject errorObj = obj["error"].toObject();
                QString errorMsg = errorObj["message"].toString();
                if (errorMsg.isEmpty()) errorMsg = errorObj["error"].toString();
                emit error("API错误：" + errorMsg);
                emit requestFailed(errorMsg);
                reply->deleteLater();
                m_currentReply = nullptr;
                return;
            }

            QString content;
            if (obj.contains("choices")) {
                QJsonArray choices = obj["choices"].toArray();
                if (!choices.isEmpty()) {
                    QJsonObject first = choices[0].toObject();
                    if (first.contains("message")) {
                        content = first["message"].toObject()["content"].toString();
                    } else if (first.contains("text")) {
                        content = first["text"].toString();
                    }
                }
            } else if (obj.contains("output")) {
                content = obj["output"].toObject()["text"].toString();
            }

            if (!content.isEmpty()) {
                emit chatSuccess(content);
            } else {
                emit error("无法从响应中提取文本内容");
                emit requestFailed("无法从响应中提取文本内容");
            }
        } else {
            QString errMsg = "JSON 解析失败: " + err.errorString() + "\n原始响应：" + ba;
            emit error(errMsg);
            emit requestFailed(errMsg);
        }
    } else {
        QString errorMsg = QString("API调用失败：%1\n错误码：%2").arg(reply->errorString()).arg(reply->error());
        emit requestFailed(errorMsg);
        emit error(errorMsg);
    }

    reply->deleteLater();
    m_currentReply = nullptr;
}

void ApiClient::onTimeout()
{
    if (m_currentReply) {
        m_currentReply->abort();
        m_currentReply->deleteLater();
        m_currentReply = nullptr;
    }
    m_isStreaming = false;
    m_speedTimer->stop();
    emit error("请求超时（超过90秒），请稍后重试或使用更快的模型");
    emit requestFailed("请求超时");
}

void ApiClient::stopRequest()
{
    if (m_currentReply) {
        m_currentReply->abort();
        m_currentReply->deleteLater();
        m_currentReply = nullptr;
    }
    m_isStreaming = false;
    m_speedTimer->stop();
    emit error("请求已停止");
    emit requestFailed("请求已停止");
}
