#ifndef CACHE_MANAGER_H
#define CACHE_MANAGER_H

#include <QObject>
#include <QMap>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QFileInfo>
#include <QMutex>

class CacheManager : public QObject
{
    Q_OBJECT
public:
    static CacheManager* instance();
    
    // 文档级缓存
    bool hasDocumentCache(const QString &docPath);
    QJsonObject getDocumentCache(const QString &docPath);
    void setDocumentCache(const QString &docPath, const QJsonObject &data);
    
    // 字段级缓存
    bool hasFieldCache(const QString &docPath, const QString &fieldName);
    QJsonValue getFieldCache(const QString &docPath, const QString &fieldName);
    void setFieldCache(const QString &docPath, const QString &fieldName, const QJsonValue &value);
    
    // 清除缓存
    void clearDocumentCache(const QString &docPath);
    void clearFieldCache(const QString &docPath, const QString &fieldName);
    void clearAllCache();
    
    // 缓存大小管理
    int getCacheSize();
    void setMaxCacheSize(int maxSize);
    
private:
    CacheManager(QObject *parent = nullptr);
    ~CacheManager();
    
    static CacheManager* m_instance;
    
    // 文档级缓存
    QMap<QString, QJsonObject> m_documentCache;
    // 字段级缓存
    QMap<QString, QMap<QString, QJsonValue>> m_fieldCache;
    // 缓存大小限制
    int m_maxCacheSize;
    // 互斥锁，保证线程安全
    QMutex m_mutex;
    
    // 生成文档缓存键
    QString generateDocumentKey(const QString &docPath);
    // 生成字段缓存键
    QString generateFieldKey(const QString &docPath, const QString &fieldName);
    // 检查并清理过期缓存
    void cleanupCache();
};

#endif // CACHE_MANAGER_H
