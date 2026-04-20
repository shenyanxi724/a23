#include "mainwindow.h"
#include <QApplication>
#include <QCoreApplication>
#include <QIcon>
#include <QString>

/** 与 work.html 主按钮（紫→靛→青点缀）一致，统一系统 QMessageBox 默认蓝按钮 */
static void applyMessageBoxButtonStyle(QApplication &app)
{
    const QString qss = QStringLiteral(
        "QMessageBox QPushButton { "
        "min-width: 76px; "
        "min-height: 28px; "
        "padding: 7px 20px; "
        "border: none; "
        "border-radius: 11px; "
        "color: #ffffff; "
        "font-weight: 600; "
        "background: qlineargradient(x1:0, y1:0, x2:1, y2:1, "
        "stop:0 #6366f1, stop:0.48 #8b5cf6, stop:1 #22d3ee); "
        "} "
        "QMessageBox QPushButton:hover { "
        "background: qlineargradient(x1:0, y1:0, x2:1, y2:1, "
        "stop:0 #4f46e5, stop:0.48 #7c3aed, stop:1 #06b6d4); "
        "} "
        "QMessageBox QPushButton:pressed { "
        "background: qlineargradient(x1:0, y1:0, x2:1, y2:1, "
        "stop:0 #4338ca, stop:0.5 #6d28d9, stop:1 #0891b2); "
        "}");
    app.setStyleSheet(app.styleSheet() + qss);
}

static QIcon loadApplicationIcon()
{
    return QIcon(QStringLiteral(":/icons/app_icon_user.png"));
}

int main(int argc, char *argv[])
{
    // Qt WebEngine 在部分平台/驱动组合下需要共享 OpenGL contexts
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    QApplication a(argc, argv);
    applyMessageBoxButtonStyle(a);

    const QIcon appIcon = loadApplicationIcon();
    if (!appIcon.isNull())
        QApplication::setWindowIcon(appIcon);

    MainWindow w;
    if (!appIcon.isNull())
        w.setWindowIcon(appIcon);
    w.show();
    return a.exec();
}
