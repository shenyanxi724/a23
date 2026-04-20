#ifndef WEBBRIDGE_H
#define WEBBRIDGE_H

#include <QObject>
#include <QJsonArray>
#include <QJsonObject>

class MainWindow;

class WebBridge : public QObject
{
    Q_OBJECT
public:
    explicit WebBridge(MainWindow *mw);

public slots:
    // navigation
    void goHome();
    void goWorkbench();

    // auth + profile
    QJsonObject login(const QString &username, const QString &password);
    QJsonObject registerUser(const QString &username, const QString &password, const QString &birthday);
    void logout();
    QJsonObject currentUser() const;

    // profile updates
    QJsonObject updateBirthday(const QString &birthday);
    QJsonObject chooseAndUpdateAvatar();

    // documents + workbench actions
    QJsonArray listDocuments() const;
    QJsonObject chooseDocumentsAndUpload();
    QJsonObject deleteDocument(int docId);
    QJsonObject clearDocuments();
    QJsonObject refreshDocuments();
    QJsonObject getDocumentContent(int docId) const;
    QJsonObject openDocumentInSystem(int docId) const;
    void setSelectedDocuments(const QJsonArray &docIds);

    // actions mapping to original Qt features (best-effort reuse)
    void runIntelligentAnalyze();
    void runFillTable();
    void runExport();
    void runHistory();
    void runMerge();
    void runStop();
    void runSendNL(const QString &text);
    QJsonArray getResultRows() const;
    QJsonObject clearResultRows();
    QJsonObject deleteResultRow(int rowIndex);
    QJsonObject deleteResultRows(const QJsonArray &rowIndices);
    QString getStatusText() const;

signals:
    void navigationRequested(const QString &page); // "index.html" / "work.html"
    void userChanged(const QJsonObject &user);
    void documentsChanged(const QJsonArray &docs);
    void statusChanged(const QString &text);

private:
    /** 以 MainWindow 为准（含仅通过 Qt 登录对话框登录时），避免与 m_userId 不同步导致列表为空 */
    int sessionUserId() const;

    MainWindow *m_mw;
    int m_userId = -1;
    QString m_username;
    QString m_avatar;
    QString m_birthday;
};

#endif // WEBBRIDGE_H

