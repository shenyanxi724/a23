#include "document_operator.h"
#include <QProcess>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QCoreApplication>

QString DocumentOperator::executeCommand(const QString &docPath, const QString &command)
{
    // 方案：调用外部Python脚本处理文档操作
    // 假设有一个python脚本 doc_operator.py 接收参数：文档路径，操作JSON
    // 返回结果JSON
    QProcess process;
    QString scriptPath = QCoreApplication::applicationDirPath() + "/doc_operator.py";
    if (!QFile::exists(scriptPath)) {
        return "错误：未找到 doc_operator.py 脚本";
    }

    QJsonObject cmdObj;
    cmdObj["command"] = command; // 原始指令
    // 需要进一步解析为结构化操作，但这里简化，让Python脚本解析

    QStringList args;
    args << scriptPath << docPath << QJsonDocument(cmdObj).toJson(QJsonDocument::Compact);
    process.start("python", args);
    if (!process.waitForFinished(30000)) { // 30秒超时
        process.kill();
        return "操作超时";
    }

    QString output = process.readAllStandardOutput();
    QJsonDocument doc = QJsonDocument::fromJson(output.toUtf8());
    if (doc.isObject()) {
        QJsonObject obj = doc.object();
        if (obj.contains("success") && obj["success"].toBool()) {
            return obj.value("message").toString("操作成功");
        } else {
            return "操作失败: " + obj.value("error").toString("未知错误");
        }
    } else {
        return "操作失败：脚本返回无效格式";
    }
}

// 示例实现（实际可调用Python）
bool DocumentOperator::deleteParagraph(const QString &docPath, int paragraphIndex)
{
    // 此处调用Python脚本...
    return true;
}
