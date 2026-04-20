#ifndef TABLE_FILLER_H
#define TABLE_FILLER_H

#include <QString>
#include <QJsonObject>
#include <QJsonArray>

class TableFiller
{
public:
    // 根据模板文件（xlsx/csv）和提取的数据，填充表格，返回填充后的文件路径
    static QString fill(const QString &templatePath, const QJsonObject &data, double &accuracy);

    // 新增：根据模板结构动态生成表格（数据为数组，每一行对应一个对象）
    static QString generateTableFromTemplate(const QString &templatePath,
                                             const QJsonArray &data,
                                             double &accuracy);

    // 新增：根据字段定义创建新表格（若模板不存在）
    static QString createTableFromFields(const QJsonArray &fields,
                                         const QJsonArray &data,
                                         double &accuracy);

private:
    static double calculateAccuracy(const QJsonObject &filledData, const QJsonObject &expected);
};

#endif // TABLE_FILLER_H
