#ifndef ROBUSTNESS_MANAGER_H
#define ROBUSTNESS_MANAGER_H

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QTimer>
#include <QFile>
#include <QJsonObject>
#include <QJsonArray>
#include <QMutex>

class RobustnessManager : public QObject
{
    Q_OBJECT
public:
    static RobustnessManager* instance();
    
    // API重试机制
    QNetworkReply* sendRequestWithRetry(QNetworkAccessManager *manager, const QNetworkRequest &request, const QByteArray &data, int maxRetries = 3);
    
    // 网络状态检测
    bool isNetworkAvailable();
    
    // 批量处理断点续传
    bool saveBatchProgress(const QString &batchId, const QJsonObject &progress);
    QJsonObject loadBatchProgress(const QString &batchId);
    
    // 异常日志记录
    void logError(const QString &module, const QString &error);
    void logWarning(const QString &module, const QString &warning);
    void logInfo(const QString &module, const QString &info);
    
    // 获取日志文件路径
    QString getLogFilePath();
    
private:
    RobustnessManager(QObject *parent = nullptr);
    ~RobustnessManager();
    
    static RobustnessManager* m_instance;
    
    // 日志文件
    QFile m_logFile;
    QMutex m_logMutex;
    
    // 批量处理进度文件
    QString m_progressDir;
    
    // 指数退避重试
    int calculateBackoffTime(int attempt);
    
    // 检查网络连接
    bool checkNetworkConnection();
};

#endif // ROBUSTNESS_MANAGER_H
