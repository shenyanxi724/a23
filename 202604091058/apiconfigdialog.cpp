#include "apiconfigdialog.h"
#include "ui_apiconfigdialog.h"
#include "apiclient.h"
#include <QMessageBox>
#include <QSettings>
#include <QTimer>

ApiConfigDialog::ApiConfigDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::ApiConfigDialog)
{
    ui->setupUi(this);
    setWindowTitle("API 配置");
    setModal(true);

    connect(ui->btnSave, &QPushButton::clicked, this, &ApiConfigDialog::onSaveClicked);
    connect(ui->btnTest, &QPushButton::clicked, this, &ApiConfigDialog::onTestClicked);
    connect(ui->btnCancel, &QPushButton::clicked, this, &QDialog::reject);

    // 加载保存的设置
    QSettings settings("A23", "DocExtractor");
    ui->lineApiKey->setText(settings.value("api_key", "sk-2cce3fb14ccd4774a9c18b1dec42e95a").toString());
    ui->lineModel->setText(settings.value("model", "qwen-turbo").toString());
    ui->lineBaseUrl->setText(settings.value("base_url", "https://dashscope.aliyuncs.com/compatible-mode/v1").toString());
}

ApiConfigDialog::~ApiConfigDialog()
{
    delete ui;
}

void ApiConfigDialog::setApiKey(const QString &apiKey)
{
    ui->lineApiKey->setText(apiKey);
}

void ApiConfigDialog::setModel(const QString &model)
{
    ui->lineModel->setText(model);
}

void ApiConfigDialog::setBaseUrl(const QString &baseUrl)
{
    ui->lineBaseUrl->setText(baseUrl);
}

QString ApiConfigDialog::apiKey() const
{
    return ui->lineApiKey->text();
}

QString ApiConfigDialog::model() const
{
    return ui->lineModel->text();
}

QString ApiConfigDialog::baseUrl() const
{
    return ui->lineBaseUrl->text();
}

void ApiConfigDialog::onSaveClicked()
{
    if (ui->lineApiKey->text().isEmpty()) {
        QMessageBox::warning(this, "警告", "API Key 不能为空");
        return;
    }

    // 保存设置
    QSettings settings("A23", "DocExtractor");
    settings.setValue("api_key", ui->lineApiKey->text());
    settings.setValue("model", ui->lineModel->text());
    settings.setValue("base_url", ui->lineBaseUrl->text());

    QMessageBox::information(this, "成功", "API 配置已保存");
    accept();
}

void ApiConfigDialog::onTestClicked()
{
    // 检查输入
    if (ui->lineApiKey->text().isEmpty()) {
        QMessageBox::warning(this, "警告", "API Key 不能为空");
        return;
    }
    if (ui->lineModel->text().isEmpty()) {
        QMessageBox::warning(this, "警告", "模型不能为空");
        return;
    }
    if (ui->lineBaseUrl->text().isEmpty()) {
        QMessageBox::warning(this, "警告", "API地址不能为空");
        return;
    }

    // 显示测试中状态
    QMessageBox::information(this, "测试中", "正在测试API连接...");

    // 创建临时ApiClient实例
    ApiClient *testClient = new ApiClient(this);
    testClient->setApiKey(ui->lineApiKey->text());
    testClient->setModel(ui->lineModel->text());
    testClient->setUrl(ui->lineBaseUrl->text());
    testClient->setTimeout(10000); // 10秒超时

    // 连接信号
    connect(testClient, &ApiClient::chatSuccess, this, [=](const QString &response) {
        QMessageBox::information(this, "测试成功", "API连接正常！");
        testClient->deleteLater();
    });

    connect(testClient, &ApiClient::error, this, [=](const QString &error) {
        QMessageBox::warning(this, "测试失败", "API连接失败：" + error);
        testClient->deleteLater();
    });

    // 发送测试请求
    QString systemPrompt = "你是一个测试助手，只需要回复'测试成功'";
    QString userPrompt = "测试API连接";
    testClient->sendChat(systemPrompt, userPrompt);
}
