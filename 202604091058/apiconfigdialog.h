#ifndef APICONFIGDIALOG_H
#define APICONFIGDIALOG_H

#include <QDialog>

QT_BEGIN_NAMESPACE
namespace Ui { class ApiConfigDialog; }
QT_END_NAMESPACE

class ApiConfigDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ApiConfigDialog(QWidget *parent = nullptr);
    ~ApiConfigDialog();

    void setApiKey(const QString &apiKey);
    void setModel(const QString &model);
    void setBaseUrl(const QString &baseUrl);

    QString apiKey() const;
    QString model() const;
    QString baseUrl() const;

private slots:
    void onSaveClicked();
    void onTestClicked();

private:
    Ui::ApiConfigDialog *ui;
};

#endif // APICONFIGDIALOG_H
