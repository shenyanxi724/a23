#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "database_manager.h"
#include "document_operator.h"
#include "table_filler.h"
#include "apiconfigdialog.h"
#include "guidedialog.h"
#include "logindialog.h"
#include "registerdialog.h"
#include "webbridge.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QTextStream>
#include <QTextEdit>
#include <QTextOption>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QTableWidgetItem>
#include <QFile>
#include <QSettings>
#include <QInputDialog>
#include <QStandardPaths>
#include <QDateTime>
#include <QFileInfo>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QListWidget>
#include <QLabel>
#include <QPushButton>
#include <QDateEdit>
#include <QElapsedTimer>
#include <QTimer>
#include <QProcess>
#include <QSslSocket>
#include <QDebug>
#include <QToolButton>
#include <QMenu>
#include <QAction>
#include <QPixmap>
#include <QIcon>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QRubberBand>
#include <QXlsx/xlsxdocument.h>
#include <QCryptographicHash>
#include <algorithm>   // for std::sort
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QWebEngineView>
#include <QWebEnginePage>
#include <QColor>
#include <QShowEvent>
#include <QWebEngineSettings>
#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#if !defined(DWMWA_USE_IMMERSIVE_DARK_MODE)
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#if !defined(DWMWA_BORDER_COLOR)
#define DWMWA_BORDER_COLOR 34
#endif
#if !defined(DWMWA_CAPTION_COLOR)
#define DWMWA_CAPTION_COLOR 35
#endif
#if !defined(DWMWA_TEXT_COLOR)
#define DWMWA_TEXT_COLOR 36
#endif
#if defined(Q_CC_MSVC)
#pragma comment(lib, "dwmapi.lib")
#endif
#endif
#include <QWebChannel>
#include <QUrl>
#include <QDir>
#include <QCoreApplication>
static const QString DEFAULT_API_KEY = "sk-2cce3fb14ccd4774a9c18b1dec42e95a";
static const QString DEFAULT_MODEL = "qwen-turbo";
static const QString DEFAULT_BASE_URL = "https://dashscope.aliyuncs.com/compatible-mode/v1";

class CropLabel : public QLabel
{
public:
    explicit CropLabel(QWidget *parent = nullptr)
        : QLabel(parent), m_rubberBand(new QRubberBand(QRubberBand::Rectangle, this))
    {
        setMouseTracking(true);
    }

    QRect selectedRect() const
    {
        return m_selection.normalized();
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton) {
            return;
        }
        m_origin = event->pos();
        m_selection = QRect(m_origin, QSize());
        m_rubberBand->setGeometry(m_selection);
        m_rubberBand->show();
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!(event->buttons() & Qt::LeftButton)) {
            return;
        }
        m_selection = QRect(m_origin, event->pos()).normalized();
        m_rubberBand->setGeometry(m_selection);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton) {
            return;
        }
        m_selection = QRect(m_origin, event->pos()).normalized();
        m_rubberBand->setGeometry(m_selection);
    }

private:
    QRubberBand *m_rubberBand;
    QPoint m_origin;
    QRect m_selection;
};

static QPixmap makeCircularPixmap(const QPixmap &src, int size)
{
    if (src.isNull()) {
        return QPixmap();
    }

    QPixmap scaled = src.scaled(size, size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QPixmap result(size, size);
    result.fill(Qt::transparent);

    QPainter painter(&result);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QPainterPath path;
    path.addEllipse(0, 0, size, size);
    painter.setClipPath(path);
    painter.drawPixmap(0, 0, scaled);
    return result;
}

static QImage cropImageWithSelection(QWidget *parent, const QImage &image)
{
    if (image.isNull()) {
        return QImage();
    }

    QDialog cropDialog(parent);
    cropDialog.setWindowTitle("裁剪头像");
    cropDialog.resize(700, 600);

    QVBoxLayout *layout = new QVBoxLayout(&cropDialog);
    QLabel *tip = new QLabel("用鼠标拖拽选择头像区域（建议选择脸部/主体），点击确定裁剪。", &cropDialog);
    layout->addWidget(tip);

    CropLabel *imageLabel = new CropLabel(&cropDialog);
    imageLabel->setAlignment(Qt::AlignCenter);
    imageLabel->setMinimumSize(520, 420);
    imageLabel->setStyleSheet("background: #f4f6f8; border: 1px solid #d0d7de;");

    const int displayW = 620;
    const int displayH = 460;
    QPixmap displayPixmap = QPixmap::fromImage(image).scaled(displayW, displayH, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    imageLabel->setPixmap(displayPixmap);
    imageLabel->setFixedSize(displayPixmap.size());
    layout->addWidget(imageLabel, 0, Qt::AlignCenter);

    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->addStretch();
    QPushButton *btnOk = new QPushButton("确定", &cropDialog);
    QPushButton *btnCancel = new QPushButton("取消", &cropDialog);
    btnLayout->addWidget(btnOk);
    btnLayout->addWidget(btnCancel);
    layout->addLayout(btnLayout);

    QObject::connect(btnOk, &QPushButton::clicked, &cropDialog, &QDialog::accept);
    QObject::connect(btnCancel, &QPushButton::clicked, &cropDialog, &QDialog::reject);

    if (cropDialog.exec() != QDialog::Accepted) {
        return QImage();
    }

    QRect sel = imageLabel->selectedRect();
    if (!sel.isValid() || sel.width() < 8 || sel.height() < 8) {
        return image;
    }

    const double scaleX = static_cast<double>(image.width()) / displayPixmap.width();
    const double scaleY = static_cast<double>(image.height()) / displayPixmap.height();

    QRect mapped(
        static_cast<int>(sel.x() * scaleX),
        static_cast<int>(sel.y() * scaleY),
        static_cast<int>(sel.width() * scaleX),
        static_cast<int>(sel.height() * scaleY)
    );
    mapped = mapped.intersected(image.rect());
    if (!mapped.isValid()) {
        return image;
    }

    int side = qMin(mapped.width(), mapped.height());
    QRect square(mapped.x() + (mapped.width() - side) / 2,
                 mapped.y() + (mapped.height() - side) / 2,
                 side, side);
    square = square.intersected(image.rect());
    return image.copy(square);
}

#ifdef Q_OS_WIN
namespace {
/** Windows 11+：标题栏与窗口外框颜色（与 QMenuBar/QStatusBar 浅色方案一致）。旧版系统上 DwmSetWindowAttribute 会失败，保持系统默认。 */
void applyWindowsNativeTitleChrome(QWidget *w)
{
    if (!w)
        return;
    const WId wid = w->winId();
    if (!wid)
        return;
    const HWND hwnd = reinterpret_cast<HWND>(wid);

    const BOOL immersiveDark = FALSE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &immersiveDark, sizeof(immersiveDark));

    const COLORREF caption = RGB(0xf5, 0xf3, 0xfa);
    const COLORREF border = RGB(0xe0, 0xd8, 0xee);
    const COLORREF captionText = RGB(0x3d, 0x44, 0x51);
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &caption, sizeof(caption));
    DwmSetWindowAttribute(hwnd, DWMWA_BORDER_COLOR, &border, sizeof(border));
    DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &captionText, sizeof(captionText));
}
} // namespace
#endif

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_apiClient(new ApiClient(this))
    , m_currentDocId(-1)
    , m_currentRequestType(RequestNone)
    , m_currentUserId(-1)
    , m_batchCurrentIndex(0)
    , m_batchSuccessCount(0)
    , m_btnLogin(nullptr)
    , m_btnAvatar(nullptr)
    , m_labelUsername(nullptr)
    , m_userMenu(nullptr)
    , m_actionProfile(nullptr)
    , m_actionLogout(nullptr)
{
    ui->setupUi(this);
    initHtmlShell();
    setWindowTitle("A23 文档智能处理系统");
    qDebug() << "SSL supported:" << QSslSocket::supportsSsl();
    qDebug() << "OpenSSL version:" << QSslSocket::sslLibraryBuildVersionString();

    if (!DatabaseManager::instance().init("extractor.db")) {
        QMessageBox::warning(this, "警告", "数据库初始化失败");
    }

    loadSettings();

    // 连接按钮信号
    connect(ui->btnUploadFile, &QPushButton::clicked, this, &MainWindow::onUploadFileClicked);
    connect(ui->btnExport, &QPushButton::clicked, this, &MainWindow::onExportClicked);
    connect(ui->btnSendNL, &QPushButton::clicked, this, &MainWindow::onSendNLCommandClicked);
    connect(ui->btnFillTable, &QPushButton::clicked, this, &MainWindow::onFillTableClicked);
    connect(ui->btnHistory, &QPushButton::clicked, this, &MainWindow::onViewHistoryClicked);
    connect(ui->btnIntelligent, &QPushButton::clicked, this, &MainWindow::intelligentAnalyze);
    connect(ui->btnIntelligentMerge, &QPushButton::clicked, this, &MainWindow::onIntelligentMergeClicked);
    connect(ui->btnGuide, &QPushButton::clicked, this, &MainWindow::onGuideClicked);
    connect(ui->btnStop, &QPushButton::clicked, this, &MainWindow::onStopClicked);
    connect(ui->btnRefreshList, &QPushButton::clicked, this, &MainWindow::onRefreshListClicked);
    connect(ui->btnDeleteFile, &QPushButton::clicked, this, &MainWindow::onDeleteFileClicked);
    ui->listDocuments->setSelectionMode(QAbstractItemView::MultiSelection);

    // 连接菜单信号
    connect(ui->actionApiConfig, &QAction::triggered, this, &MainWindow::onApiConfigActionTriggered);
    connect(ui->actionGuide, &QAction::triggered, this, &MainWindow::onGuideClicked);
    connect(ui->actionExit, &QAction::triggered, this, &QWidget::close);

    // 初始化登录态头部
    setupAuthHeader();

    connect(m_apiClient, &ApiClient::chatSuccess, this, &MainWindow::onChatSuccess);
    connect(m_apiClient, &ApiClient::error, this, &MainWindow::onApiError);

    // 设置超时时间
    m_apiClient->setTimeout(90000);

    ui->btnIntelligent->setEnabled(false);
    ui->btnExport->setEnabled(false);
    ui->btnFillTable->setEnabled(false);
    ui->statusbar->showMessage("就绪 | 请登录后开始处理");

    // 首次运行显示指引
    QSettings settings("A23", "DocExtractor");
    if (settings.value("show_guide_on_startup", true).toBool()) {
        QTimer::singleShot(500, this, &MainWindow::onGuideClicked);
    }

    // 启用拖放功能
    setAcceptDrops(true);
}

void MainWindow::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
#ifdef Q_OS_WIN
    applyWindowsNativeTitleChrome(this);
#endif
}

void MainWindow::initHtmlShell()
{
    // 用 WebEngine 覆盖整窗 UI；保留原 widgets（隐藏）以复用既有业务逻辑（大量 ui-> 依赖）
    if (!m_widgetsCentral) {
        m_widgetsCentral = takeCentralWidget();
        if (m_widgetsCentral) {
            m_widgetsCentral->setParent(this);
            m_widgetsCentral->hide();
        }
    }
    m_webView = new QWebEngineView(this);
    // 与首页/工作台 body 底色一致，减轻首帧白屏与渐进绘制时的刺眼闪烁
    m_webView->page()->setBackgroundColor(QColor(0xE8, 0xE2, 0xF4));
    setCentralWidget(m_webView);

    // WebChannel bridge
    m_webChannel = new QWebChannel(m_webView);
    m_webBridge = new WebBridge(this);
    m_webChannel->registerObject(QStringLiteral("bridge"), m_webBridge);
    m_webView->page()->setWebChannel(m_webChannel);

    // 允许本地页面访问远程资源（字体/接口）
    QWebEngineSettings *settings = m_webView->settings();
    settings->setAttribute(QWebEngineSettings::JavascriptEnabled, true);
    settings->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, true);
    settings->setAttribute(QWebEngineSettings::PluginsEnabled, false);

    connect(m_webBridge, &WebBridge::navigationRequested, this, [this](const QString &page) {
        loadHtmlPage(page);
    });

    // 默认打开首页
    loadHtmlPage(QStringLiteral("index.html"));
}

void MainWindow::setCurrentUserFromId(int userId)
{
    m_currentUserId = userId;
    QJsonObject userInfo = DatabaseManager::instance().getUser(m_currentUserId);
    m_currentUsername = userInfo.value("username").toString();
    m_currentUserAvatar = userInfo.value("avatar").toString();
    m_currentUserBirthday = userInfo.value("birthday").toString();
    updateAuthHeader(true);
    refreshDocumentList();
}

void MainWindow::clearCurrentUser()
{
    m_currentUserId = -1;
    m_currentUsername.clear();
    m_currentUserAvatar.clear();
    m_currentUserBirthday.clear();
    updateAuthHeader(false);
    refreshDocumentList();
}

void MainWindow::loadHtmlPage(const QString &fileName)
{
    if (!m_webView) return;
    QDir d(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 12; ++i) {
        const QString p = d.absoluteFilePath(fileName);
        if (QFile::exists(p)) {
            m_webView->load(QUrl::fromLocalFile(QFileInfo(p).absoluteFilePath()));
            return;
        }
        if (!d.cdUp()) break;
    }
    const QString cwd = QDir::current().absoluteFilePath(fileName);
    if (QFile::exists(cwd)) {
        m_webView->load(QUrl::fromLocalFile(QFileInfo(cwd).absoluteFilePath()));
        return;
    }
    QMessageBox::warning(this, QStringLiteral("提示"),
                         QStringLiteral("找不到页面文件：%1").arg(fileName));
}

MainWindow::~MainWindow()
{
    saveSettings();
    DatabaseManager::instance().close();
    delete ui;
}

void MainWindow::onWebRunIntelligentAnalyze()
{
    intelligentAnalyze();
}

void MainWindow::loadSettings()
{
    QSettings settings("A23", "DocExtractor");
    QString apiKey = settings.value("api_key", DEFAULT_API_KEY).toString();
    QString model = settings.value("model", DEFAULT_MODEL).toString();
    QString baseUrl = settings.value("base_url", DEFAULT_BASE_URL).toString();

    m_apiClient->setApiKey(apiKey);
    m_apiClient->setModel(model);
    m_apiClient->setUrl(baseUrl);
}

void MainWindow::saveSettings()
{
    QSettings settings("A23", "DocExtractor");
    // API 设置已经在 ApiConfigDialog 中保存
}

void MainWindow::onLoginClicked()
{
    LoginDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        m_currentUserId = dialog.getUserId();
        m_currentUsername = dialog.getUsername();
        
        // 获取用户信息
        QJsonObject userInfo = DatabaseManager::instance().getUser(m_currentUserId);
        if (userInfo.contains("avatar")) {
            m_currentUserAvatar = userInfo["avatar"].toString();
        }
        if (userInfo.contains("birthday")) {
            m_currentUserBirthday = userInfo["birthday"].toString();
        }
        
        // 显示用户信息
        QString userInfoStr = QString("欢迎，%1").arg(m_currentUsername);
        if (!m_currentUserBirthday.isEmpty()) {
            userInfoStr += QString(" | 生日: %1").arg(m_currentUserBirthday);
        }
        userInfoStr += " | 已登录";
        ui->statusbar->showMessage(userInfoStr, 3000);
        
        // 启用功能按钮
        ui->btnUploadFile->setEnabled(true);
        ui->btnIntelligent->setEnabled(true);
        ui->btnFillTable->setEnabled(true);
        ui->btnExport->setEnabled(true);

        // 切换为已登录头部
        updateAuthHeader(true);
        
        // 刷新文档列表
        refreshDocumentList();
    }
}

void MainWindow::onLogoutClicked()
{
    m_currentUserId = -1;
    m_currentUsername = "";
    m_currentUserAvatar = "";
    m_currentUserBirthday = "";
    
    ui->statusbar->showMessage("已登出 | 请重新登录", 3000);
    
    // 禁用功能按钮
    ui->btnUploadFile->setEnabled(false);
    ui->btnIntelligent->setEnabled(false);
    ui->btnFillTable->setEnabled(false);
    ui->btnExport->setEnabled(false);
    
    // 清空状态
    m_currentFilePath = "";
    m_currentFileText = "";
    m_currentDocId = -1;
    ui->lineFilePath->clear();

    updateAuthHeader(false);
    refreshDocumentList();
}

void MainWindow::setupAuthHeader()
{
    m_btnLogin = new QPushButton("🔐 登录", this);
    connect(m_btnLogin, &QPushButton::clicked, this, &MainWindow::onLoginClicked);
    ui->toolbarLayout->addWidget(m_btnLogin);

    m_btnAvatar = new QToolButton(this);
    m_btnAvatar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    m_btnAvatar->setPopupMode(QToolButton::InstantPopup);
    m_btnAvatar->setFixedSize(36, 36);
    m_btnAvatar->setIconSize(QSize(28, 28));
    m_btnAvatar->setAutoRaise(true);
    m_btnAvatar->setStyleSheet("QToolButton { border-radius: 18px; background: #ecf0f1; }");

    m_labelUsername = new QLabel(this);
    m_labelUsername->setStyleSheet("font-weight: 600; color: #2c3e50;");

    m_userMenu = new QMenu(this);
    m_actionProfile = new QAction("个人信息", this);
    m_actionLogout = new QAction("退出登录", this);
    m_userMenu->addAction(m_actionProfile);
    m_userMenu->addSeparator();
    m_userMenu->addAction(m_actionLogout);
    m_btnAvatar->setMenu(m_userMenu);

    connect(m_actionProfile, &QAction::triggered, this, &MainWindow::onProfileActionTriggered);
    connect(m_actionLogout, &QAction::triggered, this, &MainWindow::onLogoutClicked);

    ui->toolbarLayout->addWidget(m_btnAvatar);
    ui->toolbarLayout->addWidget(m_labelUsername);

    updateAuthHeader(false);
}

void MainWindow::updateAuthHeader(bool loggedIn)
{
    if (!m_btnLogin || !m_btnAvatar || !m_labelUsername) {
        return;
    }

    m_btnLogin->setVisible(!loggedIn);
    m_btnAvatar->setVisible(loggedIn);
    m_labelUsername->setVisible(loggedIn);

    if (!loggedIn) {
        m_labelUsername->clear();
        m_btnAvatar->setIcon(QIcon());
        m_btnAvatar->setText(QString());
        return;
    }

    m_labelUsername->setText(m_currentUsername);

    QPixmap avatar(m_currentUserAvatar);
    if (!avatar.isNull()) {
        m_btnAvatar->setIcon(QIcon(makeCircularPixmap(avatar, 28)));
        m_btnAvatar->setText(QString());
    } else {
        m_btnAvatar->setIcon(QIcon());
        m_btnAvatar->setText("👤");
    }
}

void MainWindow::onProfileActionTriggered()
{
    if (m_currentUserId == -1) {
        QMessageBox::warning(this, "提示", "当前未登录");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("个人信息");
    dialog.setModal(true);
    dialog.resize(420, 320);

    QVBoxLayout *mainLayout = new QVBoxLayout(&dialog);
    QFormLayout *formLayout = new QFormLayout();

    QLineEdit *editUsername = new QLineEdit(m_currentUsername, &dialog);
    editUsername->setReadOnly(true);
    formLayout->addRow("用户名：", editUsername);

    QDateEdit *editBirthday = new QDateEdit(&dialog);
    editBirthday->setCalendarPopup(true);
    if (!m_currentUserBirthday.isEmpty()) {
        const QDate date = QDate::fromString(m_currentUserBirthday, "yyyy-MM-dd");
        editBirthday->setDate(date.isValid() ? date : QDate::currentDate());
    } else {
        editBirthday->setDate(QDate::currentDate());
    }
    formLayout->addRow("生日：", editBirthday);

    QLabel *avatarPreview = new QLabel(&dialog);
    avatarPreview->setFixedSize(80, 80);
    avatarPreview->setAlignment(Qt::AlignCenter);
    avatarPreview->setStyleSheet("border: 1px solid #d0d7de; border-radius: 40px; background: #f8f9fa;");
    if (!m_currentUserAvatar.isEmpty()) {
        QPixmap avatar(m_currentUserAvatar);
        if (!avatar.isNull()) {
            avatarPreview->setPixmap(makeCircularPixmap(avatar, 72));
        }
    }

    QLabel *avatarPath = new QLabel(m_currentUserAvatar.isEmpty() ? "未设置头像" : m_currentUserAvatar, &dialog);
    avatarPath->setWordWrap(true);

    QPushButton *btnChooseAvatar = new QPushButton("更换头像", &dialog);
    QString newAvatarPath = m_currentUserAvatar;
    connect(btnChooseAvatar, &QPushButton::clicked, &dialog, [&dialog, avatarPreview, avatarPath, &newAvatarPath]() {
        QString fileName = QFileDialog::getOpenFileName(&dialog, "选择头像", "", "图片文件 (*.jpg *.jpeg *.png *.bmp)");
        if (fileName.isEmpty()) {
            return;
        }

        QImage image(fileName);
        if (image.isNull()) {
            QMessageBox::warning(&dialog, "提示", "图片无效，请重新选择");
            return;
        }

        QImage cropped = cropImageWithSelection(&dialog, image);
        if (cropped.isNull()) {
            return;
        }

        QDir avatarDir(QDir::currentPath() + "/avatars");
        if (!avatarDir.exists()) {
            avatarDir.mkpath(".");
        }

        const QString avatarFileName = avatarDir.path() + "/" + QDateTime::currentDateTime().toString("yyyyMMddHHmmsszzz") + ".png";
        QImage finalImage = cropped.scaled(256, 256, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        if (!finalImage.save(avatarFileName)) {
            QMessageBox::warning(&dialog, "提示", "头像保存失败");
            return;
        }

        newAvatarPath = avatarFileName;
        avatarPath->setText(newAvatarPath);
        avatarPreview->setPixmap(makeCircularPixmap(QPixmap(newAvatarPath), 72));
    });

    QVBoxLayout *avatarLayout = new QVBoxLayout();
    avatarLayout->addWidget(avatarPreview, 0, Qt::AlignLeft);
    avatarLayout->addWidget(avatarPath);
    avatarLayout->addWidget(btnChooseAvatar, 0, Qt::AlignLeft);
    formLayout->addRow("头像：", avatarLayout);

    mainLayout->addLayout(formLayout);

    QHBoxLayout *buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();
    QPushButton *btnSave = new QPushButton("保存", &dialog);
    QPushButton *btnCancel = new QPushButton("取消", &dialog);
    buttonLayout->addWidget(btnSave);
    buttonLayout->addWidget(btnCancel);
    mainLayout->addLayout(buttonLayout);

    connect(btnCancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(btnSave, &QPushButton::clicked, &dialog, [&]() {
        const QString birthday = editBirthday->date().toString("yyyy-MM-dd");
        const bool okBirthday = DatabaseManager::instance().updateUserBirthday(m_currentUserId, birthday);
        const bool okAvatar = DatabaseManager::instance().updateUserAvatar(m_currentUserId, newAvatarPath);

        if (!okBirthday || !okAvatar) {
            QMessageBox::warning(&dialog, "提示", "保存失败，请重试");
            return;
        }

        m_currentUserBirthday = birthday;
        m_currentUserAvatar = newAvatarPath;
        updateAuthHeader(true);
        dialog.accept();
    });

    dialog.exec();
}

void MainWindow::onUploadFileClicked()
{
    if (m_currentUserId == -1) {
        QMessageBox::warning(this, "警告", "请先登录");
        return;
    }

    // 打开文件选择对话框，允许选择多个文件
    QStringList fileNames = QFileDialog::getOpenFileNames(this, tr("选择文档"), "",
                                                      tr("所有支持格式 (*.txt *.md *.docx *.xlsx);;文本文件 (*.txt *.md);;Word文档 (*.docx);;Excel文件 (*.xlsx);;所有文件 (*.*)"));

    if (fileNames.isEmpty()) {
        return;
    }

    if (fileNames.size() == 1) {
        // 处理单个文件
        QString fileName = fileNames.first();
        m_currentFilePath = fileName;
        ui->lineFilePath->setText(fileName);

        m_currentFileText = readFileContent(fileName);
        if (m_currentFileText.isEmpty()) {
            QMessageBox::warning(this, "错误", "无法读取文件或文件为空");
            ui->btnIntelligent->setEnabled(false);
            ui->btnFillTable->setEnabled(false);
            return;
        }

        // 检查文件是否已经存在
        QJsonArray docs = DatabaseManager::instance().getAllDocuments(m_currentUserId);
        bool fileExists = false;
        for (const QJsonValue &val : docs) {
            QJsonObject doc = val.toObject();
            if (doc["file_path"].toString() == m_currentFilePath) {
                fileExists = true;
                break;
            }
        }
        
        if (!fileExists) {
            m_currentDocId = DatabaseManager::instance().insertDocument(m_currentUserId, m_currentFilePath, "", m_currentFileText);
            if (m_currentDocId == -1) {
                QMessageBox::warning(this, "错误", "保存文档失败");
                return;
            }
        } else {
            // 文件已存在，更新当前文档ID
            for (const QJsonValue &val : docs) {
                QJsonObject doc = val.toObject();
                if (doc["file_path"].toString() == m_currentFilePath) {
                    m_currentDocId = doc["id"].toInt();
                    break;
                }
            }
        }

        ui->statusbar->showMessage("文档已加载，可进行智能分析或填写表格", 3000);
        ui->btnIntelligent->setEnabled(true);
        ui->btnFillTable->setEnabled(false);
        
        // 刷新文档列表
        refreshDocumentList();
    } else {
        // 处理多个文件（只保存到数据库，不分析）
        for (const QString &filePath : fileNames) {
            QString fileText = readFileContent(filePath);
            if (fileText.isEmpty()) {
                continue;
            }
            
            // 检查文件是否已经存在
            QJsonArray docs = DatabaseManager::instance().getAllDocuments(m_currentUserId);
            bool fileExists = false;
            for (const QJsonValue &val : docs) {
                QJsonObject doc = val.toObject();
                if (doc["file_path"].toString() == filePath) {
                    fileExists = true;
                    break;
                }
            }
            
            if (!fileExists) {
                DatabaseManager::instance().insertDocument(m_currentUserId, filePath, "", fileText);
            }
        }
        
        // 刷新文档列表
        refreshDocumentList();
        ui->statusbar->showMessage("文件已上传，可在文档列表中查看", 3000);
    }
}

void MainWindow::onSendNLCommandClicked()
{
    if (m_currentUserId == -1) {
        QMessageBox::warning(this, "警告", "请先登录");
        return;
    }

    QString instruction = ui->lineNLCommand->text().trimmed();
    if (instruction.isEmpty()) {
        QMessageBox::warning(this, "警告", "请输入自然语言指令");
        return;
    }

    if (m_currentRequestType != RequestNone) {
        QMessageBox::warning(this, "提示", "系统正在处理上一个请求，请稍后...");
        return;
    }

    // Web 工作台可能只同步了列表选中，未同步当前文档上下文。
    // 执行自然语言指令前，优先从选中项恢复当前文档，避免误报“请先选择文档”。
    QList<QListWidgetItem *> selectedItems = ui->listDocuments->selectedItems();
    if (!selectedItems.isEmpty()) {
        QListWidgetItem *first = selectedItems.first();
        const QString selectedPath = first ? first->data(Qt::UserRole).toString() : QString();
        if (!selectedPath.isEmpty() && selectedPath != m_currentFilePath) {
            m_currentFilePath = selectedPath;
            ui->lineFilePath->setText(selectedPath);
            m_currentFileText = readFileContent(selectedPath);

            m_currentDocId = -1;
            QJsonArray docs = DatabaseManager::instance().getAllDocuments(m_currentUserId);
            for (const QJsonValue &val : docs) {
                QJsonObject doc = val.toObject();
                if (doc["file_path"].toString() == selectedPath) {
                    m_currentDocId = doc["id"].toInt();
                    break;
                }
            }
        }
    }

    parseIntent(instruction);

    // 兜底：自然语言链路超时自动解锁，避免页面长期停在“处理中”
    QTimer::singleShot(45000, this, [this]() {
        if (m_currentRequestType == RequestIntentParsing || m_currentRequestType == RequestQuestion) {
            m_apiClient->stopRequest();
            m_currentRequestType = RequestNone;
            ui->btnStop->setEnabled(false);
            ui->btnIntelligent->setEnabled(true);
            ui->btnIntelligentMerge->setEnabled(true);
            ui->statusbar->showMessage("请求超时，已自动停止。请重试或缩短问题范围。", 6000);
        }
    });
}

// 优化：优先从数据库缓存读取文档内容，避免重复解析，增强大型文档处理能力
QString MainWindow::readFileContent(const QString &filePath)
{
    // 1. 先从数据库查询是否已缓存该文件的内容
    QString cached = DatabaseManager::instance().getDocumentContentByPath(m_currentUserId, filePath);
    if (!cached.isEmpty()) {
        ui->statusbar->showMessage("从缓存加载文档内容，跳过解析", 2000);
        return cached;
    }

    // 2. 无缓存则正常解析
    QFileInfo info(filePath);
    QString suffix = info.suffix().toLower();
    QString content;

    if (suffix == "txt" || suffix == "md") {
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            return QString();
        QTextStream stream(&file);
        content = stream.readAll();
    } else if (suffix == "docx") {
        QString txtPath = filePath + ".txt";
        QProcess process;
        process.start("pandoc", QStringList() << filePath << "-o" << txtPath);
        if (!process.waitForFinished(10000)) { // 增加超时时间以处理大型文档
            process.kill();
            return QString();
        }
        QFile txtFile(txtPath);
        if (txtFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream stream(&txtFile);
            content = stream.readAll();
            txtFile.close();
            QFile::remove(txtPath);
        } else {
            return QString();
        }
    } else if (suffix == "xlsx") {
        QXlsx::Document xlsx(filePath);
        if (!xlsx.load()) return QString();
        // 优化Excel处理，支持大型表格
        int maxRows = xlsx.dimension().rowCount();
        int maxCols = xlsx.dimension().columnCount();
        int processedRows = 0;
        const int MAX_PROCESSED_ROWS = 1000; // 限制处理行数以避免内存问题
        
        for (int row = 1; row <= maxRows && processedRows < MAX_PROCESSED_ROWS; ++row) {
            for (int col = 1; col <= maxCols; ++col) {
                QString cell = xlsx.read(row, col).toString();
                if (!cell.isEmpty())
                    content += cell + " ";
            }
            content += "\n";
            processedRows++;
        }
        if (processedRows < maxRows) {
            content += "\n...[Excel表格过大，已截断部分内容]";
        }
    } else {
        QFile file(filePath);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            return QString();
        QTextStream stream(&file);
        content = stream.readAll();
    }

    // 优化：根据文档大小动态调整截断长度
    if (content.length() > 5000) {
        content = content.left(5000) + "\n...[文件内容已截断以加快处理速度]";
        ui->statusbar->showMessage("文档内容过长，已自动截断至5000字符以保证响应速度", 5000);
    } else if (content.length() > 2000) {
        content = content.left(2000) + "\n...[文件内容已截断以加快处理速度]";
        ui->statusbar->showMessage("文档内容过长，已自动截断至2000字符以保证响应速度", 5000);
    }
    return content;
}

// ====================== 意图解析（优化：一次调用直接返回结果） ======================
void MainWindow::parseIntent(const QString &instruction)
{
    if (m_currentFileText.isEmpty()) {
        QMessageBox::warning(this, "警告", "请先选择文档");
        return;
    }

    // 增强的系统提示词：提高指令理解能力和支持更多操作类型
    QString systemPrompt = R"(
你是一个智能文档处理助手。根据用户指令和文档内容，返回一个JSON对象表示意图和参数。
输出格式固定为：{"intent":"意图类型","params":{参数对象}}
意图类型包括：
- "extract": 用户要求提取具体字段信息，此时params应包含"fields"数组（每个元素为{"key":"字段名","desc":"描述"}）
- "extract_jobs": 用户要求提取岗位信息（如"提取计算机相关职位"、"提取职位信息"等），此时params可为空或包含额外要求
- "extract_structured": 用户要求提取结构化数据（如表格数据、列表数据等）
- "question": 用户提问文档内容，params包含"question"
- "summary": 用户要求总结文档，params可包含"length"（摘要长度要求）
- "document_operation": 用户要求编辑文档，params包含"operation"（操作类型）和"details"（操作详情）
- "fill_table": 用户要求填写表格，params可包含"template_path"（模板路径）和"fields"（需要填写的字段）
- "generate_report_conclusion": 生成报告结论
- "batch_process": 用户要求批量处理多个文档
- "data_fusion": 用户要求融合多源数据
- 其他可扩展

不要输出任何解释性文字，只输出JSON。

示例：
用户："提取合同中的甲方、乙方、金额"
文档：...
输出：{"intent":"extract","params":{"fields":[{"key":"甲方","desc":"甲方名称"},{"key":"乙方","desc":"乙方名称"},{"key":"金额","desc":"合同金额"}]}}

用户："提取计算机相关职位"
文档：...
输出：{"intent":"extract_jobs","params":{}}

用户："总结这份报告，不超过200字"
输出：{"intent":"summary","params":{"length":"200字"}}

用户："删除第二段"
输出：{"intent":"document_operation","params":{"operation":"删除","details":"第二段"}}

用户："帮我填写表格，使用模板文件C:\\templates\\template.xlsx"
输出：{"intent":"fill_table","params":{"template_path":"C:\\templates\\template.xlsx"}}

用户："批量处理所有文档"
输出：{"intent":"batch_process","params":{}}

用户："融合这份文档和之前的数据分析结果"
输出：{"intent":"data_fusion","params":{}}
)";
    QString userPrompt = QString("用户指令：%1\n\n文档内容：%2")
                             .arg(instruction)
                             .arg(m_currentFileText);

    m_currentRequestType = RequestIntentParsing;
    ui->statusbar->showMessage("正在处理您的指令...");
    m_apiClient->sendChat(systemPrompt, userPrompt);
}

void MainWindow::handleIntent(const QString &intent, const QJsonObject &params)
{
    if (intent == "extract") {
        QJsonArray fields = params["fields"].toArray();
        if (fields.isEmpty()) {
            QMessageBox::information(this, "提示", "将使用智能分析自动提取关键信息。");
            intelligentAnalyze();
        } else {
            startExtractionWithFields(fields);
        }
    }
    else if (intent == "extract_structured") {
        // 提取结构化数据
        intelligentAnalyze();
    }
    else if (intent == "question") {
        QString question = params["question"].toString();
        if (question.isEmpty()) {
            QMessageBox::warning(this, "提示", "未能从指令中解析出问题，请重试。");
        } else {
            askDocumentQuestion(question);
        }
    }
    else if (intent == "summary") {
        summarizeDocument();
    }
    else if (intent == "document_operation") {
        QString operation = params["operation"].toString();
        QString details = params["details"].toString();
        if (operation.isEmpty()) {
            QMessageBox::warning(this, "提示", "未能从指令中解析出操作，请重试。");
        } else {
            QString fullOperation = operation;
            if (!details.isEmpty()) {
                fullOperation += " " + details;
            }
            handleDocumentCommand(fullOperation);
        }
    }
    else if (intent == "fill_table") {
        QString templatePath = params["template_path"].toString();
        if (templatePath.isEmpty()) {
            handleFillTable("");
        } else {
            handleFillTableWithTemplate(templatePath);
        }
    }
    else if (intent == "generate_report_conclusion") {
        generateReportConclusion();
    }
    else if (intent == "extract_jobs") {
        generateJobTable(params);
    }
    else if (intent == "batch_process") {
        // 批量处理功能
        QMessageBox::information(this, "提示", "批量处理功能正在开发中，敬请期待！");
    }
    else if (intent == "data_fusion") {
        // 数据融合功能
        QMessageBox::information(this, "提示", "数据融合功能正在开发中，敬请期待！");
    }
    else {
        QMessageBox::warning(this, "提示", "未能识别的指令意图，请重新输入。");
    }
}

// ====================== 提取相关（字段排序缓存优化） ======================
void MainWindow::startExtractionWithFields(const QJsonArray &fields)
{
    m_currentFields = fields;
    updateTableFromFields(fields);
    sendExtractionRequest(fields);
}

void MainWindow::sendExtractionRequest(const QJsonArray &fields)
{
    // 对字段数组排序，使顺序不影响缓存键
    // 转换为 QVector<QJsonValue> 以便排序
    QVector<QJsonValue> vec;
    vec.reserve(fields.size());
    for (const QJsonValue &v : fields) {
        vec.append(v);
    }
    std::sort(vec.begin(), vec.end(),
              [](const QJsonValue &a, const QJsonValue &b) {
                  QString keyA = a.toObject()["key"].toString();
                  QString keyB = b.toObject()["key"].toString();
                  return keyA < keyB;
              });
    // 重新构造 QJsonArray
    QJsonArray sortedFields;
    for (const QJsonValue &v : vec) {
        sortedFields.append(v);
    }

    QString docHash = QCryptographicHash::hash(m_currentFileText.toUtf8(), QCryptographicHash::Md5).toHex();
    QString queryHash = QCryptographicHash::hash(QJsonDocument(sortedFields).toJson(), QCryptographicHash::Md5).toHex();
    QString cached = DatabaseManager::instance().getCachedResponse(docHash, queryHash);
    if (!cached.isEmpty()) {
        qDebug() << "Using cached extraction result";
        onChatSuccess(cached);
        return;
    }

    QString systemPrompt = "你是一个文档信息提取助手。根据提供的文档内容，按照给定的字段列表，输出JSON格式的结果。只输出JSON，不要有其他文字。";
    QJsonObject userObj;
    userObj["document"] = m_currentFileText;
    userObj["fields"] = sortedFields;
    QString userPrompt = QJsonDocument(userObj).toJson(QJsonDocument::Compact);

    m_currentRequestType = RequestExtractData;
    ui->statusbar->showMessage("正在提取信息...");
    m_apiClient->sendChat(systemPrompt, userPrompt);
}

// ====================== 问答与摘要 ======================
void MainWindow::askDocumentQuestion(const QString &question)
{
    QString docHash = QCryptographicHash::hash(m_currentFileText.toUtf8(), QCryptographicHash::Md5).toHex();
    QString queryHash = QCryptographicHash::hash(question.toUtf8(), QCryptographicHash::Md5).toHex();
    QString cached = DatabaseManager::instance().getCachedResponse(docHash, queryHash);
    if (!cached.isEmpty()) {
        onChatSuccess(cached);
        return;
    }

    QString systemPrompt = "你是一个文档问答助手。根据提供的文档内容，回答用户的问题。回答应简洁准确。";
    QJsonObject userObj;
    userObj["document"] = m_currentFileText;
    userObj["question"] = question;
    QString userPrompt = QJsonDocument(userObj).toJson(QJsonDocument::Compact);

    m_currentRequestType = RequestQuestion;
    ui->statusbar->showMessage("正在回答您的问题...");
    m_apiClient->sendChat(systemPrompt, userPrompt);
}

void MainWindow::summarizeDocument()
{
    QString docHash = QCryptographicHash::hash(m_currentFileText.toUtf8(), QCryptographicHash::Md5).toHex();
    QString queryHash = QCryptographicHash::hash("summary", QCryptographicHash::Md5).toHex();
    QString cached = DatabaseManager::instance().getCachedResponse(docHash, queryHash);
    if (!cached.isEmpty()) {
        onChatSuccess(cached);
        return;
    }

    QString systemPrompt = "你是一个文档摘要助手。请根据提供的文档内容，生成一段简洁的摘要。";
    QString userPrompt = m_currentFileText;

    m_currentRequestType = RequestSummary;
    ui->statusbar->showMessage("正在生成摘要...");
    m_apiClient->sendChat(systemPrompt, userPrompt);
}

// ====================== 报告结论生成 ======================
void MainWindow::generateReportConclusion()
{
    if (m_currentFileText.isEmpty()) {
        QMessageBox::warning(this, "警告", "请先选择报告文件");
        return;
    }

    QString docHash = QCryptographicHash::hash(m_currentFileText.toUtf8(), QCryptographicHash::Md5).toHex();
    QString queryHash = QCryptographicHash::hash("report_conclusion", QCryptographicHash::Md5).toHex();
    QString cached = DatabaseManager::instance().getCachedResponse(docHash, queryHash);
    if (!cached.isEmpty()) {
        onChatSuccess(cached);
        return;
    }

    QString systemPrompt = R"(
你是一个专业的报告分析助手。请根据提供的报告内容，生成一份结构化的结论摘要。
输出格式要求为JSON：
{
    "summary": "整体摘要（50字以内）",
    "key_points": ["关键点1", "关键点2", "关键点3"],
    "conclusion": "最终结论（100字以内）",
    "recommendations": ["建议1", "建议2"]
}
)";

    m_currentRequestType = RequestReportConclusion;
    ui->statusbar->showMessage("正在生成报告结论...");
    m_apiClient->sendChat(systemPrompt, m_currentFileText);
}

// ====================== 岗位信息提取与表格生成 ======================
void MainWindow::generateJobTable(const QJsonObject &params)
{
    if (m_currentFileText.isEmpty()) {
        QMessageBox::warning(this, "警告", "请先选择包含岗位信息的文档");
        return;
    }

    QString templatePath = params["template_path"].toString();
    QJsonArray fields = params["fields"].toArray();

    if (templatePath.isEmpty() && fields.isEmpty()) {
        templatePath = QFileDialog::getOpenFileName(this, "选择表格模板（可选）", "",
                                                    "Excel文件 (*.xlsx);;CSV文件 (*.csv);;所有文件 (*.*)");
    }

    if (!templatePath.isEmpty()) {
        m_pendingTemplatePath = templatePath;
    } else {
        m_pendingTemplatePath.clear();
    }

    QString docHash = QCryptographicHash::hash(m_currentFileText.toUtf8(), QCryptographicHash::Md5).toHex();
    QString queryHash = QCryptographicHash::hash(templatePath.toUtf8(), QCryptographicHash::Md5).toHex();
    QString cached = DatabaseManager::instance().getCachedResponse(docHash, queryHash);
    if (!cached.isEmpty()) {
        onChatSuccess(cached);
        return;
    }

    QString systemPrompt = R"(
你是一个专业的信息提取助手。请根据提供的文档内容，提取其中关于计算机相关岗位的信息。
如果文档中包含明确的岗位描述，请按照以下JSON格式输出一个数组：
{
    "jobs": [
        {
            "title": "岗位名称",
            "company": "公司名称（如果有）",
            "location": "工作地点（如果有）",
            "salary_range": "薪资范围（如果有）",
            "requirements": ["要求1", "要求2"],
            "description": "岗位描述摘要"
        }
    ]
}
如果文档中没有明确的岗位信息，但包含与岗位相关的技能、职责等描述，请合理推断并生成至少一个岗位条目。
如果没有找到任何与岗位相关的信息，则输出 {"jobs": []}
)";

    m_currentRequestType = RequestJobExtraction;
    ui->statusbar->showMessage("正在提取岗位信息...");
    m_apiClient->sendChat(systemPrompt, m_currentFileText);
}

void MainWindow::handleFillTableWithTemplate(const QString &templatePath)
{
    if (templatePath.isEmpty()) {
        QMessageBox::warning(this, "警告", "未指定模板文件路径");
        return;
    }
    if (m_extractedData.isEmpty()) {
        QMessageBox::warning(this, "警告", "请先抽取数据");
        return;
    }
    m_currentTemplatePath = templatePath;
    onFillTableClicked();
}

// ====================== API 回调（优化意图解析分支） ======================
void MainWindow::onChatSuccess(const QString &content)
{
    // 显式按请求类型判断，避免按钮状态误判为“融合分析”
    if (m_currentRequestType == RequestMergeAnalysis) {
        // 显示融合分析结果
        displayMergedDataInTable(content);
        ui->statusbar->showMessage("智能融合分析完成", 3000);
        ui->btnIntelligentMerge->setEnabled(true);
        ui->btnStop->setEnabled(false);
        m_currentRequestType = RequestNone;
        return;
    }
    
    if (m_currentRequestType == RequestSmartAnalyze) {
        // 确保表格有正确的列数
        if (ui->tableResult->columnCount() != 1) {
            ui->tableResult->clear();
            ui->tableResult->setColumnCount(1);
            ui->tableResult->setHorizontalHeaderLabels({"文档分析结果"});
        }
        
        // 获取当前表格的行数
        int currentRow = ui->tableResult->rowCount();
        
        // 分割内容为文档名和文档概括
        QStringList lines = content.split("\n", Qt::SkipEmptyParts);
        if (!lines.isEmpty()) {
            // 文档名
            QString docName = lines.first();
            
            // 增加两行（文档名和文档概括）
            ui->tableResult->setRowCount(currentRow + 2);
            
            // 文档名行
            QTableWidgetItem *nameItem = new QTableWidgetItem("文档名: " + docName);
            nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
            nameItem->setTextAlignment(Qt::AlignTop | Qt::AlignLeft);
            ui->tableResult->setItem(currentRow, 0, nameItem);
            
            // 文档概括行
            QString summary = lines.mid(1).join("\n");
            QTableWidgetItem *summaryItem = new QTableWidgetItem(summary);
            summaryItem->setFlags(summaryItem->flags() & ~Qt::ItemIsEditable);
            summaryItem->setTextAlignment(Qt::AlignTop | Qt::AlignLeft);
            // 设置文本换行
            summaryItem->setText(summary);
            ui->tableResult->setItem(currentRow + 1, 0, summaryItem);
            
            // 自动调整行高
            ui->tableResult->resizeRowToContents(currentRow);
            ui->tableResult->resizeRowToContents(currentRow + 1);
            // 自动调整列宽，使其适应内容
            ui->tableResult->horizontalHeader()->setStretchLastSection(true);
        } else {
            // 如果内容为空，显示提示信息
            ui->tableResult->setRowCount(currentRow + 1);
            QTableWidgetItem *item = new QTableWidgetItem("分析结果为空");
            item->setFlags(item->flags() & ~Qt::ItemIsEditable);
            item->setTextAlignment(Qt::AlignTop | Qt::AlignLeft);
            ui->tableResult->setItem(currentRow, 0, item);
            // 自动调整行高
            ui->tableResult->resizeRowToContents(currentRow);
            // 自动调整列宽
            ui->tableResult->horizontalHeader()->setStretchLastSection(true);
        }

        // 缓存分析结果
        QString docHash = QCryptographicHash::hash(m_currentFileText.toUtf8(), QCryptographicHash::Md5).toHex();
        QString queryHash = QCryptographicHash::hash("intelligent_analysis", QCryptographicHash::Md5).toHex();
        DatabaseManager::instance().saveCachedResponse(docHash, queryHash, content);

        ui->statusbar->showMessage("分析完成", 3000);
        ui->btnStop->setEnabled(false);
        ui->btnIntelligent->setEnabled(true);
        ui->btnFillTable->setEnabled(false);
        ui->btnExport->setEnabled(false);
        m_currentRequestType = RequestNone;

        // 如果是批量处理模式，处理下一个文档
        if (m_batchCurrentIndex < m_batchFilePaths.size()) {
            m_batchSuccessCount++;
            m_batchCurrentIndex++;
            // 延迟处理下一个文档，让用户有时间查看当前结果
            QTimer::singleShot(1000, this, &MainWindow::processNextAnalysisDocument);
        }
        return;
    }
    else if (m_currentRequestType == RequestIntentParsing) {
        int start = content.indexOf('{');
        int end = content.lastIndexOf('}');
        if (start != -1 && end != -1) {
            QString jsonStr = content.mid(start, end - start + 1);
            QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
            if (doc.isObject()) {
                QJsonObject obj = doc.object();
                QString intent = obj.value("intent").toString();
                QJsonObject params = obj.value("params").toObject();
                if (!intent.isEmpty()) {
                    m_currentRequestType = RequestNone;
                    ui->btnStop->setEnabled(false);
                    ui->btnIntelligent->setEnabled(true);
                    handleIntent(intent, params);
                    return;
                }
            }
        }
        ui->statusbar->showMessage("意图解析失败，请重试", 3000);
        QMessageBox::warning(this, "错误", "未能解析指令意图，返回内容：" + content);
        ui->btnStop->setEnabled(false);
        ui->btnIntelligent->setEnabled(true);
        m_currentRequestType = RequestNone;
        return;
    }
    else if (m_currentRequestType == RequestExtractFields) {
        int start = content.indexOf('[');
        int end = content.lastIndexOf(']');
        if (start != -1 && end != -1) {
            QString jsonStr = content.mid(start, end - start + 1);
            QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
            if (doc.isArray()) {
                QJsonArray fields = doc.array();
                m_currentFields = fields;
                updateTableFromFields(fields);
                ui->statusbar->showMessage("字段解析完成，点击“开始抽取”执行提取", 3000);
                ui->btnStop->setEnabled(false);
                ui->btnIntelligent->setEnabled(true);
                return;
            }
        }
        ui->statusbar->showMessage("字段解析失败，请手动输入字段", 3000);
        QMessageBox::warning(this, "错误", "未能从指令中解析出字段列表\n返回内容：" + content);
        m_currentRequestType = RequestNone;
        return;
    }
    else if (m_currentRequestType == RequestExtractData)
    {
        int start = content.indexOf('{');
        int end = content.lastIndexOf('}');
        if (start != -1 && end != -1)
        {
            QString jsonStr = content.mid(start, end - start + 1);
            QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
            if (doc.isObject())
            {
                QJsonObject result = doc.object();
                m_extractedData = result;
                displayExtractedDataInTable(result);
                DatabaseManager::instance().insertExtractedData(m_currentDocId, result);

                QString docHash = QCryptographicHash::hash(m_currentFileText.toUtf8(), QCryptographicHash::Md5).toHex();
                QString queryHash = QCryptographicHash::hash(QJsonDocument(m_currentFields).toJson(), QCryptographicHash::Md5).toHex();
                DatabaseManager::instance().saveCachedResponse(docHash, queryHash, content);

                ui->statusbar->showMessage("提取完成", 3000);
                ui->btnStop->setEnabled(false);
                ui->btnIntelligent->setEnabled(true);
                ui->btnFillTable->setEnabled(true);
                ui->btnExport->setEnabled(true);
                m_currentRequestType = RequestNone;
                return;
            }
        }
        ui->statusbar->showMessage("提取结果解析失败", 3000);
        QMessageBox::warning(this, "错误", "大模型返回格式不正确：" + content);
        ui->btnStop->setEnabled(false);
        ui->btnIntelligent->setEnabled(true);
        m_currentRequestType = RequestNone;
        return;
    }
    else if (m_currentRequestType == RequestQuestion) {
        QString docHash = QCryptographicHash::hash(m_currentFileText.toUtf8(), QCryptographicHash::Md5).toHex();
        QString queryHash = QCryptographicHash::hash(ui->lineNLCommand->text().toUtf8(), QCryptographicHash::Md5).toHex();
        DatabaseManager::instance().saveCachedResponse(docHash, queryHash, content);
        QMessageBox::information(this, "回答", content);
        ui->statusbar->showMessage("问答完成", 3000);
        ui->btnStop->setEnabled(false);
        ui->btnIntelligent->setEnabled(true);
        m_currentRequestType = RequestNone;
        return;
    }
    else if (m_currentRequestType == RequestSummary) {
        QString docHash = QCryptographicHash::hash(m_currentFileText.toUtf8(), QCryptographicHash::Md5).toHex();
        QString queryHash = QCryptographicHash::hash("summary", QCryptographicHash::Md5).toHex();
        DatabaseManager::instance().saveCachedResponse(docHash, queryHash, content);
        QMessageBox::information(this, "文档摘要", content);
        ui->statusbar->showMessage("摘要生成完成", 3000);
        ui->btnStop->setEnabled(false);
        ui->btnIntelligent->setEnabled(true);
        m_currentRequestType = RequestNone;
        return;
    }
    else if (m_currentRequestType == RequestReportConclusion) {
        QString docHash = QCryptographicHash::hash(m_currentFileText.toUtf8(), QCryptographicHash::Md5).toHex();
        QString queryHash = QCryptographicHash::hash("report_conclusion", QCryptographicHash::Md5).toHex();
        DatabaseManager::instance().saveCachedResponse(docHash, queryHash, content);
        int start = content.indexOf('{');
        int end = content.lastIndexOf('}');
        if (start != -1 && end != -1) {
            QString jsonStr = content.mid(start, end - start + 1);
            QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
            if (doc.isObject()) {
                QJsonObject result = doc.object();
                QString summary = result["summary"].toString();
                QJsonArray keyPoints = result["key_points"].toArray();
                QString conclusion = result["conclusion"].toString();
                QJsonArray recommendations = result["recommendations"].toArray();

                QString display = QString("【摘要】\n%1\n\n【关键点】\n").arg(summary);
                for (const QJsonValue &point : keyPoints) {
                    display += QString("• %1\n").arg(point.toString());
                }
                display += QString("\n【结论】\n%1\n").arg(conclusion);
                if (!recommendations.isEmpty()) {
                    display += "\n【建议】\n";
                    for (const QJsonValue &rec : recommendations) {
                        display += QString("• %1\n").arg(rec.toString());
                    }
                }
                QMessageBox::information(this, "报告结论", display);
                ui->statusbar->showMessage("报告结论生成完成", 3000);
            } else {
                QMessageBox::information(this, "报告结论", content);
            }
        } else {
            QMessageBox::information(this, "报告结论", content);
        }
        ui->btnStop->setEnabled(false);
        ui->btnIntelligent->setEnabled(true);
        m_currentRequestType = RequestNone;
        return;
    }
    else if (m_currentRequestType == RequestJobExtraction) {
        QString docHash = QCryptographicHash::hash(m_currentFileText.toUtf8(), QCryptographicHash::Md5).toHex();
        QString queryHash = QCryptographicHash::hash(m_pendingTemplatePath.toUtf8(), QCryptographicHash::Md5).toHex();
        DatabaseManager::instance().saveCachedResponse(docHash, queryHash, content);
        int start = content.indexOf('[');
        int end = content.lastIndexOf(']');
        if (start != -1 && end != -1) {
            QString jsonStr = content.mid(start, end - start + 1);
            QJsonDocument doc = QJsonDocument::fromJson(jsonStr.toUtf8());
            if (doc.isArray()) {
                QJsonArray jobs = doc.array();
                if (jobs.isEmpty()) {
                    QMessageBox::information(this, "岗位信息", "未从文档中提取到岗位信息。");
                    ui->statusbar->showMessage("未提取到岗位信息", 3000);
                    m_currentRequestType = RequestNone;
                    return;
                }

                if (!m_pendingTemplatePath.isEmpty()) {
                    double accuracy = 0.0;
                    QString filledPath = TableFiller::generateTableFromTemplate(m_pendingTemplatePath, jobs, accuracy);
                    if (!filledPath.isEmpty()) {
                        QMessageBox::information(this, "表格生成成功",
                                                 QString("岗位信息表已生成：%1\n准确率：%2%").arg(filledPath).arg(accuracy * 100, 0, 'f', 2));
                        ui->statusbar->showMessage("岗位表格生成成功", 5000);
                    } else {
                        QMessageBox::warning(this, "错误", "表格生成失败，请检查模板文件格式。");
                    }
                } else {
                    QString display = "【提取的岗位信息】\n";
                    for (const QJsonValue &jobVal : jobs) {
                        QJsonObject job = jobVal.toObject();
                        display += QString("\n• 岗位：%1\n").arg(job["title"].toString());
                        if (job.contains("company") && !job["company"].toString().isEmpty())
                            display += QString("  公司：%1\n").arg(job["company"].toString());
                        if (job.contains("location") && !job["location"].toString().isEmpty())
                            display += QString("  地点：%1\n").arg(job["location"].toString());
                        if (job.contains("salary_range") && !job["salary_range"].toString().isEmpty())
                            display += QString("  薪资：%1\n").arg(job["salary_range"].toString());
                        if (job.contains("requirements") && job["requirements"].isArray()) {
                            QJsonArray reqs = job["requirements"].toArray();
                            if (!reqs.isEmpty()) {
                                display += "  要求：";
                                QStringList reqList;
                                for (const QJsonValue &req : reqs) {
                                    reqList << req.toString();
                                }
                                display += reqList.join("；") + "\n";
                            }
                        }
                        if (job.contains("description") && !job["description"].toString().isEmpty())
                            display += QString("  描述：%1\n").arg(job["description"].toString());
                    }
                    QMessageBox::information(this, "岗位信息", display);
                    ui->statusbar->showMessage("岗位信息提取完成", 3000);
                }
            } else {
                QMessageBox::warning(this, "错误", "提取的岗位信息格式不正确。");
            }
        } else {
            QMessageBox::warning(this, "错误", "未能从模型返回中提取岗位信息。");
        }
        ui->btnStop->setEnabled(false);
        ui->btnIntelligent->setEnabled(true);
        m_currentRequestType = RequestNone;
        return;
    }

    m_currentRequestType = RequestNone;
}

void MainWindow::onApiError(const QString &error)
{
    ui->statusbar->showMessage("API错误: " + error, 5000);
    QMessageBox::critical(this, "错误", error);
    ui->btnStop->setEnabled(false);
    ui->btnIntelligent->setEnabled(true);
    ui->btnIntelligentMerge->setEnabled(true);
    m_currentRequestType = RequestNone;
}

// ====================== UI 辅助 ======================
void MainWindow::updateTableFromFields(const QJsonArray &fields)
{
    ui->tableResult->clear();
    ui->tableResult->setColumnCount(fields.size());
    QStringList headers;
    for (int i = 0; i < fields.size(); ++i) {
        QJsonObject field = fields[i].toObject();
        headers << field.value("desc").toString();
    }
    ui->tableResult->setHorizontalHeaderLabels(headers);
    ui->tableResult->setRowCount(1);
}

void MainWindow::updateTableFromData(const QJsonObject &data)
{
    ui->tableResult->setRowCount(1);
    for (int i = 0; i < m_currentFields.size(); ++i) {
        QJsonObject field = m_currentFields[i].toObject();
        QString key = field.value("key").toString();
        QJsonValue value = data.value(key);
        QString display = value.isString() ? value.toString() : QJsonDocument(value.toObject()).toJson();
        QTableWidgetItem *item = new QTableWidgetItem(display);
        item->setFlags(item->flags() | Qt::ItemIsEditable);
        ui->tableResult->setItem(0, i, item);
    }
    ui->tableResult->resizeColumnsToContents();
}



void MainWindow::onExportClicked()
{
    if (m_currentUserId == -1) {
        QMessageBox::warning(this, "警告", "请先登录");
        return;
    }

    if (m_extractedData.isEmpty()) {
        QMessageBox::warning(this, "警告", "没有可导出的数据");
        return;
    }

    QString fileName = QFileDialog::getSaveFileName(this, "导出数据", "", "JSON文件 (*.json);;CSV文件 (*.csv)");
    if (fileName.isEmpty()) return;

    if (fileName.endsWith(".json", Qt::CaseInsensitive)) {
        QFile file(fileName);
        if (file.open(QIODevice::WriteOnly)) {
            QJsonDocument doc(m_extractedData);
            file.write(doc.toJson());
            file.close();
            QMessageBox::information(this, "成功", "数据已导出为JSON");
        } else {
            QMessageBox::warning(this, "错误", "无法写入文件");
        }
    } else if (fileName.endsWith(".csv", Qt::CaseInsensitive)) {
        QFile file(fileName);
        if (file.open(QIODevice::WriteOnly)) {
            QTextStream out(&file);
            QStringList headers;
            for (auto it = m_extractedData.begin(); it != m_extractedData.end(); ++it)
                headers << it.key();
            out << headers.join(",") << "\n";
            QStringList values;
            for (const QString &key : headers)
                values << m_extractedData[key].toString();
            out << values.join(",") << "\n";
            file.close();
            QMessageBox::information(this, "成功", "数据已导出为CSV");
        } else {
            QMessageBox::warning(this, "错误", "无法写入文件");
        }
    }
}

void MainWindow::onApiConfigActionTriggered()
{
    ApiConfigDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        m_apiClient->setApiKey(dialog.apiKey());
        m_apiClient->setModel(dialog.model());
        m_apiClient->setUrl(dialog.baseUrl());
        saveSettings();
    }
}

void MainWindow::onGuideClicked()
{
    GuideDialog dialog(this);
    dialog.exec();
}

void MainWindow::onStopClicked()
{
    m_apiClient->stopRequest();
    m_currentRequestType = RequestNone;
    ui->btnStop->setEnabled(false);
    ui->btnIntelligent->setEnabled(true);
    ui->btnFillTable->setEnabled(false);
    ui->btnExport->setEnabled(false);
    ui->statusbar->showMessage("处理已停止", 3000);
}

void MainWindow::handleDocumentCommand(const QString &command)
{
    if (m_currentUserId == -1) {
        QMessageBox::warning(this, "警告", "请先登录");
        return;
    }

    if (m_currentFilePath.isEmpty()) {
        QMessageBox::warning(this, "警告", "请先选择文档");
        return;
    }

    ui->statusbar->showMessage("正在执行文档操作...");
    QString result = DocumentOperator::executeCommand(m_currentFilePath, command);
    ui->statusbar->showMessage(result, 3000);
    QMessageBox::information(this, "操作结果", result);
}

void MainWindow::handleFillTable(const QString &instruction)
{
    if (m_currentUserId == -1) {
        QMessageBox::warning(this, "警告", "请先登录");
        return;
    }

    Q_UNUSED(instruction);
    if (m_currentTemplatePath.isEmpty()) {
        QString templatePath = QFileDialog::getOpenFileName(this, "选择模板表格", "",
                                                            "表格文件 (*.xlsx *.csv);;所有文件 (*.*)");
        if (templatePath.isEmpty()) return;
        m_currentTemplatePath = templatePath;
    }

    if (m_extractedData.isEmpty()) {
        QMessageBox::warning(this, "警告", "请先抽取数据");
        return;
    }

    double accuracy = 0.0;
    QElapsedTimer timer;
    timer.start();
    QString filledPath = TableFiller::fill(m_currentTemplatePath, m_extractedData, accuracy);
    qint64 elapsed = timer.elapsed();
    if (filledPath.isEmpty()) {
        QMessageBox::warning(this, "错误", "表格填写失败");
        return;
    }

    QString msg = QString("表格填写完成！\n准确率：%1%\n耗时：%2毫秒\n保存至：%3")
                      .arg(accuracy * 100, 0, 'f', 2)
                      .arg(elapsed)
                      .arg(filledPath);
    QMessageBox::information(this, "填写结果", msg);
    ui->statusbar->showMessage(msg, 5000);
    DatabaseManager::instance().insertFillRecord(0, m_currentDocId, m_extractedData);
}

void MainWindow::onFillTableClicked()
{
    handleFillTable("");
}

void MainWindow::onViewHistoryClicked()
{
    showHistoryDialog();
}



void MainWindow::onRefreshListClicked()
{
    refreshDocumentList();
}

void MainWindow::onDeleteFileClicked()
{
    if (m_currentUserId == -1) {
        QMessageBox::warning(this, "警告", "请先登录");
        return;
    }

    QList<QListWidgetItem *> selectedItems = ui->listDocuments->selectedItems();
    if (selectedItems.isEmpty()) {
        QMessageBox::warning(this, "警告", "请选择要删除的文档");
        return;
    }

    if (QMessageBox::question(this, "确认删除", QString("确定要删除选中的 %1 个文档吗？").arg(selectedItems.size()),
                              QMessageBox::Yes | QMessageBox::No) == QMessageBox::No) {
        return;
    }

    int deletedCount = 0;
    for (QListWidgetItem *item : selectedItems) {
        QString filePath = item->data(Qt::UserRole).toString();
        // 从数据库中删除文档
        QJsonArray docs = DatabaseManager::instance().getAllDocuments(m_currentUserId);
        for (const QJsonValue &val : docs) {
            QJsonObject doc = val.toObject();
            if (doc["file_path"].toString() == filePath) {
                int docId = doc["id"].toInt();
                if (DatabaseManager::instance().deleteDocument(docId)) {
                    deletedCount++;
                }
                break;
            }
        }
    }

    // 刷新文档列表
    refreshDocumentList();
    ui->statusbar->showMessage(QString("成功删除 %1 个文档").arg(deletedCount), 3000);
}

void MainWindow::onIntelligentMergeClicked()
{
    if (m_currentUserId == -1) {
        QMessageBox::warning(this, "警告", "请先登录");
        return;
    }

    // 从文件列表中获取选中的文件
    QList<QListWidgetItem *> selectedItems = ui->listDocuments->selectedItems();
    if (selectedItems.isEmpty()) {
        QMessageBox::warning(this, "警告", "请在文件列表中选择要融合分析的文档");
        return;
    }

    if (selectedItems.size() < 2) {
        QMessageBox::warning(this, "警告", "请至少选择两个文档进行融合分析");
        return;
    }

    // 收集选中的文档路径和内容
    QStringList filePaths;
    QStringList fileNames;
    QStringList fileContents;
    
    for (QListWidgetItem *item : selectedItems) {
        QString filePath = item->data(Qt::UserRole).toString();
        filePaths << filePath;
        fileNames << QFileInfo(filePath).fileName();
        
        // 读取文件内容
        QString content = readFileContent(filePath);
        if (content.isEmpty()) {
            QMessageBox::warning(this, "错误", QString("无法读取文件 %1").arg(filePath));
            return;
        }
        fileContents << content;
    }

    QString firstBaseName = QFileInfo(fileNames.first()).completeBaseName().trimmed();
    if (firstBaseName.isEmpty()) firstBaseName = QStringLiteral("文档");
    if (fileNames.size() > 1) {
        m_lastMergeReportTitle = QStringLiteral("%1等%2份文档融合分析报告")
                                     .arg(firstBaseName)
                                     .arg(fileNames.size());
    } else {
        m_lastMergeReportTitle = QStringLiteral("%1融合分析报告").arg(firstBaseName);
    }

    // 构建系统提示和用户提示
    QString systemPrompt = R"(
你是一个智能文档融合分析专家。请对多个文档进行综合分析，输出一份融合后的结构化报告，包含以下部分：

1. 数据对比表
将所有文档中相同字段的值进行并列对比
例如：对比多份合同中的"甲方"、"乙方"、"金额"、"签署日期"等字段

2. 差异分析
自动识别并标注文档之间的差异点
例如：金额变化、条款变更、时间差异等

3. 趋势/变化总结
基于多份文档（时间序列）总结数据变化趋势
例如：预算逐年增长、人员规模扩大等

4. 融合结论
综合所有信息后生成的最终结论或建议
例如：合同变更建议、项目进展总结、风险提示等

请以结构化的方式输出结果，包含表格和文字说明，便于在表格中展示。
)";

    QString userPrompt = "请对以下文档进行融合分析：\n";
    for (int i = 0; i < fileNames.size(); i++) {
        userPrompt += QString("文档 %1: %2\n内容：\n%3\n\n").arg(i+1).arg(fileNames[i]).arg(fileContents[i]);
    }

    // 开始分析
    m_currentRequestType = RequestMergeAnalysis;
    ui->btnIntelligentMerge->setEnabled(false);
    ui->btnStop->setEnabled(true);
    ui->statusbar->showMessage("正在进行智能融合分析...");

    // 发送API请求
    m_apiClient->sendChat(systemPrompt, userPrompt);
}

void MainWindow::displayMergedDataInTable(const QString &response)
{
    // 追加模式：保留之前智能分析结果，不覆盖已有行
    if (ui->tableResult->columnCount() != 1) {
        ui->tableResult->setColumnCount(1);
    }
    ui->tableResult->setHorizontalHeaderLabels({"文档分析结果"});

    int currentRow = ui->tableResult->rowCount();
    ui->tableResult->setRowCount(currentRow + 2);

    const QString mergeTitle = m_lastMergeReportTitle.trimmed().isEmpty()
                                   ? QStringLiteral("融合分析报告")
                                   : m_lastMergeReportTitle.trimmed();
    QTableWidgetItem *nameItem = new QTableWidgetItem(QStringLiteral("文档名: %1").arg(mergeTitle));
    nameItem->setFlags(nameItem->flags() & ~Qt::ItemIsEditable);
    nameItem->setTextAlignment(Qt::AlignTop | Qt::AlignLeft);
    ui->tableResult->setItem(currentRow, 0, nameItem);

    QTableWidgetItem *summaryItem = new QTableWidgetItem(response);
    summaryItem->setFlags(summaryItem->flags() & ~Qt::ItemIsEditable);
    summaryItem->setTextAlignment(Qt::AlignTop | Qt::AlignLeft);
    ui->tableResult->setItem(currentRow + 1, 0, summaryItem);

    ui->tableResult->resizeRowToContents(currentRow);
    ui->tableResult->resizeRowToContents(currentRow + 1);
    ui->tableResult->horizontalHeader()->setStretchLastSection(true);
    ui->btnExport->setEnabled(true);
}



void MainWindow::refreshDocumentList()
{
    if (m_currentUserId == -1) {
        ui->listDocuments->clear();
        return;
    }

    ui->listDocuments->clear();
    QJsonArray docs = DatabaseManager::instance().getAllDocuments(m_currentUserId);
    for (const QJsonValue &val : docs) {
        QJsonObject doc = val.toObject();
        QString filePath = doc["file_path"].toString();
        QFileInfo fileInfo(filePath);
        QString fileName = fileInfo.fileName();
        QListWidgetItem *item = new QListWidgetItem(fileName);
        item->setData(Qt::UserRole, filePath);
        ui->listDocuments->addItem(item);
    }
}

void MainWindow::showHistoryDialog()
{
    if (m_currentUserId == -1) {
        QMessageBox::warning(this, "警告", "请先登录");
        return;
    }

    QDialog *dialog = new QDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("历史记录");
    dialog->resize(860, 520);

    QVBoxLayout *layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(12);

    QLabel *title = new QLabel(QStringLiteral("提取历史（extracted_data）"), dialog);
    title->setStyleSheet("font-size: 16px; font-weight: 650; color: #111827;");
    layout->addWidget(title);

    QLineEdit *searchEdit = new QLineEdit(dialog);
    searchEdit->setPlaceholderText(QStringLiteral("搜索：文件名 / 字段 / 值 / 时间"));
    searchEdit->setClearButtonEnabled(true);
    searchEdit->setStyleSheet(
        "QLineEdit { padding: 8px 10px; border: 1px solid rgba(17,24,39,0.12); border-radius: 10px; background: #fff; }"
        "QLineEdit:focus { border-color: rgba(59,130,246,0.45); }"
    );
    layout->addWidget(searchEdit);

    QTableWidget *table = new QTableWidget(dialog);
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels({QStringLiteral("文件名"), QStringLiteral("字段"), QStringLiteral("值"), QStringLiteral("时间")});
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->setVisible(false);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->setStyleSheet(
        "QTableWidget { background: white; border: 1px solid rgba(17,24,39,0.08); border-radius: 12px; }"
        "QHeaderView::section { background: #f8fafc; padding: 8px; border: none; font-weight: 600; }"
        "QTableWidget::item { padding: 6px 8px; }"
    );

    const QJsonArray rows = DatabaseManager::instance().getAllExtractedData();
    table->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        const QJsonObject r = rows[i].toObject();
        const QString fileName = QFileInfo(r.value("file_path").toString()).fileName();
        table->setItem(i, 0, new QTableWidgetItem(fileName));
        table->setItem(i, 1, new QTableWidgetItem(r.value("field_key").toString()));
        table->setItem(i, 2, new QTableWidgetItem(r.value("field_value").toString()));
        table->setItem(i, 3, new QTableWidgetItem(r.value("extract_time").toString()));
    }
    table->resizeColumnsToContents();
    table->setColumnWidth(0, qMax(220, table->columnWidth(0)));
    layout->addWidget(table, 1);

    // 实时过滤（文件名/字段/值/时间）
    connect(searchEdit, &QLineEdit::textChanged, dialog, [table](const QString &text) {
        const QString key = text.trimmed();
        for (int row = 0; row < table->rowCount(); ++row) {
            bool matched = key.isEmpty();
            if (!matched) {
                for (int col = 0; col < table->columnCount(); ++col) {
                    QTableWidgetItem *it = table->item(row, col);
                    if (it && it->text().contains(key, Qt::CaseInsensitive)) {
                        matched = true;
                        break;
                    }
                }
            }
            table->setRowHidden(row, !matched);
        }
    });

    QHBoxLayout *btnRow = new QHBoxLayout();
    btnRow->addStretch();
    QPushButton *clearBtn = new QPushButton("清空", dialog);
    QPushButton *closeBtn = new QPushButton("关闭", dialog);
    clearBtn->setStyleSheet("QPushButton { padding: 8px 14px; border-radius: 10px; background: #fee2e2; color: #991b1b; border: 1px solid rgba(153,27,27,0.15);} QPushButton:hover{ background:#fecaca; }");
    closeBtn->setStyleSheet("QPushButton { padding: 8px 14px; border-radius: 10px; background: #111827; color: white; } QPushButton:hover{ background:#0b1220; }");
    btnRow->addWidget(clearBtn);
    btnRow->addWidget(closeBtn);
    layout->addLayout(btnRow);

    connect(clearBtn, &QPushButton::clicked, dialog, [this, table]() {
        if (QMessageBox::question(this, "确认清空", "确定清空历史记录（仅清空 extracted_data 提取结果）吗？",
                                  QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) {
            return;
        }
        if (DatabaseManager::instance().deleteAllExtractedDataForUser(m_currentUserId)) {
            table->setRowCount(0);
            ui->statusbar->showMessage("提取历史已清空（extracted_data）", 3000);
        } else {
            QMessageBox::warning(this, "提示", "清空失败");
        }
    });

    connect(closeBtn, &QPushButton::clicked, dialog, &QDialog::accept);
    dialog->exec();
}

void MainWindow::intelligentAnalyze()
{
    if (m_currentUserId == -1) {
        QMessageBox::warning(this, "警告", "请先登录");
        return;
    }

    // 从文件列表中获取选中的文件
    QList<QListWidgetItem *> selectedItems = ui->listDocuments->selectedItems();
    if (selectedItems.isEmpty()) {
        QMessageBox::warning(this, "警告", "请在文件列表中选择要分析的文档");
        return;
    }

    // 处理选择的文件
    if (selectedItems.size() == 1) {
        // 处理单个文件
        QListWidgetItem *item = selectedItems.first();
        QString fileName = item->data(Qt::UserRole).toString();
        m_currentFilePath = fileName;
        ui->lineFilePath->setText(fileName);

        m_currentFileText = readFileContent(fileName);
        if (m_currentFileText.isEmpty()) {
            QMessageBox::warning(this, "错误", "无法读取文件或文件为空");
            ui->btnIntelligent->setEnabled(false);
            ui->btnFillTable->setEnabled(false);
            return;
        }

        // 获取文档ID
        QJsonArray docs = DatabaseManager::instance().getAllDocuments(m_currentUserId);
        for (const QJsonValue &val : docs) {
            QJsonObject doc = val.toObject();
            if (doc["file_path"].toString() == m_currentFilePath) {
                m_currentDocId = doc["id"].toInt();
                break;
            }
        }

        // 开始分析
        startAnalysis();
    } else {
        // 处理多个文件（批量分析）
        QStringList fileNames;
        for (QListWidgetItem *item : selectedItems) {
            fileNames << item->data(Qt::UserRole).toString();
        }
        
        m_batchFilePaths = fileNames;
        m_batchCurrentIndex = 0;
        m_batchSuccessCount = 0;
        m_batchErrorFiles.clear();

        // 批量分析采用追加模式，保留已有结果，避免覆盖之前已分析内容
        if (ui->tableResult->columnCount() != 1) {
            ui->tableResult->setColumnCount(1);
        }
        ui->tableResult->setHorizontalHeaderLabels({"文档分析结果"});

        ui->statusbar->showMessage(QString("开始批量处理 %1 个文档...").arg(fileNames.size()));

        // 开始处理第一个文档
        processNextAnalysisDocument();
    }
}

void MainWindow::startAnalysis()
{
    QString systemPrompt = R"(
你是一个智能文档分析专家。请分析以下文档内容，完成：
1. 提取文档名称（如果有）。
2. 生成一段约400字的文档介绍，概括文档的主要内容。
3. 确保输出是纯文字，不要包含任何框架或格式。
4. 输出格式：先输出文档名称，然后换行，再输出文档概括。

只输出纯文字，不要有任何其他文字。
)";

    m_currentRequestType = RequestSmartAnalyze;
    ui->statusbar->showMessage("正在智能分析文档...");
    
    // 启用停止按钮，禁用其他按钮
    ui->btnStop->setEnabled(true);
    ui->btnIntelligent->setEnabled(false);
    ui->btnFillTable->setEnabled(false);
    ui->btnExport->setEnabled(false);
    
    m_apiClient->sendChat(systemPrompt, m_currentFileText);
}

void MainWindow::processNextAnalysisDocument()
{
    if (m_batchCurrentIndex >= m_batchFilePaths.size()) {
        // 批量处理完成
        QString message = QString("批量处理完成！\n成功: %1\n失败: %2").arg(m_batchSuccessCount).arg(m_batchErrorFiles.size());
        if (!m_batchErrorFiles.isEmpty()) {
            message += "\n失败文件: " + m_batchErrorFiles.join("\n");
        }
        QMessageBox::information(this, "批量处理结果", message);
        ui->statusbar->showMessage("批量处理完成", 3000);
        return;
    }

    // 获取当前要处理的文件路径
    QString filePath = m_batchFilePaths[m_batchCurrentIndex];
    ui->statusbar->showMessage(QString("处理中: %1 (%2/%3)").arg(QFileInfo(filePath).fileName()).arg(m_batchCurrentIndex + 1).arg(m_batchFilePaths.size()));

    // 读取文件内容
    QString fileText = readFileContent(filePath);
    if (fileText.isEmpty()) {
        m_batchErrorFiles << filePath;
        m_batchCurrentIndex++;
        processNextAnalysisDocument();
        return;
    }

    // 检查文件是否已经存在
    QJsonArray docs = DatabaseManager::instance().getAllDocuments(m_currentUserId);
    bool fileExists = false;
    int docId = -1;
    for (const QJsonValue &val : docs) {
        QJsonObject doc = val.toObject();
        if (doc["file_path"].toString() == filePath) {
            fileExists = true;
            docId = doc["id"].toInt();
            break;
        }
    }
    
    if (!fileExists) {
        docId = DatabaseManager::instance().insertDocument(m_currentUserId, filePath, "", fileText);
        if (docId == -1) {
            m_batchErrorFiles << filePath;
            m_batchCurrentIndex++;
            processNextAnalysisDocument();
            return;
        }
    }

    // 智能分析文档
    m_currentFilePath = filePath;
    m_currentFileText = fileText;
    m_currentDocId = docId;

    // 执行智能分析
    startAnalysis();
}



void MainWindow::batchProcessDocuments(const QStringList &filePaths)
{
    if (filePaths.isEmpty()) {
        QMessageBox::warning(this, "警告", "请选择至少一个文档");
        return;
    }

    // 处理多个文件（只保存到数据库，不分析）
    int savedCount = 0;
    for (const QString &filePath : filePaths) {
        QString fileText = readFileContent(filePath);
        if (fileText.isEmpty()) {
            continue;
        }
        
        // 检查文件是否已经存在
        QJsonArray docs = DatabaseManager::instance().getAllDocuments(m_currentUserId);
        bool fileExists = false;
        for (const QJsonValue &val : docs) {
            QJsonObject doc = val.toObject();
            if (doc["file_path"].toString() == filePath) {
                fileExists = true;
                break;
            }
        }
        
        if (!fileExists) {
            if (DatabaseManager::instance().insertDocument(m_currentUserId, filePath, "", fileText) != -1) {
                savedCount++;
            }
        }
    }
    
    // 刷新文档列表
    refreshDocumentList();
    ui->statusbar->showMessage(QString("文件已上传，成功保存 %1 个文档").arg(savedCount), 3000);
    
    // 启用智能分析和智能融合按钮
    ui->btnIntelligent->setEnabled(true);
    ui->btnIntelligentMerge->setEnabled(true);
}

void MainWindow::processNextBatchDocument()
{
    if (m_batchCurrentIndex >= m_batchFilePaths.size()) {
        // 批量处理完成
        QString message = QString("批量处理完成！\n成功: %1\n失败: %2").arg(m_batchSuccessCount).arg(m_batchErrorFiles.size());
        if (!m_batchErrorFiles.isEmpty()) {
            message += "\n失败文件: " + m_batchErrorFiles.join("\n");
        }
        QMessageBox::information(this, "批量处理结果", message);
        ui->statusbar->showMessage("批量处理完成", 3000);
        return;
    }

    // 获取当前要处理的文件路径
    QString filePath = m_batchFilePaths[m_batchCurrentIndex];
    ui->statusbar->showMessage(QString("处理中: %1 (%2/%3)").arg(QFileInfo(filePath).fileName()).arg(m_batchCurrentIndex + 1).arg(m_batchFilePaths.size()));

    // 读取文件内容
    QString fileText = readFileContent(filePath);
    if (fileText.isEmpty()) {
        m_batchErrorFiles << filePath;
        m_batchCurrentIndex++;
        processNextBatchDocument();
        return;
    }

    // 插入文档到数据库
    int docId = DatabaseManager::instance().insertDocument(m_currentUserId, filePath, "", fileText);
    if (docId == -1) {
        m_batchErrorFiles << filePath;
        m_batchCurrentIndex++;
        processNextBatchDocument();
        return;
    }

    // 智能分析文档
    m_currentFilePath = filePath;
    m_currentFileText = fileText;
    m_currentDocId = docId;

    // 执行智能分析
    intelligentAnalyze();
}

// 拖放事件处理
void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void MainWindow::dropEvent(QDropEvent *event)
{
    if (m_currentUserId == -1) {
        QMessageBox::warning(this, "警告", "请先登录");
        return;
    }

    const QMimeData *mimeData = event->mimeData();
    if (mimeData->hasUrls()) {
        QStringList filePaths;
        foreach (const QUrl &url, mimeData->urls()) {
            QString filePath = url.toLocalFile();
            if (!filePath.isEmpty()) {
                filePaths << filePath;
            }
        }

        if (!filePaths.isEmpty()) {
            if (filePaths.size() == 1) {
                // 处理单个文件
                QString fileName = filePaths.first();
                m_currentFilePath = fileName;
                ui->lineFilePath->setText(fileName);

                m_currentFileText = readFileContent(fileName);
                if (m_currentFileText.isEmpty()) {
                    QMessageBox::warning(this, "错误", "无法读取文件或文件为空");
                    ui->btnIntelligent->setEnabled(false);
                    ui->btnFillTable->setEnabled(false);
                    return;
                }

                m_currentDocId = DatabaseManager::instance().insertDocument(m_currentUserId, m_currentFilePath, "", m_currentFileText);
                if (m_currentDocId == -1) {
                    QMessageBox::warning(this, "错误", "保存文档失败");
                    return;
                }

                ui->statusbar->showMessage("文档已加载，可进行智能分析或填写表格", 3000);
                ui->btnIntelligent->setEnabled(true);
                ui->btnFillTable->setEnabled(false);
            } else {
                // 处理多个文件（批量处理）
                m_batchFilePaths = filePaths;
                batchProcessDocuments(filePaths);
            }
        }
    }
}

void MainWindow::displayExtractedDataInTable(const QJsonObject &data)
{
    if (data.isEmpty()) {
        ui->tableResult->clear();
        ui->tableResult->setRowCount(0);
        ui->tableResult->setColumnCount(0);
        return;
    }

    // 检测文件类型，根据原文件格式展示数据
    QString fileType = m_currentFilePath.right(4).toLower();
    
    // 检查是否包含 jobs 字段（岗位信息）
    if (data.contains("jobs") && data["jobs"].isArray()) {
        QJsonArray jobs = data["jobs"].toArray();
        if (!jobs.isEmpty()) {
            // 检查第一个岗位对象的结构
            QJsonObject firstJob = jobs[0].toObject();
            QStringList headers = firstJob.keys();
            
            // 确保包含基本字段
            if (!headers.contains("title")) headers.prepend("title");
            if (!headers.contains("company")) headers.append("company");
            if (!headers.contains("location")) headers.append("location");
            if (!headers.contains("requirements")) headers.append("requirements");
            if (!headers.contains("description")) headers.append("description");
            
            ui->tableResult->clear();
            ui->tableResult->setColumnCount(headers.size());
            
            // 转换表头为中文
            QStringList chineseHeaders;
            for (const QString &header : headers) {
                if (header == "title") chineseHeaders << "岗位";
                else if (header == "company") chineseHeaders << "公司";
                else if (header == "location") chineseHeaders << "地点";
                else if (header == "requirements") chineseHeaders << "要求";
                else if (header == "description") chineseHeaders << "描述";
                else if (header == "salary_range") chineseHeaders << "薪资";
                else chineseHeaders << header;
            }
            
            ui->tableResult->setHorizontalHeaderLabels(chineseHeaders);
            ui->tableResult->setRowCount(jobs.size());
            
            for (int row = 0; row < jobs.size(); ++row) {
                QJsonObject job = jobs[row].toObject();
                for (int col = 0; col < headers.size(); ++col) {
                    QString key = headers[col];
                    QJsonValue val = job[key];
                    QString displayText;
                    
                    if (val.isString()) {
                        displayText = val.toString();
                    } else if (val.isArray()) {
                        QStringList items;
                        for (const QJsonValue &v : val.toArray()) {
                            items << v.toString();
                        }
                        displayText = items.join("\n");
                    } else {
                        displayText = val.toVariant().toString();
                    }
                    
                    QTableWidgetItem *item = new QTableWidgetItem(displayText);
                    item->setFlags(item->flags() | Qt::ItemIsEditable);
                    ui->tableResult->setItem(row, col, item);
                }
            }
        }
    }
    // 检查是否为智能分析返回的结果（包含 doc_type 和 fields）
    else if (data.contains("doc_type") && data.contains("fields")) {
        QJsonArray fields = data["fields"].toArray();
        ui->tableResult->clear();
        ui->tableResult->setColumnCount(3);
        ui->tableResult->setHorizontalHeaderLabels({"序号", "字段", "值"});
        ui->tableResult->setRowCount(fields.size());
        
        for (int i = 0; i < fields.size(); ++i) {
            QJsonObject field = fields[i].toObject();
            QString key = field["key"].toString();
            QString value = field["value"].toString();
            
            // 序号
            QTableWidgetItem *indexItem = new QTableWidgetItem(QString::number(i + 1));
            indexItem->setFlags(indexItem->flags() & ~Qt::ItemIsEditable);
            ui->tableResult->setItem(i, 0, indexItem);
            
            // 字段名
            QTableWidgetItem *keyItem = new QTableWidgetItem(key);
            keyItem->setFlags(keyItem->flags() | Qt::ItemIsEditable);
            ui->tableResult->setItem(i, 1, keyItem);
            
            // 字段值
            QTableWidgetItem *valueItem = new QTableWidgetItem(value);
            valueItem->setFlags(valueItem->flags() | Qt::ItemIsEditable);
            ui->tableResult->setItem(i, 2, valueItem);
        }
    }
    // 检查是否为结构化数据（如表格）
    else if (data.contains("structured_data")) {
        QJsonArray structuredData = data["structured_data"].toArray();
        if (!structuredData.isEmpty()) {
            QJsonObject firstStruct = structuredData[0].toObject();
            if (firstStruct.contains("data")) {
                QJsonArray rows = firstStruct["data"].toArray();
                if (!rows.isEmpty()) {
                    QJsonObject firstRow = rows[0].toObject();
                    QStringList headers = firstRow.keys();
                    ui->tableResult->clear();
                    ui->tableResult->setColumnCount(headers.size());
                    ui->tableResult->setHorizontalHeaderLabels(headers);
                    ui->tableResult->setRowCount(rows.size());
                    
                    for (int row = 0; row < rows.size(); ++row) {
                        QJsonObject rowObj = rows[row].toObject();
                        for (int col = 0; col < headers.size(); ++col) {
                            QString key = headers[col];
                            QJsonValue val = rowObj[key];
                            QString displayText;
                            if (val.isString()) displayText = val.toString();
                            else if (val.isArray()) {
                                QStringList items;
                                for (const QJsonValue &v : val.toArray())
                                    items << v.toString();
                                displayText = items.join("\n");
                            } else {
                                displayText = val.toVariant().toString();
                            }
                            QTableWidgetItem *item = new QTableWidgetItem(displayText);
                            item->setFlags(item->flags() | Qt::ItemIsEditable);
                            ui->tableResult->setItem(row, col, item);
                        }
                    }
                }
            }
        }
    }
    // 对于Excel文件，尝试按表格格式展示
    else if (fileType == ".xlsx") {
        bool isMultiRow = false;
        QJsonArray rows;
        for (auto it = data.begin(); it != data.end(); ++it) {
            if (it.value().isArray()) {
                isMultiRow = true;
                rows = it.value().toArray();
                break;
            }
        }
        
        if (isMultiRow && !rows.isEmpty()) {
            QJsonObject firstRow = rows[0].toObject();
            QStringList headers = firstRow.keys();
            ui->tableResult->clear();
            ui->tableResult->setColumnCount(headers.size());
            ui->tableResult->setHorizontalHeaderLabels(headers);
            ui->tableResult->setRowCount(rows.size());
            
            for (int row = 0; row < rows.size(); ++row) {
                QJsonObject rowObj = rows[row].toObject();
                for (int col = 0; col < headers.size(); ++col) {
                    QString key = headers[col];
                    QJsonValue val = rowObj[key];
                    QString displayText;
                    if (val.isString()) displayText = val.toString();
                    else if (val.isArray()) {
                        QStringList items;
                        for (const QJsonValue &v : val.toArray())
                            items << v.toString();
                        displayText = items.join("\n");
                    } else {
                        displayText = val.toVariant().toString();
                    }
                    QTableWidgetItem *item = new QTableWidgetItem(displayText);
                    item->setFlags(item->flags() | Qt::ItemIsEditable);
                    ui->tableResult->setItem(row, col, item);
                }
            }
        } else {
            // 对于单个Excel表格，按字段值对展示
            QStringList keys = data.keys();
            ui->tableResult->clear();
            ui->tableResult->setColumnCount(2);
            ui->tableResult->setHorizontalHeaderLabels({"字段", "值"});
            ui->tableResult->setRowCount(keys.size());
            
            for (int i = 0; i < keys.size(); ++i) {
                QString key = keys[i];
                QString value = data[key].toString();
                
                QTableWidgetItem *keyItem = new QTableWidgetItem(key);
                keyItem->setFlags(keyItem->flags() | Qt::ItemIsEditable);
                ui->tableResult->setItem(i, 0, keyItem);
                
                QTableWidgetItem *valueItem = new QTableWidgetItem(value);
                valueItem->setFlags(valueItem->flags() | Qt::ItemIsEditable);
                ui->tableResult->setItem(i, 1, valueItem);
            }
        }
    }
    // 对于其他文件类型，按字段值对展示
    else {
        QStringList keys = data.keys();
        ui->tableResult->clear();
        ui->tableResult->setColumnCount(2);
        ui->tableResult->setHorizontalHeaderLabels({"字段", "值"});
        ui->tableResult->setRowCount(keys.size());
        
        for (int i = 0; i < keys.size(); ++i) {
            QString key = keys[i];
            QString value = data[key].toString();
            
            QTableWidgetItem *keyItem = new QTableWidgetItem(key);
            keyItem->setFlags(keyItem->flags() | Qt::ItemIsEditable);
            ui->tableResult->setItem(i, 0, keyItem);
            
            QTableWidgetItem *valueItem = new QTableWidgetItem(value);
            valueItem->setFlags(valueItem->flags() | Qt::ItemIsEditable);
            ui->tableResult->setItem(i, 1, valueItem);
        }
    }

    // 设置表格属性，确保有滚动条
    ui->tableResult->resizeColumnsToContents();
    ui->tableResult->resizeRowsToContents();
    ui->tableResult->setWordWrap(true);
    ui->tableResult->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    ui->tableResult->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    ui->tableResult->setMinimumHeight(400);
    ui->tableResult->setMinimumWidth(600);
    ui->btnExport->setEnabled(true);
}
