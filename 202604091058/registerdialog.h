#ifndef REGISTERDIALOG_H
#define REGISTERDIALOG_H

#include <QDialog>

namespace Ui {
class RegisterDialog;
}

class RegisterDialog : public QDialog
{
    Q_OBJECT

public:
    explicit RegisterDialog(QWidget *parent = nullptr);
    ~RegisterDialog();

    int getUserId() const;
    QString getUsername() const;

private slots:
    void onRegisterClicked();
    void onCancelClicked();
    void onUploadAvatarClicked();

private:
    Ui::RegisterDialog *ui;
    int m_userId;
    QString m_username;
    QString m_avatarPath;
};

#endif // REGISTERDIALOG_H