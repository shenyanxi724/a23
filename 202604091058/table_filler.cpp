#include "table_filler.h"
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QJsonDocument>
#include <QJsonArray>
#include <QMap>
#include <QDir>
#include <QDebug>
#include <QRegularExpression>
#include "QXlsx/xlsxdocument.h"
#include "QXlsx/xlsxworkbook.h"
#include "QXlsx/xlsxworksheet.h"
#include "semantic_matcher.h"
#include "confidence_verifier.h"
#include "cross_validator.h"

QString TableFiller::fill(const QString &templatePath, const QJsonObject &data, double &accuracy)
{
    accuracy = 0.0;
    QFileInfo info(templatePath);
    QString suffix = info.suffix().toLower();

    if (suffix == "xlsx") {
        QXlsx::Document xlsx(templatePath);
        if (!xlsx.load()) {
            qWarning() << "Failed to load XLSX file:" << templatePath;
            return QString();
        }

        auto workbook = xlsx.workbook();
        if (!workbook) {
            qWarning() << "No workbook found in XLSX file";
            return QString();
        }

        auto abstractSheet = workbook->sheet(0);
        if (!abstractSheet) {
            qWarning() << "No worksheet found in XLSX file";
            return QString();
        }

        auto sheet = dynamic_cast<QXlsx::Worksheet*>(abstractSheet);
        if (!sheet) {
            qWarning() << "Sheet is not a Worksheet (maybe a Chartsheet)";
            return QString();
        }

        if (!sheet->dimension().isValid()) {
            qWarning() << "Worksheet has no dimension (empty)";
            return QString();
        }

        int colCount = sheet->dimension().columnCount();
        QMap<int, QString> headerMap;
        for (int col = 1; col <= colCount; ++col) {
            auto cell = sheet->cellAt(1, col);
            if (cell) {
                QString header = cell->value().toString();
                if (!header.isEmpty()) {
                    headerMap[col] = header;
                }
            }
        }

        int row = 2;
        int matchedFields = 0;
        int totalFields = data.size();

        SemanticMatcher matcher;
        QMap<QString, QString> lowConfidenceMatches; // 低置信度匹配

        for (auto it = data.begin(); it != data.end(); ++it) {
            QString key = it.key();
            QString value = it.value().toString();
            bool matched = false;
            
            // 尝试精确匹配
            for (auto colIt = headerMap.begin(); colIt != headerMap.end(); ++colIt) {
                if (colIt.value().compare(key, Qt::CaseInsensitive) == 0) {
                    sheet->write(row, colIt.key(), value);
                    matched = true;
                    matchedFields++;
                    break;
                }
            }
            
            // 如果精确匹配失败，尝试语义匹配
            if (!matched) {
                double bestScore = 0.0;
                int bestCol = -1;
                
                for (auto colIt = headerMap.begin(); colIt != headerMap.end(); ++colIt) {
                    double score = matcher.calculateSimilarity(colIt.value(), key);
                    if (score > bestScore) {
                        bestScore = score;
                        bestCol = colIt.key();
                    }
                }
                
                if (bestCol != -1) {
                    if (bestScore >= 0.7) {
                        // 高置信度匹配
                        sheet->write(row, bestCol, value);
                        matchedFields++;
                    } else if (bestScore >= 0.4) {
                        // 低置信度匹配，记录下来
                        lowConfidenceMatches[headerMap[bestCol]] = key;
                    }
                }
            }
        }

        // 这里可以集成大模型二次确认逻辑
        // 例如：
        // if (!lowConfidenceMatches.isEmpty()) {
        //     ConfidenceVerifier verifier;
        //     verifier.setApiClient(apiClient);
        //     verifier.verifyLowConfidenceMatches(lowConfidenceMatches, data);
        //     // 处理验证结果...
        // }

        // 计算准确率
        if (totalFields > 0) {
            accuracy = static_cast<double>(matchedFields) / totalFields;
        } else {
            accuracy = 1.0;
        }

        QString outPath = templatePath + ".filled.xlsx";
        if (!xlsx.saveAs(outPath)) {
            qWarning() << "Failed to save filled XLSX file:" << outPath;
            return QString();
        }

        return outPath;
    }
    else if (suffix == "csv") {
        // CSV 处理（可保留原有逻辑，这里简化）
        // 实际项目中可扩展
        return QString();
    }

    return QString();
}

// 新增：根据模板和数据数组生成表格（数据为多行）
QString TableFiller::generateTableFromTemplate(const QString &templatePath,
                                               const QJsonArray &data,
                                               double &accuracy)
{
    accuracy = 0.0;
    QFileInfo info(templatePath);
    QString suffix = info.suffix().toLower();

    if (suffix == "xlsx") {
        QXlsx::Document xlsx(templatePath);
        if (!xlsx.load()) {
            qWarning() << "Failed to load XLSX file:" << templatePath;
            return QString();
        }

        auto workbook = xlsx.workbook();
        if (!workbook) return QString();

        auto abstractSheet = workbook->sheet(0);
        if (!abstractSheet) return QString();

        auto sheet = dynamic_cast<QXlsx::Worksheet*>(abstractSheet);
        if (!sheet) return QString();

        // 获取表头（第一行）
        int colCount = sheet->dimension().columnCount();
        QStringList headers;
        for (int col = 1; col <= colCount; ++col) {
            auto cell = sheet->cellAt(1, col);
            if (cell) {
                headers << cell->value().toString();
            } else {
                headers << "";
            }
        }

        SemanticMatcher matcher;

        // 从第二行开始填充数据
        int row = 2;
        int totalCells = 0;
        int matchedCells = 0;

        for (const QJsonValue &item : data) {
            QJsonObject obj = item.toObject();
            for (int col = 0; col < headers.size(); ++col) {
                QString header = headers[col];
                if (!header.isEmpty()) {
                    totalCells++;
                    bool matched = false;
                    
                    // 尝试精确匹配
                    if (obj.contains(header)) {
                        QJsonValue val = obj[header];
                        QString strVal;
                        if (val.isString()) {
                            strVal = val.toString();
                        } else if (val.isArray()) {
                            // 将数组转换为字符串（如要求列表）
                            QJsonArray arr = val.toArray();
                            QStringList parts;
                            for (const QJsonValue &v : arr) {
                                parts << v.toString();
                            }
                            strVal = parts.join("；");
                        } else {
                            strVal = val.toString();
                        }
                        sheet->write(row, col + 1, strVal);
                        matched = true;
                        matchedCells++;
                    }
                    
                    // 如果精确匹配失败，尝试语义匹配
                    if (!matched) {
                        double bestScore = 0.0;
                        QString bestKey;
                        
                        for (auto it = obj.begin(); it != obj.end(); ++it) {
                            double score = matcher.calculateSimilarity(header, it.key());
                            if (score > bestScore && score > 0.5) {
                                bestScore = score;
                                bestKey = it.key();
                            }
                        }
                        
                        if (!bestKey.isEmpty()) {
                            QJsonValue val = obj[bestKey];
                            QString strVal;
                            if (val.isString()) {
                                strVal = val.toString();
                            } else if (val.isArray()) {
                                QJsonArray arr = val.toArray();
                                QStringList parts;
                                for (const QJsonValue &v : arr) {
                                    parts << v.toString();
                                }
                                strVal = parts.join("；");
                            } else {
                                strVal = val.toString();
                            }
                            sheet->write(row, col + 1, strVal);
                            matchedCells++;
                        }
                    }
                }
            }
            row++;
        }

        // 计算准确率
        if (totalCells > 0) {
            accuracy = static_cast<double>(matchedCells) / totalCells;
        } else {
            accuracy = 1.0;
        }

        QString outPath = templatePath + ".generated.xlsx";
        if (!xlsx.saveAs(outPath)) {
            qWarning() << "Failed to save generated XLSX file:" << outPath;
            return QString();
        }

        return outPath;
    }
    else if (suffix == "csv") {
        // CSV 处理（略）
        return QString();
    }

    return QString();
}

// 根据字段定义创建新表格（如果模板不存在）
QString TableFiller::createTableFromFields(const QJsonArray &fields,
                                           const QJsonArray &data,
                                           double &accuracy)
{
    accuracy = 0.0;
    QXlsx::Document xlsx;
    auto workbook = xlsx.workbook();
    if (!workbook) {
        qWarning() << "Failed to get workbook";
        return QString();
    }
    // 通过 workbook 添加工作表，返回 AbstractSheet*
    auto abstractSheet = workbook->addSheet("Sheet1");
    if (!abstractSheet) {
        qWarning() << "Failed to add worksheet";
        return QString();
    }
    // 转换为 Worksheet* 以便调用 write 方法
    auto sheet = dynamic_cast<QXlsx::Worksheet*>(abstractSheet);
    if (!sheet) {
        qWarning() << "Failed to cast to Worksheet";
        return QString();
    }

    // 提取表头（使用字段的 desc，如果没有则用 key）
    QStringList headers;
    for (const QJsonValue &fieldVal : fields) {
        QJsonObject field = fieldVal.toObject();
        QString header = field.value("desc").toString();
        if (header.isEmpty()) header = field.value("key").toString();
        if (header.isEmpty()) header = "未命名";
        headers << header;
    }

    // 写入表头
    for (int col = 0; col < headers.size(); ++col) {
        sheet->write(1, col + 1, headers[col]);
    }

    SemanticMatcher matcher;

    // 写入数据行
    int row = 2;
    for (const QJsonValue &item : data) {
        QJsonObject obj = item.toObject();
        for (int col = 0; col < headers.size(); ++col) {
            QString header = headers[col];
            
            // 尝试精确匹配
            if (obj.contains(header)) {
                QJsonValue val = obj[header];
                QString strVal;
                if (val.isString()) {
                    strVal = val.toString();
                } else if (val.isArray()) {
                    QJsonArray arr = val.toArray();
                    QStringList parts;
                    for (const QJsonValue &v : arr) {
                        parts << v.toString();
                    }
                    strVal = parts.join("；");
                } else {
                    strVal = val.toString();
                }
                sheet->write(row, col + 1, strVal);
            } else {
                // 尝试语义匹配
                double bestScore = 0.0;
                QString bestKey;
                
                for (auto it = obj.begin(); it != obj.end(); ++it) {
                    double score = matcher.calculateSimilarity(header, it.key());
                    if (score > bestScore && score > 0.5) {
                        bestScore = score;
                        bestKey = it.key();
                    }
                }
                
                if (!bestKey.isEmpty()) {
                    QJsonValue val = obj[bestKey];
                    QString strVal;
                    if (val.isString()) {
                        strVal = val.toString();
                    } else if (val.isArray()) {
                        QJsonArray arr = val.toArray();
                        QStringList parts;
                        for (const QJsonValue &v : arr) {
                            parts << v.toString();
                        }
                        strVal = parts.join("；");
                    } else {
                        strVal = val.toString();
                    }
                    sheet->write(row, col + 1, strVal);
                }
            }
        }
        row++;
    }

    // 保存到临时文件
    QString outPath = QDir::temp().filePath("generated_table.xlsx");
    if (!xlsx.saveAs(outPath)) {
        qWarning() << "Failed to save created table:" << outPath;
        return QString();
    }

    accuracy = 1.0;
    return outPath;
}

double TableFiller::calculateAccuracy(const QJsonObject &filledData, const QJsonObject &expected)
{
    // 简单实现：比较键值对匹配比例
    if (expected.isEmpty()) return 1.0;
    int total = expected.size();
    int matched = 0;
    for (auto it = expected.begin(); it != expected.end(); ++it) {
        if (filledData.contains(it.key()) && filledData[it.key()] == it.value()) {
            matched++;
        }
    }
    return static_cast<double>(matched) / total;
}
