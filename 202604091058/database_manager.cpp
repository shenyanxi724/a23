#include "database_manager.h"
#include <QDebug>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QDateTime>

DatabaseManager& DatabaseManager::instance()
{
    static DatabaseManager instance;
    return instance;
}

DatabaseManager::DatabaseManager()
{
}

DatabaseManager::~DatabaseManager()
{
    close();
}

bool DatabaseManager::init(const QString &dbPath)
{
    m_db = QSqlDatabase::addDatabase("QSQLITE");
    m_db.setDatabaseName(dbPath);
    if (!m_db.open()) {
        qDebug() << "Failed to open database:" << m_db.lastError().text();
        return false;
    }
    return createTables();
}

void DatabaseManager::close()
{
    if (m_db.isOpen())
        m_db.close();
}

bool DatabaseManager::createTables()
{
    QSqlQuery query;
    
    // 创建用户表
    bool ok = query.exec(
        "CREATE TABLE IF NOT EXISTS users ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "username TEXT UNIQUE NOT NULL,"
        "password TEXT NOT NULL,"
        "avatar TEXT,"
        "birthday TEXT,"
        "create_time DATETIME DEFAULT CURRENT_TIMESTAMP)"
        );
    if (!ok) {
        qDebug() << "Failed to create users table:" << query.lastError().text();
        return false;
    }

    ok = query.exec(
        "CREATE TABLE IF NOT EXISTS documents ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "user_id INTEGER NOT NULL,"
        "file_path TEXT NOT NULL,"
        "doc_type TEXT,"
        "content TEXT,"
        "upload_time DATETIME DEFAULT CURRENT_TIMESTAMP,"
        "FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE)"
        );
    if (!ok) {
        qDebug() << "Failed to create documents table:" << query.lastError().text();
        return false;
    }

    ok = query.exec(
        "CREATE TABLE IF NOT EXISTS extracted_data ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "doc_id INTEGER NOT NULL,"
        "field_key TEXT NOT NULL,"
        "field_value TEXT,"
        "extract_time DATETIME DEFAULT CURRENT_TIMESTAMP,"
        "FOREIGN KEY(doc_id) REFERENCES documents(id) ON DELETE CASCADE)"
        );
    if (!ok) {
        qDebug() << "Failed to create extracted_data table:" << query.lastError().text();
        return false;
    }

    ok = query.exec(
        "CREATE TABLE IF NOT EXISTS templates ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "user_id INTEGER NOT NULL,"
        "name TEXT NOT NULL,"
        "schema TEXT NOT NULL,"
        "create_time DATETIME DEFAULT CURRENT_TIMESTAMP,"
        "FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE)"
        );
    if (!ok) {
        qDebug() << "Failed to create templates table:" << query.lastError().text();
        return false;
    }

    ok = query.exec(
        "CREATE TABLE IF NOT EXISTS fill_records ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "template_id INTEGER NOT NULL,"
        "doc_id INTEGER NOT NULL,"
        "result TEXT,"
        "fill_time DATETIME DEFAULT CURRENT_TIMESTAMP,"
        "FOREIGN KEY(template_id) REFERENCES templates(id),"
        "FOREIGN KEY(doc_id) REFERENCES documents(id))"
        );
    if (!ok) {
        qDebug() << "Failed to create fill_records table:" << query.lastError().text();
        return false;
    }

    QSqlQuery cacheQuery;
    ok = cacheQuery.exec(
        "CREATE TABLE IF NOT EXISTS api_cache ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "doc_hash TEXT NOT NULL,"
        "query_hash TEXT NOT NULL,"
        "response TEXT NOT NULL,"
        "create_time DATETIME DEFAULT CURRENT_TIMESTAMP)"
        );
    if (!ok) {
        qDebug() << "Failed to create api_cache table:" << cacheQuery.lastError().text();
        return false;
    }
    cacheQuery.exec("CREATE INDEX IF NOT EXISTS idx_cache ON api_cache(doc_hash, query_hash)");

    return true;
}

int DatabaseManager::insertDocument(int userId, const QString &filePath, const QString &docType, const QString &content)
{
    QSqlQuery query;
    query.prepare("INSERT INTO documents (user_id, file_path, doc_type, content, upload_time) "
                  "VALUES (?, ?, ?, ?, datetime('now'))");
    query.addBindValue(userId);
    query.addBindValue(filePath);
    query.addBindValue(docType);
    query.addBindValue(content);
    if (!query.exec()) {
        qDebug() << "Failed to insert document:" << query.lastError().text();
        return -1;
    }
    return query.lastInsertId().toInt();
}

// 用户相关操作
int DatabaseManager::registerUser(const QString &username, const QString &password, const QString &avatar, const QString &birthday)
{
    QSqlQuery query;
    query.prepare("INSERT INTO users (username, password, avatar, birthday) VALUES (?, ?, ?, ?)");
    query.addBindValue(username);
    query.addBindValue(password); // 注意：实际应用中应该对密码进行加密
    query.addBindValue(avatar);
    query.addBindValue(birthday);
    if (!query.exec()) {
        qDebug() << "Failed to register user:" << query.lastError().text();
        return -1;
    }
    return query.lastInsertId().toInt();
}

int DatabaseManager::loginUser(const QString &username, const QString &password)
{
    QSqlQuery query;
    query.prepare("SELECT id FROM users WHERE username = ? AND password = ?");
    query.addBindValue(username);
    query.addBindValue(password); // 注意：实际应用中应该对密码进行加密
    if (query.exec() && query.next()) {
        return query.value(0).toInt();
    }
    return -1;
}

QJsonObject DatabaseManager::getUser(int userId)
{
    QSqlQuery query;
    query.prepare("SELECT id, username, avatar, birthday FROM users WHERE id = ?");
    query.addBindValue(userId);
    if (query.exec() && query.next()) {
        QJsonObject obj;
        obj["id"] = query.value("id").toInt();
        obj["username"] = query.value("username").toString();
        obj["avatar"] = query.value("avatar").toString();
        obj["birthday"] = query.value("birthday").toString();
        return obj;
    }
    return QJsonObject();
}

bool DatabaseManager::updateUserAvatar(int userId, const QString &avatar)
{
    QSqlQuery query;
    query.prepare("UPDATE users SET avatar = ? WHERE id = ?");
    query.addBindValue(avatar);
    query.addBindValue(userId);
    return query.exec();
}

bool DatabaseManager::updateUserBirthday(int userId, const QString &birthday)
{
    QSqlQuery query;
    query.prepare("UPDATE users SET birthday = ? WHERE id = ?");
    query.addBindValue(birthday);
    query.addBindValue(userId);
    return query.exec();
}

bool DatabaseManager::updateDocumentType(int docId, const QString &docType)
{
    QSqlQuery query;
    query.prepare("UPDATE documents SET doc_type = ? WHERE id = ?");
    query.addBindValue(docType);
    query.addBindValue(docId);
    return query.exec();
}

QJsonObject DatabaseManager::getDocument(int docId)
{
    QSqlQuery query;
    query.prepare("SELECT id, file_path, doc_type, content, upload_time FROM documents WHERE id = ?");
    query.addBindValue(docId);
    if (!query.exec() || !query.next())
        return QJsonObject();

    QJsonObject obj;
    obj["id"] = query.value("id").toInt();
    obj["file_path"] = query.value("file_path").toString();
    obj["doc_type"] = query.value("doc_type").toString();
    obj["content"] = query.value("content").toString();
    obj["upload_time"] = query.value("upload_time").toString();
    return obj;
}

QJsonArray DatabaseManager::getAllDocuments(int userId)
{
    QSqlQuery query;
    query.prepare("SELECT id, file_path, doc_type, upload_time FROM documents WHERE user_id = ? ORDER BY upload_time DESC");
    query.addBindValue(userId);
    QJsonArray arr;
    if (query.exec()) {
        while (query.next()) {
            QJsonObject obj;
            obj["id"] = query.value("id").toInt();
            obj["file_path"] = query.value("file_path").toString();
            obj["doc_type"] = query.value("doc_type").toString();
            obj["upload_time"] = query.value("upload_time").toString();
            arr.append(obj);
        }
    }
    return arr;
}

// 新增：根据文件路径获取缓存的文档内容
QString DatabaseManager::getDocumentContentByPath(int userId, const QString &filePath)
{
    QSqlQuery query;
    query.prepare("SELECT content FROM documents WHERE user_id = ? AND file_path = ? ORDER BY upload_time DESC LIMIT 1");
    query.addBindValue(userId);
    query.addBindValue(filePath);
    if (query.exec() && query.next()) {
        return query.value(0).toString();
    }
    return QString();
}

// 优化：使用事务批量插入
bool DatabaseManager::insertExtractedData(int docId, const QJsonObject &data)
{
    // 先删除该文档之前的提取记录
    QSqlQuery delQuery;
    delQuery.prepare("DELETE FROM extracted_data WHERE doc_id = ?");
    delQuery.addBindValue(docId);
    if (!delQuery.exec()) {
        qDebug() << "Failed to delete old extracted data:" << delQuery.lastError().text();
        return false;
    }

    // 开始事务，批量插入
    if (!m_db.transaction()) {
        qDebug() << "Failed to start transaction:" << m_db.lastError().text();
        return false;
    }

    QSqlQuery query;
    query.prepare("INSERT INTO extracted_data (doc_id, field_key, field_value) VALUES (?, ?, ?)");
    for (auto it = data.begin(); it != data.end(); ++it) {
        query.addBindValue(docId);
        query.addBindValue(it.key());
        query.addBindValue(it.value().toString());
        if (!query.exec()) {
            qDebug() << "Failed to insert extracted data:" << query.lastError().text();
            m_db.rollback();
            return false;
        }
    }

    if (!m_db.commit()) {
        qDebug() << "Failed to commit transaction:" << m_db.lastError().text();
        return false;
    }
    return true;
}

QJsonObject DatabaseManager::getExtractedData(int docId)
{
    QSqlQuery query;
    query.prepare("SELECT field_key, field_value FROM extracted_data WHERE doc_id = ?");
    query.addBindValue(docId);
    QJsonObject result;
    while (query.exec() && query.next()) {
        result[query.value("field_key").toString()] = query.value("field_value").toString();
    }
    return result;
}

QJsonArray DatabaseManager::getAllExtractedData()
{
    QSqlQuery query(
        "SELECT d.id AS doc_id, d.file_path, d.doc_type, e.field_key, e.field_value, e.extract_time "
        "FROM extracted_data e JOIN documents d ON e.doc_id = d.id "
        "ORDER BY e.extract_time DESC"
        );
    QJsonArray arr;
    while (query.next()) {
        QJsonObject obj;
        obj["doc_id"] = query.value("doc_id").toInt();
        obj["file_path"] = query.value("file_path").toString();
        obj["doc_type"] = query.value("doc_type").toString();
        obj["field_key"] = query.value("field_key").toString();
        obj["field_value"] = query.value("field_value").toString();
        obj["extract_time"] = query.value("extract_time").toString();
        arr.append(obj);
    }
    return arr;
}

bool DatabaseManager::deleteAllExtractedDataForUser(int userId)
{
    QSqlQuery query;
    query.prepare("DELETE FROM extracted_data WHERE doc_id IN (SELECT id FROM documents WHERE user_id = ?)");
    query.addBindValue(userId);
    if (!query.exec()) {
        qDebug() << "Failed to delete extracted_data for user:" << query.lastError().text();
        return false;
    }
    return true;
}

int DatabaseManager::insertTemplate(const QString &name, const QJsonArray &schema)
{
    QSqlQuery query;
    query.prepare("INSERT INTO templates (name, schema) VALUES (?, ?)");
    query.addBindValue(name);
    query.addBindValue(QString::fromUtf8(QJsonDocument(schema).toJson(QJsonDocument::Compact)));
    if (!query.exec()) {
        qDebug() << "Failed to insert template:" << query.lastError().text();
        return -1;
    }
    return query.lastInsertId().toInt();
}

QJsonArray DatabaseManager::getAllTemplates()
{
    QSqlQuery query("SELECT id, name, schema FROM templates ORDER BY create_time DESC");
    QJsonArray arr;
    while (query.next()) {
        QJsonObject obj;
        obj["id"] = query.value("id").toInt();
        obj["name"] = query.value("name").toString();
        obj["schema"] = QJsonDocument::fromJson(query.value("schema").toByteArray()).array();
        arr.append(obj);
    }
    return arr;
}

bool DatabaseManager::insertFillRecord(int templateId, int docId, const QJsonObject &result)
{
    QSqlQuery query;
    query.prepare("INSERT INTO fill_records (template_id, doc_id, result) VALUES (?, ?, ?)");
    query.addBindValue(templateId);
    query.addBindValue(docId);
    query.addBindValue(QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact)));
    return query.exec();
}

QString DatabaseManager::getCachedResponse(const QString &docHash, const QString &queryHash)
{
    QSqlQuery query;
    query.prepare("SELECT response FROM api_cache WHERE doc_hash = ? AND query_hash = ? "
                  "ORDER BY create_time DESC LIMIT 1");
    query.addBindValue(docHash);
    query.addBindValue(queryHash);
    if (query.exec() && query.next()) {
        return query.value(0).toString();
    }
    return QString();
}

bool DatabaseManager::saveCachedResponse(const QString &docHash, const QString &queryHash, const QString &response)
{
    QSqlQuery query;
    query.prepare("INSERT INTO api_cache (doc_hash, query_hash, response) VALUES (?, ?, ?)");
    query.addBindValue(docHash);
    query.addBindValue(queryHash);
    query.addBindValue(response);
    return query.exec();
}

bool DatabaseManager::deleteDocument(int docId)
{
    QSqlQuery query;
    query.prepare("DELETE FROM documents WHERE id = ?");
    query.addBindValue(docId);
    if (!query.exec()) {
        qDebug() << "Failed to delete document:" << query.lastError().text();
        return false;
    }
    return true;
}

bool DatabaseManager::deleteAllDocuments(int userId)
{
    QSqlQuery query;
    query.prepare("DELETE FROM documents WHERE user_id = ?");
    query.addBindValue(userId);
    if (!query.exec()) {
        qDebug() << "Failed to delete all documents:" << query.lastError().text();
        return false;
    }
    return true;
}
