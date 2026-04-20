#ifndef GUIDEDIALOG_H
#define GUIDEDIALOG_H

#include <QDialog>

QT_BEGIN_NAMESPACE
namespace Ui { class GuideDialog; }
QT_END_NAMESPACE

class GuideDialog : public QDialog
{
    Q_OBJECT

public:
    explicit GuideDialog(QWidget *parent = nullptr);
    ~GuideDialog();

private slots:
    void onCloseClicked();
    void onDontShowAgainClicked();

private:
    Ui::GuideDialog *ui;
};

#endif // GUIDEDIALOG_H
