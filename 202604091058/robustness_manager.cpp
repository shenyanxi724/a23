#include "robustness_manager.h"
#include <QNetworkInterface>
#include <QDir>
#include <QDateTime>
#include <QJsonDocument>
#include <QDebug>
#include <QThread>
#include <QEventLoop>
#include <QtMath>
#include <QRandomGenerator>

RobustnessManager* RobustnessManager::m_instance = nullptr;

RobustnessManager::RobustnessManager(QObject *parent) : QObject(parent)
{
    // 初始化日志文件
    QString logDir = QDir::homePath() + "/AppData/Local/A23_DocExtractor/logs";
    QDir().mkpath(logDir);
    QString logFileName = logDir + "/" + QDateTime::currentDateTime().toString("yyyyMMdd") + ".log";
    m_logFile.setFileName(logFileName);
    m_logFile.open(QIODevice::Append | QIODevice::Text);
    
    // 初始化批量处理进度目录
    m_progressDir = QDir::homePath() + "/AppData/Local/A23_DocExtractor/progress";
    QDir().mkpath(m_progressDir);
}

RobustnessManager::~RobustnessManager()
{
    if (m_logFile.isOpen()) {
        m_logFile.close();
    }
}

RobustnessManager* RobustnessManager::instance()
{
    if (!m_instance) {
        m_instance = new RobustnessManager();
    }
    return m_instance;
}

QNetworkReply* RobustnessManager::sendRequestWithRetry(QNetworkAccessManager *manager, const QNetworkRequest &request, const QByteArray &data, int maxRetries)
{
    int retryCount = 0;
    QNetworkReply *reply = nullptr;
    
    while (retryCount < maxRetries) {
        // 检查网络连接
        if (!isNetworkAvailable()) {
            logWarning("Network", "Network not available, waiting...");
            QThread::sleep(5); // 等待网络恢复
            continue;
        }
        
        // 发送请求
        reply = manager->post(request, data);
        
        // 等待请求完成
        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        timer.start(30000); // 30秒超时
        loop.exec();
        
        // 检查请求是否成功
        if (reply->error() == QNetworkReply::NoError) {
            return reply;
        }
        
        // 处理错误
        logError("API", QString("Request failed: %1").arg(reply->errorString()));
        
        // 重试
        retryCount++;
        if (retryCount < maxRetries) {
            int backoffTime = calculateBackoffTime(retryCount);
            logInfo("API", QString("Retrying in %1 seconds...").arg(backoffTime));
            QThread::sleep(backoffTime);
            delete reply;
            reply = nullptr;
        }
    }
    
    return reply;
}

bool RobustnessManager::isNetworkAvailable()
{
    return checkNetworkConnection();
}

bool RobustnessManager::saveBatchProgress(const QString &batchId, const QJsonObject &progress)
{
    QString progressFile = m_progressDir + "/" + batchId + ".json";
    QFile file(progressFile);
    
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        logError("Progress", QString("Failed to open progress file: %1").arg(progressFile));
        return false;
    }
    
    QJsonDocument doc(progress);
    file.write(doc.toJson());
    file.close();
    
    return true;
}

QJsonObject RobustnessManager::loadBatchProgress(const QString &batchId)
{
    QString progressFile = m_progressDir + "/" + batchId + ".json";
    QFile file(progressFile);
    
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        logWarning("Progress", QString("Progress file not found: %1").arg(progressFile));
        return QJsonObject();
    }
    
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    
    if (!doc.isObject()) {
        logError("Progress", QString("Invalid progress file: %1").arg(progressFile));
        return QJsonObject();
    }
    
    return doc.object();
}

void RobustnessManager::logError(const QString &module, const QString &error)
{
    QString logEntry = QString("[%1] [%2] ERROR: %3\n").arg(
        QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"),
        module,
        error
    );
    
    QMutexLocker locker(&m_logMutex);
    if (m_logFile.isOpen()) {
        m_logFile.write(logEntry.toUtf8());
        m_logFile.flush();
    }
    qCritical() << logEntry.trimmed();
}

void RobustnessManager::logWarning(const QString &module, const QString &warning)
{
    QString logEntry = QString("[%1] [%2] WARNING: %3\n").arg(
        QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"),
        module,
        warning
    );
    
    QMutexLocker locker(&m_logMutex);
    if (m_logFile.isOpen()) {
        m_logFile.write(logEntry.toUtf8());
        m_logFile.flush();
    }
    qWarning() << logEntry.trimmed();
}

void RobustnessManager::logInfo(const QString &module, const QString &info)
{
    QString logEntry = QString("[%1] [%2] INFO: %3\n").arg(
        QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"),
        module,
        info
    );
    
    QMutexLocker locker(&m_logMutex);
    if (m_logFile.isOpen()) {
        m_logFile.write(logEntry.toUtf8());
        m_logFile.flush();
    }
    qInfo() << logEntry.trimmed();
}

QString RobustnessManager::getLogFilePath()
{
    return m_logFile.fileName();
}

int RobustnessManager::calculateBackoffTime(int attempt)
{
    // 指数退避算法：2^attempt + 随机数(0-1000ms)
    int baseTime = qPow(2, attempt);
    const int randomTime = QRandomGenerator::global()->bounded(1000);
    return baseTime + randomTime / 1000;
}

bool RobustnessManager::checkNetworkConnection()
{
    // Qt 6 已移除 QNetworkConfigurationManager；用网络接口判断是否有非回环活动连接（与“能上网”近似）
    const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface &ni : interfaces) {
        const QNetworkInterface::InterfaceFlags f = ni.flags();
        if (f.testFlag(QNetworkInterface::IsUp)
            && f.testFlag(QNetworkInterface::IsRunning)
            && !f.testFlag(QNetworkInterface::IsLoopBack)) {
            return true;
        }
    }
    return false;
}
