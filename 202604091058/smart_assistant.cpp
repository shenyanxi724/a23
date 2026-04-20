#include "smart_assistant.h"
#include <QRegularExpression>
#include <QJsonDocument>
#include <QDateTime>
#include <QDebug>

SmartAssistant* SmartAssistant::m_instance = nullptr;

SmartAssistant::SmartAssistant(QObject *parent) : QObject(parent)
{
    initDocTypeSuggestions();
}

SmartAssistant::~SmartAssistant()
{
}

SmartAssistant* SmartAssistant::instance()
{
    if (!m_instance) {
        m_instance = new SmartAssistant();
    }
    return m_instance;
}

void SmartAssistant::initDocTypeSuggestions()
{
    // 初始化文档类型与建议的映射
    m_docTypeSuggestions["contract"] = {
        "提取甲方信息",
        "提取乙方信息",
        "提取合同金额",
        "提取签署日期",
        "提取违约责任"
    };
    
    m_docTypeSuggestions["resume"] = {
        "提取姓名",
        "提取联系方式",
        "提取教育背景",
        "提取工作经历",
        "提取技能证书"
    };
    
    m_docTypeSuggestions["report"] = {
        "提取报告摘要",
        "提取关键结论",
        "提取数据图表",
        "提取建议措施",
        "提取执行计划"
    };
    
    m_docTypeSuggestions["financial"] = {
        "提取资产总额",
        "提取负债总额",
        "提取净利润",
        "提取现金流",
        "提取财务比率"
    };
}

QString SmartAssistant::identifyDocumentType(const QString &content)
{
    // 合同文档
    QRegularExpression contractRegex("合同|协议|条款|甲方|乙方|违约责任", QRegularExpression::CaseInsensitiveOption);
    if (contractRegex.match(content).hasMatch()) {
        return "contract";
    }
    
    // 简历文档
    QRegularExpression resumeRegex("简历|个人简历|求职|工作经历|教育背景", QRegularExpression::CaseInsensitiveOption);
    if (resumeRegex.match(content).hasMatch()) {
        return "resume";
    }
    
    // 报告文档
    QRegularExpression reportRegex("报告|总结|摘要|分析|结论", QRegularExpression::CaseInsensitiveOption);
    if (reportRegex.match(content).hasMatch()) {
        return "report";
    }
    
    // 财报文档
    QRegularExpression financialRegex("财务报表|资产负债表|利润表|现金流量表", QRegularExpression::CaseInsensitiveOption);
    if (financialRegex.match(content).hasMatch()) {
        return "financial";
    }
    
    // 其他文档
    return "other";
}

QJsonObject SmartAssistant::generateSuggestions(const QString &docType, const QString &content)
{
    QJsonObject suggestions;
    
    if (m_docTypeSuggestions.contains(docType)) {
        suggestions["docType"] = docType;
        suggestions["suggestions"] = QJsonArray::fromStringList(m_docTypeSuggestions[docType]);
    } else {
        suggestions["docType"] = "other";
        suggestions["suggestions"] = QJsonArray();
    }
    
    emit suggestionsGenerated(suggestions);
    return suggestions;
}

QJsonObject SmartAssistant::generateBatchSummary(const QJsonArray &batchResults)
{
    QJsonObject summary;
    int total = batchResults.size();
    int success = 0;
    int failed = 0;
    QJsonArray successDocs;
    QJsonArray failedDocs;
    
    for (const QJsonValue &result : batchResults) {
        QJsonObject obj = result.toObject();
        if (obj.contains("status") && obj["status"].toString() == "success") {
            success++;
            successDocs.append(obj["document"].toString());
        } else {
            failed++;
            failedDocs.append(obj["document"].toString());
        }
    }
    
    summary["total"] = total;
    summary["success"] = success;
    summary["failed"] = failed;
    summary["successDocuments"] = successDocs;
    summary["failedDocuments"] = failedDocs;
    
    emit batchSummaryGenerated(summary);
    return summary;
}

void SmartAssistant::addCommandToHistory(const QString &command)
{
    QJsonObject commandObj;
    commandObj["command"] = command;
    commandObj["timestamp"] = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    
    m_commandHistory.prepend(commandObj);
    
    // 保持历史记录不超过100条
    if (m_commandHistory.size() > 100) {
        m_commandHistory.removeLast();
    }
}

QJsonArray SmartAssistant::getCommandHistory()
{
    return m_commandHistory;
}

QJsonObject SmartAssistant::executeCompoundCommand(const QString &command, const QString &docPath)
{
    QJsonObject result;
    QJsonArray commands = parseCompoundCommand(command);
    
    QJsonArray executionResults;
    bool allSuccess = true;
    
    for (const QJsonValue &cmd : commands) {
        QJsonObject cmdObj = cmd.toObject();
        QString action = cmdObj["action"].toString();
        QJsonObject params = cmdObj["params"].toObject();
        
        // 这里应该根据具体的action执行相应的操作
        // 简化处理，仅返回执行结果
        QJsonObject execResult;
        execResult["action"] = action;
        execResult["params"] = params;
        execResult["status"] = "success";
        execResult["message"] = QString("执行 %1 成功").arg(action);
        
        executionResults.append(execResult);
    }
    
    result["commands"] = commands;
    result["executionResults"] = executionResults;
    result["status"] = allSuccess ? "success" : "failed";
    
    // 添加到历史记录
    addCommandToHistory(command);
    
    emit commandExecuted(result);
    return result;
}

QJsonArray SmartAssistant::parseCompoundCommand(const QString &command)
{
    QJsonArray commands;
    
    // 简单的指令解析
    // 实际应用中应该使用更复杂的解析逻辑
    QStringList parts = command.split("，然后", Qt::SkipEmptyParts);
    
    for (const QString &part : parts) {
        QString trimmedPart = part.trimmed();
        
        if (trimmedPart.startsWith("删除")) {
            QJsonObject cmd;
            cmd["action"] = "delete";
            QJsonObject params;
            // 提取删除的内容
            params["content"] = trimmedPart.mid(2);
            cmd["params"] = params;
            commands.append(cmd);
        } else if (trimmedPart.startsWith("加粗")) {
            QJsonObject cmd;
            cmd["action"] = "bold";
            QJsonObject params;
            // 提取加粗的内容
            params["content"] = trimmedPart.mid(2);
            cmd["params"] = params;
            commands.append(cmd);
        } else if (trimmedPart.startsWith("提取")) {
            QJsonObject cmd;
            cmd["action"] = "extract";
            QJsonObject params;
            // 提取要提取的内容
            params["content"] = trimmedPart.mid(2);
            cmd["params"] = params;
            commands.append(cmd);
        }
    }
    
    return commands;
}
