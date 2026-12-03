#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QScreen>
#include <QIcon>
#include <QLockFile>
#include <QDir>
#include <QPixmapCache>
#include <QFile>
#include <QTextStream>
#include <QDateTime>
#include <QDebug>

#include "dock_manager.h"
#include "dwm_thumbnail_item.h"
#include "win_icon_provider.h"
#include "telemetry.h"
#include "updater.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

static void fileMessageHandler(QtMsgType type, const QMessageLogContext &, const QString &msg) {
    QFile f(QDir::tempPath() + "/macos-dock-windows.log");
    if (f.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&f);
        out << QDateTime::currentDateTime().toString("hh:mm:ss.zzz ") << msg << "\n";
    }
    if (type == QtCriticalMsg || type == QtFatalMsg) {
        Telemetry::capture("qml_error", {{"message", msg}});
    }
}

int main(int argc, char *argv[]) {
    qInstallMessageHandler(fileMessageHandler);
    QGuiApplication app(argc, argv);
    app.setApplicationName("macOS Dock");
    app.setOrganizationName("Antigravity");
    app.setWindowIcon(QIcon(":/icons/finder/256.png"));

    QString lockPath = QDir::tempPath() + "/macos-dock-windows.lock";
    QLockFile lockFile(lockPath);
    lockFile.setStaleLockTime(0);
    if (!lockFile.tryLock(200)) {
        qint64 oldPid = 0;
        QString host, appName;
        if (lockFile.getLockInfo(&oldPid, &host, &appName) && oldPid > 0) {
            qInfo() << "[macOS Dock] Replacing existing instance PID:" << oldPid;
#ifdef Q_OS_WIN
            HANDLE hProc = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, static_cast<DWORD>(oldPid));
            if (hProc) {
                TerminateProcess(hProc, 0);
                WaitForSingleObject(hProc, 2000);
                CloseHandle(hProc);
            }
#endif
        }
        if (!lockFile.tryLock(500)) {
            qWarning() << "[macOS Dock] Could not acquire lock after replacing old instance.";
            return 0;
        }
    }

    QQuickWindow::setDefaultAlphaBuffer(true);
    qmlRegisterType<DwmThumbnailItem>("MacDock.Windows", 1, 0, "DwmThumbnailItem");

    const QString appVersion = QStringLiteral("1.0.2");
    Telemetry::init(QStringLiteral("phc_qMjmmVNfBvqvvKeRCXSNM6FDNBU4Ehm79j9iGC8kMpCZ"), appVersion);

    Updater updater;
    updater.startPeriodicChecks(appVersion);

    DockManager dockManager;
    QScreen *screen = QGuiApplication::primaryScreen();
    int screenWidth = screen ? screen->geometry().width() : 1920;
    int screenHeight = screen ? screen->geometry().height() : 1080;

    QQmlApplicationEngine engine;
    QPixmapCache::setCacheLimit(16 * 1024);

    auto *iconProvider = new WinIconProvider();
    engine.addImageProvider(QStringLiteral("winicon"), iconProvider);
    dockManager.setQmlEngine(&engine);

    engine.rootContext()->setContextProperty("isWayland", false);
    engine.rootContext()->setContextProperty("isWindows", true);
    engine.rootContext()->setContextProperty("dockManager", &dockManager);
    engine.rootContext()->setContextProperty("realScreenWidth", screenWidth);
    engine.rootContext()->setContextProperty("realScreenHeight", screenHeight);

    const QUrl url(QStringLiteral("qrc:/qml/Main.qml"));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated,
                     &app, [url, &dockManager](QObject *obj, const QUrl &objUrl) {
        if (!obj && url == objUrl) {
            QCoreApplication::exit(-1);
        }
        if (auto *window = qobject_cast<QQuickWindow*>(obj)) {
            dockManager.setWindow(window);
        }
    }, Qt::QueuedConnection);

    engine.load(url);
    return app.exec();
}
