#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QJsonObject>
#include <QJsonArray>
#include <QString>

class DatabaseManager
{
public:
    static DatabaseManager& instance();
    bool init(const QString &dbPath = "extractor.db");
    void close();

    // 文档操作
    int insertDocument(int userId, const QString &filePath, const QString &docType,
                       const QString &content = QString());
    bool updateDocumentType(int docId, const QString &docType);
    QJsonObject getDocument(int docId);
    QJsonArray getAllDocuments(int userId);
    QString getDocumentContentByPath(int userId, const QString &filePath);  // 新增：按路径获取内容缓存
    bool deleteDocument(int docId);  // 新增：删除文档
    bool deleteAllDocuments(int userId); // 清空用户所有文档

    // 用户操作
    int registerUser(const QString &username, const QString &password, const QString &avatar = QString(), const QString &birthday = QString());
    int loginUser(const QString &username, const QString &password);
    QJsonObject getUser(int userId);
    bool updateUserAvatar(int userId, const QString &avatar);
    bool updateUserBirthday(int userId, const QString &birthday);

    // 提取结果操作
    bool insertExtractedData(int docId, const QJsonObject &data);
    QJsonObject getExtractedData(int docId);
    QJsonArray getAllExtractedData();
    bool deleteAllExtractedDataForUser(int userId);

    // 模板表格操作
    int insertTemplate(const QString &name, const QJsonArray &schema);
    QJsonArray getAllTemplates();
    bool insertFillRecord(int templateId, int docId, const QJsonObject &result);

    // 缓存操作
    QString getCachedResponse(const QString &docHash, const QString &queryHash);
    bool saveCachedResponse(const QString &docHash, const QString &queryHash, const QString &response);

private:
    DatabaseManager();
    ~DatabaseManager();
    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

    QSqlDatabase m_db;
    bool createTables();
};

#endif // DATABASE_MANAGER_H
