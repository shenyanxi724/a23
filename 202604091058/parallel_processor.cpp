#include "parallel_processor.h"
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QDebug>
#include <QRegularExpression>
#include <QThread>

DocumentProcessor::DocumentProcessor(QObject *parent) : QObject(parent)
{
    m_threadPool = new QThreadPool(this);
    m_maxThreads = QThread::idealThreadCount();
    m_threadPool->setMaxThreadCount(m_maxThreads);
    m_processedCount = 0;
    m_totalCount = 0;
}

void DocumentProcessor::setMaxThreads(int maxThreads)
{
    m_maxThreads = maxThreads;
    m_threadPool->setMaxThreadCount(m_maxThreads);
}

void DocumentProcessor::processDocuments(const QStringList &docPaths)
{
    m_processedCount = 0;
    m_totalCount = docPaths.size();
    
    for (const QString &docPath : docPaths) {
        DocumentProcessTask *task = new DocumentProcessTask(docPath, this);
        m_threadPool->start(task);
    }
}

void DocumentProcessor::stopProcessing()
{
    m_threadPool->clear();
}

void DocumentProcessor::onDocumentProcessed(const QString &docPath, const QJsonObject &result)
{
    emit documentProcessed(docPath, result);
    
    m_processedCount++;
    emit progressChanged(m_processedCount, m_totalCount);
    
    if (m_processedCount >= m_totalCount) {
        emit allDocumentsProcessed();
    }
}

QJsonObject DocumentProcessor::processDocument(const QString &docPath)
{
    QJsonObject result;
    QFileInfo info(docPath);
    QString suffix = info.suffix().toLower();
    
    try {
        if (suffix == "txt") {
            // 处理文本文件
            QFile file(docPath);
            if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                QTextStream in(&file);
                QString content = in.readAll();
                file.close();
                
                // 应用智能截断策略
                QString truncatedContent = applySmartTruncation(content, "txt");
                
                // 提取关键信息（这里简化处理）
                result["content"] = truncatedContent;
                result["status"] = "success";
            } else {
                result["status"] = "error";
                result["error"] = QString::fromUtf8("\xe6\x97\xa0\xe6\xb3\x95\xe6\x89\x93\xe5\xbc\x80\xe6\x96\x87\xe4\xbb\xb6");
            }
        } else if (suffix == "md") {
            // 处理Markdown文件
            QFile file(docPath);
            if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                QTextStream in(&file);
                QString content = in.readAll();
                file.close();
                
                // 应用智能截断策略
                QString truncatedContent = applySmartTruncation(content, "md");
                
                result["content"] = truncatedContent;
                result["status"] = "success";
            } else {
                result["status"] = "error";
                result["error"] = QString::fromUtf8("\xe6\x97\xa0\xe6\xb3\x95\xe6\x89\x93\xe5\xbc\x80\xe6\x96\x87\xe4\xbb\xb6");
            }
        } else if (suffix == "docx" || suffix == "xlsx") {
            // 处理Office文件（这里简化处理，实际应调用专门的解析库）
            result["status"] = "success";
            result["content"] = QString::fromUtf8(
                "Office\xe6\x96\x87\xe4\xbb\xb6\xe5\x86\x85\xe5\xae\xb9\xef\xbc\x88\xe7\xae\x80\xe5\x8c\x96\xe5\xa4\x84\xe7\x90\x86\xef\xbc\x89");
        } else {
            result["status"] = "error";
            result["error"] = QString::fromUtf8(
                "\xe4\xb8\x8d\xe6\x94\xaf\xe6\x8c\x81\xe7\x9a\x84\xe6\x96\x87\xe4\xbb\xb6\xe6\xa0\xbc\xe5\xbc\x8f");
        }
    } catch (const std::exception &e) {
        result["status"] = "error";
        result["error"] = QString::fromUtf8("\xe5\xa4\x84\xe7\x90\x86\xe6\x96\x87\xe4\xbb\xb6\xe6\x97\xb6\xe5\x87\xba\xe9\x94\x99: %1").arg(e.what());
    }
    
    return result;
}

QString DocumentProcessor::applySmartTruncation(const QString &content, const QString &docType)
{
    if (content.length() <= 3000) {
        return content;
    }

    if (docType == "txt" || docType == "md") {
        QRegularExpression contractRegex(
            QString::fromUtf8("\xe5\x90\x88\xe5\x90\x8c|\xe5\x8d\x8f\xe8\xae\xae|\xe6\x9d\xa1\xe6\xac\xbe|\xe7\x94\xb3\xe8\xaf\xb7\xe4\xba\xba|\e4\xb8\x89\xe6\x96\xb9"),
            QRegularExpression::CaseInsensitiveOption);
        if (contractRegex.match(content).hasMatch()) {
            int headLength = qMin(1500, content.length() / 4);
            int tailLength = qMin(1500, content.length() / 4);
            QString head = content.left(headLength);
            QString tail = content.right(tailLength);
            const QString truncSep = QString::fromUtf8("\n... [\xe5\x90\x88\xe5\x90\x8c\xe4\xb8\xad\xe9\x97\xb4\xe5\x86\x85\xe5\xae\xb9\xe5\xb7\xb2\xe6\x88\xaa\xe6\x96\xad] ...\n");
            return head + truncSep + tail;
        }

        QRegularExpression reportRegex(
            QString::fromUtf8("\xe6\x8a\xa5\xe5\x91\x8a|\xe6\x80\xbb\xe7\xbb\x93|\xe6\x91\x98\xe8\xa6\x81|\xe7\x9c\x81\xe5\x8c\xba"),
            QRegularExpression::CaseInsensitiveOption);
        QRegularExpressionMatch reportMatch = reportRegex.match(content);
        if (reportMatch.hasMatch()) {
            int summaryPos = reportMatch.capturedStart();
            int endPos = content.indexOf("\n\n", summaryPos + 500);
            if (endPos == -1 || endPos > summaryPos + 4000) {
                endPos = qMin(summaryPos + 4000, content.length());
            }
            QString summarySection = content.mid(summaryPos, endPos - summaryPos);
            if (content.length() > 6000) {
                QString remaining = content.left(1000) + QString::fromUtf8("\n... [\xe5\x86\x85\xe5\xae\xb9\xe5\xb7\xb2\xe6\x88\xaa\xe6\x96\xad] ...\n")
                    + content.right(1000);
                return summarySection + QString::fromUtf8("\n--- [\xe5\xa4\x96\xe9\x83\xa8\xe5\x86\x85\xe5\xae\xb9\xe5\xb7\xb2\xe6\x88\xaa\xe6\x96\xad] ---") + remaining;
            }
            return summarySection;
        }

        QRegularExpression tableRegex(
            QString::fromUtf8("\xe8\xa1\xa8\xe6\xa0\xbc|\xe6\x95\xb0\xe6\x8d\xae|\xe7\xbb\x9f\xe8\xae\xa1|\xe5\x90\x8d\xe5\x8d\x95"),
            QRegularExpression::CaseInsensitiveOption);
        if (tableRegex.match(content).hasMatch()) {
            int headLength = qMin(2000, content.length() / 3);
            return content.left(headLength)
                + QString::fromUtf8("\n... [\xe8\xa1\xa8\xe6\xa0\xbc\xe6\x95\xb0\xe6\x8d\xae\xe5\x86\x85\xe5\xae\xb9\xe5\xb7\xb2\xe6\x88\xaa\xe6\x96\xad] ...");
        }

        QRegularExpression listRegex(
            QString::fromUtf8("^\\d+\\.|^\\-|^\\*"), QRegularExpression::MultilineOption);
        if (listRegex.match(content).hasMatch() && content.count(QLatin1String("\n")) > 20) {
            int firstNL = content.indexOf(QLatin1String("\n"));
            int secondNL = content.indexOf(QLatin1String("\n"), firstNL + 1);
            int thirdNL = content.indexOf(QLatin1String("\n"), secondNL + 1);
            if (thirdNL > 0 && thirdNL < 500) {
                return content.left(3000)
                    + QString::fromUtf8("\n... [\xe5\x88\x97\xe8\xa1\xa8\xe9\xa1\xb9\xe5\x86\x85\xe5\xae\xb9\xe5\xb7\xb2\xe6\x88\xaa\xe6\x96\xad] ...");
            }
        }

        int optimalLength = 2500;
        int lastParaEnd = content.lastIndexOf(QLatin1String("\n\n"), optimalLength);
        if (lastParaEnd > optimalLength / 2) {
            return content.left(lastParaEnd)
                + QString::fromUtf8("\n... [\xe5\x86\x85\xe5\xae\xb9\xe5\xb7\xb2\xe6\x88\xaa\xe6\x96\xad] ...");
        }
        return content.left(optimalLength)
            + QString::fromUtf8("\n... [\xe5\x86\x85\xe5\xae\xb9\xe5\xb7\xb2\xe6\x88\xaa\xe6\x96\xad] ...");
    }

    return content.length() > 3000 ? content.left(3000)
        + QString::fromUtf8("\n... [\xe5\x86\x85\xe5\xae\xb9\xe5\xb7\xb2\xe6\x88\xaa\xe6\x96\xad] ...") : content;
}

DocumentProcessTask::DocumentProcessTask(const QString &docPath, DocumentProcessor *processor)
    : m_docPath(docPath), m_processor(processor)
{}

void DocumentProcessTask::run()
{
    QJsonObject result = m_processor->processDocument(m_docPath);
    QMetaObject::invokeMethod(m_processor, "onDocumentProcessed",
                              Qt::QueuedConnection,
                              Q_ARG(QString, m_docPath),
                              Q_ARG(QJsonObject, result));
}
