#include "cache_manager.h"
#include <QFileInfo>
#include <QDebug>

CacheManager* CacheManager::m_instance = nullptr;

CacheManager::CacheManager(QObject *parent) : QObject(parent)
{
    m_maxCacheSize = 100; // 默认缓存100个文档
}

CacheManager::~CacheManager()
{}

CacheManager* CacheManager::instance()
{
    if (!m_instance) {
        m_instance = new CacheManager();
    }
    return m_instance;
}

QString CacheManager::generateDocumentKey(const QString &docPath)
{
    QFileInfo info(docPath);
    return info.canonicalFilePath();
}

QString CacheManager::generateFieldKey(const QString &docPath, const QString &fieldName)
{
    return generateDocumentKey(docPath) + "::" + fieldName;
}

bool CacheManager::hasDocumentCache(const QString &docPath)
{
    QMutexLocker locker(&m_mutex);
    QString key = generateDocumentKey(docPath);
    return m_documentCache.contains(key);
}

QJsonObject CacheManager::getDocumentCache(const QString &docPath)
{
    QMutexLocker locker(&m_mutex);
    QString key = generateDocumentKey(docPath);
    if (m_documentCache.contains(key)) {
        return m_documentCache[key];
    }
    return QJsonObject();
}

void CacheManager::setDocumentCache(const QString &docPath, const QJsonObject &data)
{
    QMutexLocker locker(&m_mutex);
    QString key = generateDocumentKey(docPath);
    m_documentCache[key] = data;
    cleanupCache();
}

bool CacheManager::hasFieldCache(const QString &docPath, const QString &fieldName)
{
    QMutexLocker locker(&m_mutex);
    QString docKey = generateDocumentKey(docPath);
    return m_fieldCache.contains(docKey) && m_fieldCache[docKey].contains(fieldName);
}

QJsonValue CacheManager::getFieldCache(const QString &docPath, const QString &fieldName)
{
    QMutexLocker locker(&m_mutex);
    QString docKey = generateDocumentKey(docPath);
    if (m_fieldCache.contains(docKey) && m_fieldCache[docKey].contains(fieldName)) {
        return m_fieldCache[docKey][fieldName];
    }
    return QJsonValue();
}

void CacheManager::setFieldCache(const QString &docPath, const QString &fieldName, const QJsonValue &value)
{
    QMutexLocker locker(&m_mutex);
    QString docKey = generateDocumentKey(docPath);
    m_fieldCache[docKey][fieldName] = value;
    cleanupCache();
}

void CacheManager::clearDocumentCache(const QString &docPath)
{
    QMutexLocker locker(&m_mutex);
    QString key = generateDocumentKey(docPath);
    m_documentCache.remove(key);
    m_fieldCache.remove(key);
}

void CacheManager::clearFieldCache(const QString &docPath, const QString &fieldName)
{
    QMutexLocker locker(&m_mutex);
    QString docKey = generateDocumentKey(docPath);
    if (m_fieldCache.contains(docKey)) {
        m_fieldCache[docKey].remove(fieldName);
    }
}

void CacheManager::clearAllCache()
{
    QMutexLocker locker(&m_mutex);
    m_documentCache.clear();
    m_fieldCache.clear();
}

int CacheManager::getCacheSize()
{
    QMutexLocker locker(&m_mutex);
    return m_documentCache.size();
}

void CacheManager::setMaxCacheSize(int maxSize)
{
    QMutexLocker locker(&m_mutex);
    m_maxCacheSize = maxSize;
    cleanupCache();
}

void CacheManager::cleanupCache()
{
    // 检查缓存大小，如果超过限制，删除最早的缓存
    while (m_documentCache.size() > m_maxCacheSize) {
        QString firstKey = m_documentCache.keys().first();
        m_documentCache.remove(firstKey);
        m_fieldCache.remove(firstKey);
    }
}
