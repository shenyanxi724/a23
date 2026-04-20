#ifndef PARALLEL_PROCESSOR_H
#define PARALLEL_PROCESSOR_H

#include <QObject>
#include <QThreadPool>
#include <QRunnable>
#include <QStringList>
#include <QMap>
#include <QJsonObject>
#include <QFuture>
#include <QtConcurrent>

class DocumentProcessor : public QObject
{
    Q_OBJECT
public:
    explicit DocumentProcessor(QObject *parent = nullptr);
    
    // 并行处理多个文档
    void processDocuments(const QStringList &docPaths);
    
    // 设置最大线程数
    void setMaxThreads(int maxThreads);
    
    // 停止所有处理
    void stopProcessing();
    
signals:
    // 单个文档处理完成
    void documentProcessed(const QString &docPath, const QJsonObject &result);
    // 所有文档处理完成
    void allDocumentsProcessed();
    // 处理进度
    void progressChanged(int processed, int total);
    
private slots:
    // 处理文档完成
    void onDocumentProcessed(const QString &docPath, const QJsonObject &result);
    
private:
    friend class DocumentProcessTask;

    QThreadPool *m_threadPool;
    int m_maxThreads;
    int m_processedCount;
    int m_totalCount;
    
    // 处理单个文档（由 DocumentProcessTask 在工作线程调用）
    QJsonObject processDocument(const QString &docPath);
    
    // 智能截断策略
    QString applySmartTruncation(const QString &content, const QString &docType);
};

class DocumentProcessTask : public QRunnable
{
public:
    DocumentProcessTask(const QString &docPath, DocumentProcessor *processor);
    
    void run() override;
    
private:
    QString m_docPath;
    DocumentProcessor *m_processor;
};

#endif // PARALLEL_PROCESSOR_H
