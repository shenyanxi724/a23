#include "registerdialog.h"
#include "ui_registerdialog.h"
#include "database_manager.h"
#include <QMessageBox>
#include <QFileDialog>
#include <QImage>
#include <QDir>

RegisterDialog::RegisterDialog(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::RegisterDialog),
    m_userId(-1)
{
    ui->setupUi(this);
    setWindowTitle("用户注册");
    setModal(true);

    connect(ui->btnRegister, &QPushButton::clicked, this, &RegisterDialog::onRegisterClicked);
    connect(ui->btnCancel, &QPushButton::clicked, this, &RegisterDialog::onCancelClicked);
    connect(ui->btnUploadAvatar, &QPushButton::clicked, this, &RegisterDialog::onUploadAvatarClicked);
}

RegisterDialog::~RegisterDialog()
{
    delete ui;
}

int RegisterDialog::getUserId() const
{
    return m_userId;
}

QString RegisterDialog::getUsername() const
{
    return m_username;
}

void RegisterDialog::onRegisterClicked()
{
    QString username = ui->lineUsername->text().trimmed();
    QString password = ui->linePassword->text();
    QString confirmPassword = ui->lineConfirmPassword->text();
    QString birthday = ui->dateBirthday->date().toString("yyyy-MM-dd");

    if (username.isEmpty() || password.isEmpty()) {
        QMessageBox::warning(this, "警告", "用户名和密码不能为空");
        return;
    }

    if (password != confirmPassword) {
        QMessageBox::warning(this, "警告", "两次输入的密码不一致");
        return;
    }

    int userId = DatabaseManager::instance().registerUser(username, password, m_avatarPath, birthday);
    if (userId == -1) {
        QMessageBox::warning(this, "注册失败", "用户名已存在");
        return;
    }

    m_userId = userId;
    m_username = username;
    QMessageBox::information(this, "注册成功", "注册成功！");
    accept();
}

void RegisterDialog::onCancelClicked()
{
    reject();
}

void RegisterDialog::onUploadAvatarClicked()
{
    QString fileName = QFileDialog::getOpenFileName(this, "选择头像", "", "图片文件 (*.jpg *.jpeg *.png *.bmp)");
    if (fileName.isEmpty()) {
        return;
    }

    // 检查文件大小
    QFileInfo fileInfo(fileName);
    if (fileInfo.size() > 1024 * 1024) { // 1MB
        QMessageBox::warning(this, "警告", "头像文件大小不能超过1MB");
        return;
    }

    // 检查图片尺寸
    QImage image(fileName);
    if (image.width() > 500 || image.height() > 500) {
        // 缩放图片
        image = image.scaled(300, 300, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    // 保存头像到应用目录
    QDir avatarDir(QDir::currentPath() + "/avatars");
    if (!avatarDir.exists()) {
        avatarDir.mkpath(".");
    }

    QString avatarFileName = avatarDir.path() + "/" + QDateTime::currentDateTime().toString("yyyyMMddHHmmss") + ".png";
    if (image.save(avatarFileName)) {
        m_avatarPath = avatarFileName;
        QMessageBox::information(this, "成功", "头像上传成功");
    } else {
        QMessageBox::warning(this, "失败", "头像保存失败");
    }
}
