#ifndef WORD_EDITOR_H
#define WORD_EDITOR_H

#include <QObject>
#include <QString>
#include <QJsonObject>

class WordEditor : public QObject
{
    Q_OBJECT
public:
    explicit WordEditor(QObject *parent = nullptr);
    
    // 打开Word文档
    bool openDocument(const QString &docPath);
    
    // 保存文档
    bool saveDocument(const QString &docPath = QString());
    
    // 关闭文档
    void closeDocument();
    
    // 文本操作
    bool deleteText(int start, int end);
    bool insertText(int position, const QString &text);
    bool replaceText(int start, int end, const QString &text);
    
    // 格式操作
    bool setBold(int start, int end, bool bold);
    bool setItalic(int start, int end, bool italic);
    bool setFontColor(int start, int end, const QString &color);
    bool setAlignment(int start, int end, const QString &alignment);
    
    // 排版操作
    bool addHeading(int position, const QString &text, int level);
    bool createList(int start, int end, bool ordered);
    bool insertTable(int position, int rows, int columns);
    bool insertPageBreak(int position);
    
    // 导出功能
    bool exportToPdf(const QString &pdfPath);
    
    // 检查文档是否打开
    bool isDocumentOpen() const;
    
    // 获取文档内容
    QString getDocumentContent();
    
signals:
    // 操作完成信号
    void operationCompleted(bool success, const QString &message);
    
private:
    // 文档指针
    void *m_document;
    bool m_documentOpen;
    QString m_currentDocPath;
    
    // 初始化COM
    bool initializeCom();
    
    // 清理COM
    void cleanupCom();
};

#endif // WORD_EDITOR_H
