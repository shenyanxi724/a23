#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QJsonObject>
#include <QJsonArray>
#include <QCryptographicHash>
#include <QPushButton>
#include <QLabel>
#include <QToolButton>
#include <QMenu>
#include <QAction>
#include <QPointer>
#include <QtConcurrent>
#include <QFutureWatcher>
#include "apiclient.h"

class QShowEvent;
class QWebEngineView;
class QWebChannel;
class WebBridge;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    // Web UI 使用：同步当前登录态
    void setCurrentUserFromId(int userId);
    void clearCurrentUser();
    /** 当前登录用户（与 WebBridge 会话一致；上传/列表等均以此为准） */
    int currentUserId() const { return m_currentUserId; }

private slots:
    void onWebRunIntelligentAnalyze();
    void onUploadFileClicked();
    void onExportClicked();
    void onSendNLCommandClicked();
    void onFillTableClicked();
    void onViewHistoryClicked();
    void onGuideClicked();
    void onApiConfigActionTriggered();
    void onStopClicked();
    void onLoginClicked();
    void onLogoutClicked();
    void onRefreshListClicked();
    void onDeleteFileClicked();
    void onIntelligentMergeClicked();
    void onProfileActionTriggered();

    // 拖放相关
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

    void onChatSuccess(const QString &content);
    void onApiError(const QString &error);

protected:
    void showEvent(QShowEvent *event) override;

private:
    // 请求类型枚举，用于区分不同的API调用阶段
    enum RequestType {
        RequestNone,
        RequestMergeAnalysis,      // 多文档融合分析
        RequestSmartAnalyze,       // 智能分析（文档名+概括）
        RequestIntentParsing,      // 解析自然语言意图
        RequestExtractFields,      // 从自然语言中提取字段列表（旧逻辑）
        RequestExtractData,        // 执行结构化数据提取
        RequestQuestion,           // 文档问答
        RequestSummary,            // 文档摘要
        RequestReportConclusion,   // 生成报告结论
        RequestJobExtraction       // 提取岗位信息（用于生成表格）
    };

    void loadSettings();
    void saveSettings();
    QString readFileContent(const QString &filePath);
    void updateTableFromFields(const QJsonArray &fields);
    void updateTableFromData(const QJsonObject &data);
    void showHistoryDialog();

    // 意图处理相关
    void parseIntent(const QString &instruction);                 // 发起意图解析
    void handleIntent(const QString &intent, const QJsonObject &params);  // 根据意图执行动作

    // 提取相关
    void startExtractionWithFields(const QJsonArray &fields);    // 直接使用字段数组进行提取
    void sendExtractionRequest(const QJsonArray &fields);        // 发送提取请求

    // 问答与摘要
    void askDocumentQuestion(const QString &question);
    void summarizeDocument();

    // 新增：报告结论生成
    void generateReportConclusion();

    // 新增：岗位信息提取与表格生成
    void generateJobTable(const QJsonObject &params);
    void handleFillTableWithTemplate(const QString &templatePath);

    // 文档操作
    void handleDocumentCommand(const QString &command);
    void handleFillTable(const QString &instruction);

    // 新增：智能分析文档（自动识别类型+提取字段）
    void intelligentAnalyze();
    // 新增：将任意JSON对象动态显示到表格
    void displayExtractedDataInTable(const QJsonObject &data);
    // 新增：根据文档类型自动构建提取字段
    void autoExtractForDocType(const QString &docType);
    // 新增：批量处理多个文档
    void batchProcessDocuments(const QStringList &filePaths);
    // 新增：处理批量文档中的下一个文档
    void processNextBatchDocument();
    // 新增：刷新文档列表
    void refreshDocumentList();
    // 新增：开始分析文档
    void startAnalysis();
    // 新增：处理批量分析中的下一个文档
    void processNextAnalysisDocument();
    // 新增：显示融合分析结果
    void displayMergedDataInTable(const QString &response);
    // 登录态头部 UI
    void setupAuthHeader();
    void updateAuthHeader(bool loggedIn);

    // HTML UI
    void initHtmlShell();
    void loadHtmlPage(const QString &fileName);

    Ui::MainWindow *ui;
    ApiClient *m_apiClient;
    QString m_currentFilePath;
    QString m_currentFileText;
    QJsonArray m_currentFields;
    QJsonObject m_extractedData;
    int m_currentDocId;
    QString m_currentTemplatePath;
    RequestType m_currentRequestType;

    // 临时存储意图解析后的参数（用于嵌套请求）
    QJsonObject m_pendingIntentParams;
    QString m_pendingTemplatePath;   // 临时存储模板路径（用于岗位表格生成）
    // 批量处理相关
    QStringList m_batchFilePaths;
    int m_batchCurrentIndex;
    int m_batchSuccessCount;
    QStringList m_batchErrorFiles;
    QString m_lastMergeReportTitle;

    QFutureWatcher<QJsonObject> m_batchWatcher;
    QJsonArray m_parallelBatchResults;

    void startParallelBatchProcess();
    void onParallelBatchFinished();
    void processSingleDocumentParallel(const QString &filePath, int index);
    // 用户相关
    int m_currentUserId;
    QString m_currentUsername;
    QString m_currentUserAvatar;
    QString m_currentUserBirthday;
    QPushButton *m_btnLogin;
    QToolButton *m_btnAvatar;
    QLabel *m_labelUsername;
    QMenu *m_userMenu;
    QAction *m_actionProfile;
    QAction *m_actionLogout;

    QPointer<QWebEngineView> m_webView;
    QPointer<QWebChannel> m_webChannel;
    QPointer<WebBridge> m_webBridge;

    QWidget *m_widgetsCentral = nullptr; // 保留原 Widgets central，供复用业务逻辑
};

#endif // MAINWINDOW_H
