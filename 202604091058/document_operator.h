#ifndef DOCUMENT_OPERATOR_H
#define DOCUMENT_OPERATOR_H

#include <QString>
#include <QJsonObject>

// 此类用于执行文档操作（删除段落、修改格式等）
class DocumentOperator
{
public:
    // 解析自然语言指令并执行，返回执行结果描述
    static QString executeCommand(const QString &docPath, const QString &command);

private:
    // 具体操作实现（基于python-docx或QAxObject）
    static bool deleteParagraph(const QString &docPath, int paragraphIndex);
    static bool setFormat(const QString &docPath, const QString &searchText, const QJsonObject &format);
    // ... 可根据需要扩展
};

#endif // DOCUMENT_OPERATOR_H
