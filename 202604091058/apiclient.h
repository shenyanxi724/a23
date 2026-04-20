#ifndef APICLIENT_H
#define APICLIENT_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QTimer>
#include <QElapsedTimer>

class ApiClient : public QObject
{
    Q_OBJECT
public:
    explicit ApiClient(QObject *parent = nullptr);
    void setApiKey(const QString &apiKey);
    void setModel(const QString &model);
    void setUrl(const QString &url);
    void setTimeout(int ms);

    void sendRequest(const QString &prompt);
    void sendChat(const QString &systemPrompt, const QString &userPrompt);
    void sendChatStream(const QString &systemPrompt, const QString &userPrompt);
    void stopRequest();

    QString getLastModel() const { return m_model; }
    QString getLastApiKey() const { return m_apiKey; }
    QString getLastUrl() const { return m_url; }

signals:
    void requestSuccess(const QByteArray &response);
    void requestFailed(const QString &error);
    void chatSuccess(const QString &content);
    void error(const QString &errorMsg);
    void streamReady(const QString &content);
    void streamFinished();
    void speedUpdated(const QString &speed);

private slots:
    void onReplyFinished();
    void onReplyReadyRead();
    void onTimeout();
    void onSpeedUpdate();

private:
    void processStreamData(const QByteArray &data);
    QString parseDeltaFromSSE(const QString &line);

    QNetworkAccessManager *m_manager;
    QString m_apiKey;
    QString m_model;
    QString m_url;
    QNetworkReply *m_currentReply = nullptr;
    QTimer *m_timeoutTimer;
    QTimer *m_speedTimer;
    QElapsedTimer *m_requestTimer;
    int m_timeoutMs = 90000;
    bool m_isStreaming = false;
    QString m_accumulatedContent;
    qint64 m_lastBytesReceived = 0;
};

#endif // APICLIENT_H
