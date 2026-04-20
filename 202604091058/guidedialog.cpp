#include "guidedialog.h"
#include "ui_guidedialog.h"
#include <QSettings>

GuideDialog::GuideDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::GuideDialog)
{
    ui->setupUi(this);
    setWindowTitle("使用指引");
    setModal(true);

    connect(ui->btnClose, &QPushButton::clicked, this, &GuideDialog::onCloseClicked);
    connect(ui->checkDontShow, &QCheckBox::clicked, this, &GuideDialog::onDontShowAgainClicked);
}

GuideDialog::~GuideDialog()
{
    delete ui;
}

void GuideDialog::onCloseClicked()
{
    accept();
}

void GuideDialog::onDontShowAgainClicked()
{
    QSettings settings("A23", "DocExtractor");
    settings.setValue("show_guide_on_startup", !ui->checkDontShow->isChecked());
}
