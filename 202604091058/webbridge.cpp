#include "webbridge.h"

#include "mainwindow.h"
#include "database_manager.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QImage>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QRubberBand>
#include <QMouseEvent>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QTableWidget>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <algorithm>
#include <QDesktopServices>
#include <QUrl>

namespace {
class CropLabel : public QLabel
{
public:
    explicit CropLabel(QWidget *parent = nullptr)
        : QLabel(parent), m_rubberBand(new QRubberBand(QRubberBand::Rectangle, this))
    {
        setMouseTracking(true);
    }

    QRect selectedRect() const { return m_selection.normalized(); }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton) return;
        m_origin = event->pos();
        m_selection = QRect(m_origin, QSize());
        m_rubberBand->setGeometry(m_selection);
        m_rubberBand->show();
    }
    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!(event->buttons() & Qt::LeftButton)) return;
        m_selection = QRect(m_origin, event->pos()).normalized();
        m_rubberBand->setGeometry(m_selection);
    }
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton) return;
        m_selection = QRect(m_origin, event->pos()).normalized();
        m_rubberBand->setGeometry(m_selection);
    }

private:
    QRubberBand *m_rubberBand;
    QPoint m_origin;
    QRect m_selection;
};

static QImage cropImageWithSelection(QWidget *parent, const QImage &image)
{
    if (image.isNull()) return QImage();

    QDialog cropDialog(parent);
    cropDialog.setWindowTitle(QStringLiteral("裁剪头像"));
    cropDialog.resize(700, 600);

    QVBoxLayout *layout = new QVBoxLayout(&cropDialog);
    QLabel *tip = new QLabel(QStringLiteral("用鼠标拖拽选择头像区域，点击确定裁剪。"), &cropDialog);
    layout->addWidget(tip);

    CropLabel *imageLabel = new CropLabel(&cropDialog);
    imageLabel->setAlignment(Qt::AlignCenter);
    imageLabel->setStyleSheet("background: #f4f6f8; border: 1px solid #d0d7de;");

    const int displayW = 620;
    const int displayH = 460;
    QPixmap displayPixmap = QPixmap::fromImage(image).scaled(displayW, displayH, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    imageLabel->setPixmap(displayPixmap);
    imageLabel->setFixedSize(displayPixmap.size());
    layout->addWidget(imageLabel, 0, Qt::AlignCenter);

    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->addStretch();
    QPushButton *btnOk = new QPushButton(QStringLiteral("确定"), &cropDialog);
    QPushButton *btnCancel = new QPushButton(QStringLiteral("取消"), &cropDialog);
    btnLayout->addWidget(btnOk);
    btnLayout->addWidget(btnCancel);
    layout->addLayout(btnLayout);

    QObject::connect(btnOk, &QPushButton::clicked, &cropDialog, &QDialog::accept);
    QObject::connect(btnCancel, &QPushButton::clicked, &cropDialog, &QDialog::reject);

    if (cropDialog.exec() != QDialog::Accepted) return QImage();

    QRect sel = imageLabel->selectedRect();
    if (!sel.isValid() || sel.width() < 8 || sel.height() < 8) return image;

    const double scaleX = static_cast<double>(image.width()) / displayPixmap.width();
    const double scaleY = static_cast<double>(image.height()) / displayPixmap.height();
    QRect mapped(
        static_cast<int>(sel.x() * scaleX),
        static_cast<int>(sel.y() * scaleY),
        static_cast<int>(sel.width() * scaleX),
        static_cast<int>(sel.height() * scaleY));
    mapped = mapped.intersected(image.rect());
    if (!mapped.isValid()) return image;

    int side = qMin(mapped.width(), mapped.height());
    QRect square(mapped.x() + (mapped.width() - side) / 2,
                 mapped.y() + (mapped.height() - side) / 2,
                 side, side);
    square = square.intersected(image.rect());
    return image.copy(square);
}
} // namespace

WebBridge::WebBridge(MainWindow *mw)
    : QObject(mw), m_mw(mw)
{
}

int WebBridge::sessionUserId() const
{
    if (m_mw) {
        const int mwId = m_mw->currentUserId();
        if (mwId >= 0)
            return mwId;
    }
    return m_userId;
}

void WebBridge::goHome()
{
    emit navigationRequested(QStringLiteral("index.html"));
}

void WebBridge::goWorkbench()
{
    emit navigationRequested(QStringLiteral("work.html"));
}

QJsonObject WebBridge::login(const QString &username, const QString &password)
{
    if (!m_mw) return QJsonObject{{"ok", false}, {"error", "MainWindow 未就绪"}};
    const int uid = DatabaseManager::instance().loginUser(username, password);
    if (uid < 0) {
        return QJsonObject{{"ok", false}, {"error", "用户名或密码错误"}};
    }
    m_userId = uid;
    QJsonObject user = DatabaseManager::instance().getUser(uid);
    m_username = user.value("username").toString();
    m_avatar = user.value("avatar").toString();
    m_birthday = user.value("birthday").toString();
    user["ok"] = true;
    m_mw->setCurrentUserFromId(uid);
    emit userChanged(user);
    emit statusChanged(QStringLiteral("登录成功"));
    return user;
}

QJsonObject WebBridge::registerUser(const QString &username, const QString &password, const QString &birthday)
{
    if (!m_mw) return QJsonObject{{"ok", false}, {"error", "MainWindow 未就绪"}};
    const int uid = DatabaseManager::instance().registerUser(username, password, QString(), birthday);
    if (uid < 0) {
        return QJsonObject{{"ok", false}, {"error", "注册失败（用户名可能已存在）"}};
    }
    m_userId = uid;
    QJsonObject user = DatabaseManager::instance().getUser(uid);
    m_username = user.value("username").toString();
    m_avatar = user.value("avatar").toString();
    m_birthday = user.value("birthday").toString();
    user["ok"] = true;
    m_mw->setCurrentUserFromId(uid);
    emit userChanged(user);
    emit statusChanged(QStringLiteral("注册成功"));
    return user;
}

void WebBridge::logout()
{
    m_userId = -1;
    m_username.clear();
    m_avatar.clear();
    m_birthday.clear();
    if (m_mw) m_mw->clearCurrentUser();
    emit userChanged(QJsonObject{{"ok", true}, {"id", -1}});
    emit statusChanged(QStringLiteral("已退出登录"));
}

QJsonObject WebBridge::currentUser() const
{
    QJsonObject user;
    user["ok"] = true;
    user["id"] = m_userId;
    user["username"] = m_username;
    user["avatar"] = m_avatar;
    user["birthday"] = m_birthday;
    return user;
}

QJsonObject WebBridge::updateBirthday(const QString &birthday)
{
    const int uid = sessionUserId();
    if (uid < 0) return QJsonObject{{"ok", false}, {"error", "未登录"}};
    if (!DatabaseManager::instance().updateUserBirthday(uid, birthday)) {
        return QJsonObject{{"ok", false}, {"error", "更新生日失败"}};
    }
    m_birthday = birthday;
    QJsonObject user = currentUser();
    emit userChanged(user);
    emit statusChanged(QStringLiteral("个人信息已更新"));
    return user;
}

QJsonObject WebBridge::chooseAndUpdateAvatar()
{
    const int uid = sessionUserId();
    if (uid < 0) return QJsonObject{{"ok", false}, {"error", "未登录"}};
    const QString fileName = QFileDialog::getOpenFileName(m_mw, QStringLiteral("选择头像"), QString(),
                                                          QStringLiteral("图片文件 (*.jpg *.jpeg *.png *.bmp)"));
    if (fileName.isEmpty()) return QJsonObject{{"ok", false}, {"error", "已取消"}};

    QImage image(fileName);
    if (image.isNull()) {
        return QJsonObject{{"ok", false}, {"error", "图片无效，请重新选择"}};
    }

    QImage cropped = cropImageWithSelection(m_mw, image);
    if (cropped.isNull()) return QJsonObject{{"ok", false}, {"error", "已取消"}};

    QDir avatarDir(QDir::currentPath() + "/avatars");
    if (!avatarDir.exists()) avatarDir.mkpath(".");
    const QString avatarFileName =
        avatarDir.path() + "/" + QDateTime::currentDateTime().toString("yyyyMMddHHmmsszzz") + ".png";

    QImage finalImage = cropped.scaled(256, 256, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    if (!finalImage.save(avatarFileName)) {
        return QJsonObject{{"ok", false}, {"error", "头像保存失败"}};
    }

    if (!DatabaseManager::instance().updateUserAvatar(uid, avatarFileName)) {
        return QJsonObject{{"ok", false}, {"error", "头像更新失败"}};
    }

    m_avatar = avatarFileName;
    QJsonObject user = currentUser();
    emit userChanged(user);
    emit statusChanged(QStringLiteral("头像已更新"));
    return user;
}

QJsonArray WebBridge::listDocuments() const
{
    const int uid = sessionUserId();
    if (uid < 0) return QJsonArray();
    return DatabaseManager::instance().getAllDocuments(uid);
}

QJsonObject WebBridge::chooseDocumentsAndUpload()
{
    if (sessionUserId() < 0) return QJsonObject{{"ok", false}, {"error", "请先登录"}};
    if (m_mw) {
        // 复用原有逻辑（会弹出文件选择框）
        QMetaObject::invokeMethod(m_mw, "onUploadFileClicked", Qt::DirectConnection);
    }
    const QJsonArray docs = listDocuments();
    emit documentsChanged(docs);
    return QJsonObject{{"ok", true}, {"documents", docs}};
}

QJsonObject WebBridge::deleteDocument(int docId)
{
    if (sessionUserId() < 0) return QJsonObject{{"ok", false}, {"error", "请先登录"}};
    if (!DatabaseManager::instance().deleteDocument(docId)) {
        return QJsonObject{{"ok", false}, {"error", "删除失败"}};
    }
    const QJsonArray docs = listDocuments();
    emit documentsChanged(docs);
    emit statusChanged(QStringLiteral("已删除文档"));
    return QJsonObject{{"ok", true}, {"documents", docs}};
}

QJsonObject WebBridge::clearDocuments()
{
    const int uid = sessionUserId();
    if (uid < 0) return QJsonObject{{"ok", false}, {"error", "请先登录"}};
    if (!DatabaseManager::instance().deleteAllDocuments(uid)) {
        return QJsonObject{{"ok", false}, {"error", "清空失败"}};
    }
    const QJsonArray docs = listDocuments();
    emit documentsChanged(docs);
    emit statusChanged(QStringLiteral("已清空文档列表"));
    return QJsonObject{{"ok", true}, {"documents", docs}};
}

QJsonObject WebBridge::refreshDocuments()
{
    emit documentsChanged(listDocuments());
    return QJsonObject{{"ok", true}};
}

QJsonObject WebBridge::getDocumentContent(int docId) const
{
    if (sessionUserId() < 0) return QJsonObject{{"ok", false}, {"error", "请先登录"}};
    if (docId <= 0) return QJsonObject{{"ok", false}, {"error", "文档ID无效"}};

    const QJsonObject doc = DatabaseManager::instance().getDocument(docId);
    if (doc.isEmpty()) return QJsonObject{{"ok", false}, {"error", "文档不存在"}};

    QString content = doc.value("content").toString();
    if (content.trimmed().isEmpty()) {
        content = QStringLiteral("该文档暂无可展示的文本内容（可能是二进制文件或尚未解析）。");
    }
    return QJsonObject{
        {"ok", true},
        {"id", doc.value("id").toInt()},
        {"file_path", doc.value("file_path").toString()},
        {"content", content}
    };
}

QJsonObject WebBridge::openDocumentInSystem(int docId) const
{
    if (sessionUserId() < 0) return QJsonObject{{"ok", false}, {"error", "请先登录"}};
    if (docId <= 0) return QJsonObject{{"ok", false}, {"error", "文档ID无效"}};

    const QJsonObject doc = DatabaseManager::instance().getDocument(docId);
    if (doc.isEmpty()) return QJsonObject{{"ok", false}, {"error", "文档不存在"}};
    const QString filePath = doc.value("file_path").toString();
    if (filePath.isEmpty()) return QJsonObject{{"ok", false}, {"error", "文档路径为空"}};

    const bool opened = QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
    if (!opened) return QJsonObject{{"ok", false}, {"error", "系统无法打开该文档"}};
    return QJsonObject{{"ok", true}};
}

void WebBridge::setSelectedDocuments(const QJsonArray &docIds)
{
    if (!m_mw) return;
    auto *list = m_mw->findChild<QListWidget*>("listDocuments");
    if (!list) return;
    list->setSelectionMode(QAbstractItemView::MultiSelection);

    list->clearSelection();
    QStringList paths;
    for (const QJsonValue &v : docIds) {
        const int docId = v.toInt();
        if (docId <= 0) continue;
        const QJsonObject doc = DatabaseManager::instance().getDocument(docId);
        const QString p = doc.value("file_path").toString();
        if (!p.isEmpty()) paths << p;
    }

    for (int i = 0; i < list->count(); ++i) {
        QListWidgetItem *it = list->item(i);
        if (!it) continue;
        const QString p = it->data(Qt::UserRole).toString();
        if (paths.contains(p)) {
            it->setSelected(true);
        }
    }
}

void WebBridge::runIntelligentAnalyze() { if (m_mw) QMetaObject::invokeMethod(m_mw, "onWebRunIntelligentAnalyze", Qt::QueuedConnection); }
void WebBridge::runFillTable() { if (m_mw) QMetaObject::invokeMethod(m_mw, "onFillTableClicked", Qt::QueuedConnection); }
void WebBridge::runExport() { if (m_mw) QMetaObject::invokeMethod(m_mw, "onExportClicked", Qt::QueuedConnection); }
void WebBridge::runHistory() { if (m_mw) QMetaObject::invokeMethod(m_mw, "onViewHistoryClicked", Qt::QueuedConnection); }
void WebBridge::runMerge() { if (m_mw) QMetaObject::invokeMethod(m_mw, "onIntelligentMergeClicked", Qt::QueuedConnection); }
void WebBridge::runStop() { if (m_mw) QMetaObject::invokeMethod(m_mw, "onStopClicked", Qt::QueuedConnection); }
void WebBridge::runSendNL(const QString &text)
{
    if (!m_mw) return;
    // 复用原 UI 逻辑：写入隐藏输入框再触发
    auto *nl = m_mw->findChild<QLineEdit*>("lineNLCommand");
    if (nl) nl->setText(text);
    QMetaObject::invokeMethod(m_mw, "onSendNLCommandClicked", Qt::QueuedConnection);
}

QJsonArray WebBridge::getResultRows() const
{
    QJsonArray rows;
    if (!m_mw) return rows;
    auto *table = m_mw->findChild<QTableWidget*>("tableResult");
    if (!table) return rows;

    for (int r = 0; r < table->rowCount(); ++r) {
        QJsonObject rowObj;
        rowObj["row"] = r;
        QJsonArray cells;
        bool hasContent = false;
        for (int c = 0; c < table->columnCount(); ++c) {
            QTableWidgetItem *it = table->item(r, c);
            const QString text = it ? it->text() : QString();
            if (!text.trimmed().isEmpty()) hasContent = true;
            cells.append(text);
        }
        if (hasContent) {
            rowObj["cells"] = cells;
            rows.append(rowObj);
        }
    }
    return rows;
}

QJsonObject WebBridge::clearResultRows()
{
    if (!m_mw) return QJsonObject{{"ok", false}, {"error", "MainWindow 未就绪"}};
    auto *table = m_mw->findChild<QTableWidget*>("tableResult");
    if (!table) return QJsonObject{{"ok", false}, {"error", "结果表未找到"}};

    table->clearContents();
    table->setRowCount(0);
    table->setColumnCount(0);

    const int uid = sessionUserId();
    if (uid > 0) {
        DatabaseManager::instance().deleteAllExtractedDataForUser(uid);
    }
    emit statusChanged(QStringLiteral("提取结果已清空"));
    return QJsonObject{{"ok", true}};
}

QJsonObject WebBridge::deleteResultRow(int rowIndex)
{
    if (!m_mw) return QJsonObject{{"ok", false}, {"error", "MainWindow 未就绪"}};
    auto *table = m_mw->findChild<QTableWidget*>("tableResult");
    if (!table) return QJsonObject{{"ok", false}, {"error", "结果表未找到"}};
    if (rowIndex < 0 || rowIndex >= table->rowCount()) {
        return QJsonObject{{"ok", false}, {"error", "结果索引无效"}};
    }

    table->removeRow(rowIndex);
    emit statusChanged(QStringLiteral("已删除结果文档"));
    return QJsonObject{{"ok", true}};
}

QJsonObject WebBridge::deleteResultRows(const QJsonArray &rowIndices)
{
    if (!m_mw) return QJsonObject{{"ok", false}, {"error", "MainWindow 未就绪"}};
    auto *table = m_mw->findChild<QTableWidget*>("tableResult");
    if (!table) return QJsonObject{{"ok", false}, {"error", "结果表未找到"}};

    QList<int> indices;
    indices.reserve(rowIndices.size());
    for (const QJsonValue &v : rowIndices) {
        const int idx = v.toInt(-1);
        if (idx >= 0 && idx < table->rowCount()) indices.append(idx);
    }
    if (indices.isEmpty()) return QJsonObject{{"ok", false}, {"error", "无有效结果索引"}};

    std::sort(indices.begin(), indices.end(), std::greater<int>());
    indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
    for (int idx : indices) {
        if (idx >= 0 && idx < table->rowCount()) table->removeRow(idx);
    }
    emit statusChanged(QStringLiteral("已删除结果文档"));
    return QJsonObject{{"ok", true}};
}

QString WebBridge::getStatusText() const
{
    if (!m_mw || !m_mw->statusBar()) return QString();
    return m_mw->statusBar()->currentMessage();
}

