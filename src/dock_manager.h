#ifndef DOCK_MANAGER_H
#define DOCK_MANAGER_H

#include <QObject>
#include <QQuickWindow>
#include <QQmlApplicationEngine>
#include <QTimer>
#include <QSet>
#include <QVariantList>
#include "app_list_model.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

class DockManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(AppListModel* appsModel READ appsModel CONSTANT)
    Q_PROPERTY(double baseIconWidth READ baseIconWidth CONSTANT)
    Q_PROPERTY(double maxMagnification READ maxMagnification CONSTANT)
    Q_PROPERTY(bool isDarkTheme READ isDarkTheme NOTIFY isDarkThemeChanged)
    Q_PROPERTY(bool isMenuOpen READ isMenuOpen WRITE setIsMenuOpen NOTIFY isMenuOpenChanged)
    Q_PROPERTY(bool hasLaunchingApp READ hasLaunchingApp NOTIFY hasLaunchingAppChanged)
    Q_PROPERTY(bool hideWindowsTaskbar READ hideWindowsTaskbar WRITE setHideWindowsTaskbar NOTIFY hideWindowsTaskbarChanged)

public:
    explicit DockManager(QObject *parent = nullptr);
    ~DockManager() override;

    AppListModel* appsModel() const { return m_appModel; }
    double baseIconWidth() const { return 57.6; }
    double maxMagnification() const { return 2.0; }
    bool isDarkTheme() const { return m_isDarkTheme; }
    bool isMenuOpen() const { return m_isMenuOpen; }
    void setIsMenuOpen(bool open);
    bool hasLaunchingApp() const { return !m_launchingAppIds.isEmpty(); }
    bool hideWindowsTaskbar() const { return m_hideWindowsTaskbar; }
    void setHideWindowsTaskbar(bool hide);

    void setQmlEngine(QQmlApplicationEngine *engine) { m_qmlEngine = engine; }

    Q_INVOKABLE void setWindow(QQuickWindow *win);
    Q_INVOKABLE void updateMask(int x, int y, int width, int height);
    Q_INVOKABLE void resetMask();
    Q_INVOKABLE void setAutoHidden(bool hidden);
    Q_INVOKABLE void dismissAllMenus();

    Q_INVOKABLE void launchOrToggleApp(const QString &appId);
    Q_INVOKABLE void launchApp(const QString &exec);
    Q_INVOKABLE void activateWindow(const QString &windowId);
    Q_INVOKABLE void closeWindowById(const QString &windowId);
    Q_INVOKABLE void minimizeApp(const QString &appId);
    Q_INVOKABLE void quitApp(const QString &appId);
    Q_INVOKABLE void pinApp(const QString &appId);
    Q_INVOKABLE void unpinApp(const QString &appId);
    Q_INVOKABLE void moveApp(int fromIndex, int toIndex);
    Q_INVOKABLE void handleDrop(const QVariantList &urls, const QString &text, int targetIndex, bool afterDivider);
    Q_INVOKABLE void openSettings();

public slots:
    void refreshWindows();

signals:
    void isDarkThemeChanged();
    void isMenuOpenChanged();
    void hasLaunchingAppChanged();
    void hideWindowsTaskbarChanged();
    void dismissPopupsRequested();
    void mouseLeftWindow();
    void appLaunchStarted(const QString &appId);
    void appLaunchFinished(const QString &appId);
    void appSwitched(const QString &appId);
    void settingsRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QString configFilePath() const;
    void loadApps();
    void saveApps();
    void initDefaultApps();
    void setupWinEventHooks();
    void teardownWinEventHooks();
    void applyTaskbarVisibility(bool hide);

    AppListModel *m_appModel = nullptr;
    QQuickWindow *m_window = nullptr;
    QQmlApplicationEngine *m_qmlEngine = nullptr;

    bool m_isDarkTheme = true;
    bool m_isMenuOpen = false;
    bool m_isAutoHidden = false;
    bool m_hideWindowsTaskbar = true;
    QSet<QString> m_launchingAppIds;
    QTimer *m_refreshDebounce = nullptr;

#ifdef Q_OS_WIN
    HWINEVENTHOOK m_hookCreate = nullptr;
    HWINEVENTHOOK m_hookDestroy = nullptr;
    HWINEVENTHOOK m_hookFocus = nullptr;
    HWINEVENTHOOK m_hookName = nullptr;
#endif
};

#endif // DOCK_MANAGER_H
