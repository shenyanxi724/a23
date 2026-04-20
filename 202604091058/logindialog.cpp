#include "logindialog.h"
#include "ui_logindialog.h"
#include "database_manager.h"
#include <QMessageBox>

LoginDialog::LoginDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::LoginDialog),
    m_userId(-1)
{
    ui->setupUi(this);
    setWindowTitle("用户登录");
    setModal(true);

    connect(ui->btnLogin, &QPushButton::clicked, this, &LoginDialog::onLoginClicked);
    connect(ui->btnRegister, &QPushButton::clicked, this, &LoginDialog::onRegisterClicked);
}

LoginDialog::~LoginDialog()
{
    delete ui;
}

int LoginDialog::getUserId() const
{
    return m_userId;
}

QString LoginDialog::getUsername() const
{
    return m_username;
}

void LoginDialog::onLoginClicked()
{
    QString username = ui->lineUsername->text().trimmed();
    QString password = ui->linePassword->text();

    if (username.isEmpty() || password.isEmpty()) {
        QMessageBox::warning(this, "警告", "用户名和密码不能为空");
        return;
    }

    int userId = DatabaseManager::instance().loginUser(username, password);
    if (userId == -1) {
        QMessageBox::warning(this, "登录失败", "用户名或密码错误");
        return;
    }

    m_userId = userId;
    m_username = username;
    
    QMessageBox::information(this, "登录成功", "登录成功！");
    accept();
}

void LoginDialog::onRegisterClicked()
{
    QString username = ui->lineUsername->text().trimmed();
    QString password = ui->linePassword->text();

    if (username.isEmpty() || password.isEmpty()) {
        QMessageBox::warning(this, "警告", "用户名和密码不能为空");
        return;
    }

    int userId = DatabaseManager::instance().registerUser(username, password);
    if (userId == -1) {
        QMessageBox::warning(this, "注册失败", "用户名已存在");
        return;
    }

    QMessageBox::information(this, "注册成功", "注册成功，请登录");
}
