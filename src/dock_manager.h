#pragma once

#include <QObject>
#include <QList>
#include <QTimer>
#include <QProcess>
#include <QQuickWindow>
#include <QRegion>
#include <QUrl>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDBusConnection>
#include <QTemporaryFile>
#include <QVariantList>
#include <QSet>
#include <QDateTime>
#include "app_item.h"
#include "app_list_model.h"

class WindowPreviewProvider;
class QQmlApplicationEngine;

class DockManager : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.MacOSDock")

    Q_PROPERTY(QAbstractItemModel* appsModel READ appsModel CONSTANT)
    Q_PROPERTY(QList<QObject*> apps READ apps NOTIFY appsChanged)
    Q_PROPERTY(int appCount READ appCount NOTIFY appsChanged)
    Q_PROPERTY(bool isDarkTheme READ isDarkTheme WRITE setIsDarkTheme NOTIFY isDarkThemeChanged)
    Q_PROPERTY(bool isAutostartEnabled READ isAutostartEnabled WRITE setAutostartEnabled NOTIFY autostartEnabledChanged)
    Q_PROPERTY(double baseIconWidth READ baseIconWidth WRITE setBaseIconWidth NOTIFY baseIconWidthChanged)
    Q_PROPERTY(double maxMagnification READ maxMagnification WRITE setMaxMagnification NOTIFY maxMagnificationChanged)
    Q_PROPERTY(double zoomSpread READ zoomSpread WRITE setZoomSpread NOTIFY zoomSpreadChanged)
    Q_PROPERTY(double springStiffness READ springStiffness WRITE setSpringStiffness NOTIFY springStiffnessChanged)
    Q_PROPERTY(double springDamping READ springDamping WRITE setSpringDamping NOTIFY springDampingChanged)
    Q_PROPERTY(bool bounceEnabled READ bounceEnabled WRITE setBounceEnabled NOTIFY bounceEnabledChanged)
    Q_PROPERTY(double bounceHeight READ bounceHeight WRITE setBounceHeight NOTIFY bounceHeightChanged)
    Q_PROPERTY(double zoomTiltDegrees READ zoomTiltDegrees WRITE setZoomTiltDegrees NOTIFY zoomTiltDegreesChanged)
    Q_PROPERTY(double glassOpacity READ glassOpacity WRITE setGlassOpacity NOTIFY glassOpacityChanged)
    Q_PROPERTY(double dockRadius READ dockRadius WRITE setDockRadius NOTIFY dockRadiusChanged)
    Q_PROPERTY(bool isMenuOpen READ isMenuOpen WRITE setIsMenuOpen NOTIFY isMenuOpenChanged)
    Q_PROPERTY(bool isDockPinned READ isDockPinned WRITE setIsDockPinned NOTIFY isDockPinnedChanged)
    Q_PROPERTY(bool hasLaunchingApp READ hasLaunchingApp NOTIFY hasLaunchingAppChanged)

public:
    explicit DockManager(QObject *parent = nullptr);
    ~DockManager() override;

    QAbstractItemModel* appsModel() const { return m_appModel; }
    QList<QObject*> apps() const;
    int appCount() const;
    bool isDarkTheme() const { return m_isDarkTheme; }
    bool isAutostartEnabled() const;
    double baseIconWidth() const { return m_baseIconWidth; }
    double maxMagnification() const { return m_maxMagnification; }
    double zoomSpread() const { return m_zoomSpread; }
    double springStiffness() const { return m_springStiffness; }
    double springDamping() const { return m_springDamping; }
    bool bounceEnabled() const { return m_bounceEnabled; }
    double bounceHeight() const { return m_bounceHeight; }
    double zoomTiltDegrees() const { return m_zoomTiltDegrees; }
    double glassOpacity() const { return m_glassOpacity; }
    double dockRadius() const { return m_dockRadius; }
    bool isMenuOpen() const { return m_isMenuOpen; }
    bool isDockPinned() const { return m_isDockPinned; }
    bool hasLaunchingApp() const { return !m_launchingAppIds.isEmpty(); }

    void setIsDarkTheme(bool isDark);
    void setAutostartEnabled(bool enabled);
    void setBaseIconWidth(double width);
    void setMaxMagnification(double mag);
    void setZoomSpread(double spread);
    void setSpringStiffness(double stiffness);
    void setSpringDamping(double damping);
    void setBounceEnabled(bool enabled);
    void setBounceHeight(double height);
    void setZoomTiltDegrees(double deg);
    void setGlassOpacity(double opacity);
    void setDockRadius(double radius);
    Q_INVOKABLE void resetPhysicsDefaults();
    Q_INVOKABLE void openSettings();
    Q_INVOKABLE void setIsMenuOpen(bool open);
    Q_INVOKABLE void setIsDockPinned(bool pinned);
    Q_INVOKABLE void toggleDockPinned();

    Q_INVOKABLE void toggleAutostart();

    Q_INVOKABLE void setWindow(QQuickWindow *win);
    Q_INVOKABLE void updateMask(int x, int y, int width, int height);
    Q_INVOKABLE void updateBlurRegion(int x, int y, int width, int height, int radius = 18);
    Q_INVOKABLE void resetMask();
    Q_INVOKABLE void setAutoHidden(bool hidden);
    Q_INVOKABLE void trimMemory();

    void setPreviewProvider(WindowPreviewProvider *provider) { m_previewProvider = provider; }
    void setQmlEngine(QQmlApplicationEngine *engine) { m_qmlEngine = engine; }

    // ── Customization & Management ──
    Q_INVOKABLE void moveApp(int fromIndex, int toIndex);
    Q_INVOKABLE void removeApp(int index);
    Q_INVOKABLE void removeAppById(const QString &id);
    Q_INVOKABLE void addApp(const QString &id, const QString &title, const QString &icon, const QString &execCommand, bool dockBreaksBefore = false, int insertIndex = -1);
    Q_INVOKABLE void addAppsFromUrls(const QList<QUrl> &urls, int insertIndex = -1, bool placeAfterDivider = false);
    Q_INVOKABLE void addAppFromText(const QString &text, int insertIndex = -1, bool placeAfterDivider = false);
    Q_INVOKABLE void handleDrop(const QList<QUrl> &urls, const QString &text, int insertIndex = -1, bool placeAfterDivider = false);
    Q_INVOKABLE void toggleDividerBefore(const QString &id);
    Q_INVOKABLE void resetToDefaultApps();
    Q_INVOKABLE void cleanupKWinWindowTracker();
    Q_INVOKABLE void finalizeRemoveApp(const QString &id);

public Q_SLOTS:
    void updateWindows(const QString &json);
    void launchOrToggleApp(const QString &id);
    void launchNewInstance(const QString &id);
    void minimizeApp(const QString &id);
    void closeApp(const QString &id);
    void activateWindow(const QString &windowId);
    void closeWindowById(const QString &windowId);
    void pinApp(const QString &id);
    void unpinApp(const QString &id);
    void showAllWindows(const QString &id);
    void dismissAllMenus();
    void launchCommand(const QString &command);
    void quitDock();
    void refreshRunningStatus();

signals:
    void appsChanged();
    void isDarkThemeChanged();
    void autostartEnabledChanged();
    void baseIconWidthChanged();
    void maxMagnificationChanged();
    void zoomSpreadChanged();
    void springStiffnessChanged();
    void springDampingChanged();
    void bounceEnabledChanged();
    void bounceHeightChanged();
    void zoomTiltDegreesChanged();
    void glassOpacityChanged();
    void dockRadiusChanged();
    void settingsRequested();
    void isMenuOpenChanged();
    void isDockPinnedChanged();
    void dismissPopupsRequested();
    void appLaunched(const QString &id);
    void appLaunchStarted(const QString &id);
    void appSwitched(const QString &id);
    void appLaunchFinished(const QString &id);
    void hasLaunchingAppChanged();
    void mouseLeftWindow();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void initDefaultApps();
    void saveApps();
    bool loadApps();
    QString configFilePath() const;
    QString parseDesktopFile(const QString &path, QString &title, QString &icon, QString &exec);
    QString resolveSystemIcon(const QString &iconName);
    QString findDesktopFilePath(const QString &nameOrPath);
    QString resolveFolderIcon(const class QFileInfo &fi);
    QString resolveMimeIcon(const class QFileInfo &fi);
    QString createSquircleIconFromImage(const class QImage &srcImg, const QString &cacheKey, bool addVideoPlayBadge = false);
    QString extractVideoSquircleIcon(const QString &videoPath, const QString &cacheKey);
    QString createTextSnippetIcon(const QString &text, const QString &cacheKey);
    QString createDocumentBadgeIcon(const QString &ext, const QString &cacheKey);
    bool addSingleLocalPath(const QString &localPath, int &insertIndex, bool &placeAfterDivider);
    QString getAppQuery(const QString &id);
    void setupKWinWindowTracker();
    void checkTrackerHealth();
    void matchWindowsToApps(const QJsonArray &windowList);
    bool executeKWinAction(const QString &scriptCode);
    bool runKWinScript(const QString &scriptCode, QString *outResult = nullptr);

    AppListModel *m_appModel = nullptr;
    WindowPreviewProvider *m_previewProvider = nullptr;
    QQmlApplicationEngine *m_qmlEngine = nullptr;
    QSet<QString> m_launchingAppIds;
    QTimer *m_pollTimer = nullptr;
    QQuickWindow *m_window = nullptr;
    int m_kwinTrackerScriptId = -1;
    bool m_isDarkTheme = true;
    bool m_isAutoHidden = false;
    bool m_isMenuOpen = false;
    bool m_isDockPinned = false;
    double m_baseIconWidth = 57.6;
    double m_maxMagnification = 2.0;
    double m_zoomSpread = 6.0;
    double m_springStiffness = 0.12;
    double m_springDamping = 0.47;
    bool m_bounceEnabled = true;
    double m_bounceHeight = 22.0;
    double m_zoomTiltDegrees = 0.0;
    double m_glassOpacity = 0.44;
    double m_dockRadius = 18.0;
    QDateTime m_lastWindowUpdateTime;
    QString m_lastWindowSummary;
};
