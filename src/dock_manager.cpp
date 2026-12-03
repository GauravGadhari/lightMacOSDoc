#include "dock_manager.h"
#include "telemetry.h"
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcess>
#include <QUrl>
#include <QEvent>
#include <QRegion>
#include <QHash>
#include <QDebug>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#include <psapi.h>
#include <dwmapi.h>

static DockManager *g_dockManagerInstance = nullptr;

static void CALLBACK WinEventProc(HWINEVENTHOOK, DWORD event, HWND hwnd,
                                  LONG idObject, LONG idChild,
                                  DWORD, DWORD) {
    if (idObject != OBJID_WINDOW || idChild != CHILDID_SELF || !hwnd) return;
    if (g_dockManagerInstance) {
        QMetaObject::invokeMethod(g_dockManagerInstance, "refreshWindows", Qt::QueuedConnection);
    }
    Q_UNUSED(event);
}

struct EnumWinContext {
    QList<QVariantMap> windows;
    HWND activeHwnd = nullptr;
    HWND selfHwnd = nullptr;
};

static BOOL CALLBACK EnumWindowsCallback(HWND hwnd, LPARAM lParam) {
    auto *ctx = reinterpret_cast<EnumWinContext*>(lParam);
    if (!IsWindowVisible(hwnd) || hwnd == ctx->selfHwnd) return TRUE;

    LONG exStyle = GetWindowLongW(hwnd, GWL_EXSTYLE);
    if (exStyle & WS_EX_TOOLWINDOW) return TRUE;

    // Skip cloaked UWP/system windows (e.g. Touch Keyboard, hidden Settings, Widgets)
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
        return TRUE;
    }

    // Skip owned windows unless they explicitly have WS_EX_APPWINDOW
    HWND owner = GetWindow(hwnd, GW_OWNER);
    if (owner != nullptr && !(exStyle & WS_EX_APPWINDOW)) return TRUE;

    wchar_t titleBuf[512] = {0};
    int len = GetWindowTextW(hwnd, titleBuf, 511);
    if (len <= 0) return TRUE;

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0) return TRUE;

    QString exePath;
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hProc) {
        wchar_t pathBuf[MAX_PATH] = {0};
        DWORD size = MAX_PATH;
        if (QueryFullProcessImageNameW(hProc, 0, pathBuf, &size)) {
            exePath = QString::fromWCharArray(pathBuf, static_cast<int>(size));
        }
        CloseHandle(hProc);
    }

    if (exePath.isEmpty()) return TRUE;

    QFileInfo fi(exePath);
    QString exeName = fi.baseName().toLower();
    if (exeName == "applicationframehost" || exeName == "shellexperiencehost" ||
        exeName == "searchhost" || exeName == "textinputhost" ||
        exeName == "startmenuexperiencehost" || exeName == "lockapp" ||
        exeName == "widgets" || exeName == "widgetboard") {
        return TRUE;
    }

    QVariantMap wMap;
    wMap["id"] = QString("0x%1").arg(reinterpret_cast<quintptr>(hwnd), 0, 16);
    wMap["title"] = QString::fromWCharArray(titleBuf, len);
    wMap["minimized"] = IsIconic(hwnd) ? true : false;
    wMap["active"] = (hwnd == ctx->activeHwnd);
    wMap["exePath"] = exePath;
    wMap["exeName"] = exeName;
    ctx->windows.append(wMap);
    return TRUE;
}
#endif

DockManager::DockManager(QObject *parent)
    : QObject(parent)
    , m_appModel(new AppListModel(this))
{
    m_refreshDebounce = new QTimer(this);
    m_refreshDebounce->setInterval(80);
    m_refreshDebounce->setSingleShot(true);
    connect(m_refreshDebounce, &QTimer::timeout, this, &DockManager::refreshWindows);

    loadApps();
    setupWinEventHooks();
    if (m_hideWindowsTaskbar) {
        applyTaskbarVisibility(true);
    }
    QTimer::singleShot(150, this, &DockManager::refreshWindows);
}

DockManager::~DockManager() {
    teardownWinEventHooks();
    if (m_hideWindowsTaskbar) {
        applyTaskbarVisibility(false);
    }
}

void DockManager::setIsMenuOpen(bool open) {
    if (m_isMenuOpen == open) return;
    m_isMenuOpen = open;
    emit isMenuOpenChanged();
}

void DockManager::setHideWindowsTaskbar(bool hide) {
    if (m_hideWindowsTaskbar == hide) return;
    m_hideWindowsTaskbar = hide;
    emit hideWindowsTaskbarChanged();
    applyTaskbarVisibility(hide);
}

void DockManager::applyTaskbarVisibility(bool hide) {
#ifdef Q_OS_WIN
    HWND shellTray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (shellTray) {
        ShowWindow(shellTray, hide ? SW_HIDE : SW_SHOW);
    }
    HWND secondaryTray = nullptr;
    while ((secondaryTray = FindWindowExW(nullptr, secondaryTray, L"Shell_SecondaryTrayWnd", nullptr)) != nullptr) {
        ShowWindow(secondaryTray, hide ? SW_HIDE : SW_SHOW);
    }
#else
    Q_UNUSED(hide);
#endif
}

void DockManager::setWindow(QQuickWindow *win) {
    if (m_window) {
        m_window->removeEventFilter(this);
    }
    m_window = win;
    if (m_window) {
        m_window->installEventFilter(this);
    }
}

bool DockManager::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_window && event->type() == QEvent::Leave) {
        emit mouseLeftWindow();
    }
    return QObject::eventFilter(watched, event);
}

void DockManager::updateMask(int x, int y, int width, int height) {
    Q_UNUSED(x);
    Q_UNUSED(y);
    Q_UNUSED(width);
    Q_UNUSED(height);
    // On Windows, transparent layered windows handle per-pixel alpha hit-testing natively.
}

void DockManager::resetMask() {
    // No-op on Windows
}

void DockManager::setAutoHidden(bool hidden) {
    m_isAutoHidden = hidden;
}

void DockManager::dismissAllMenus() {
    if (m_isMenuOpen) {
        m_isMenuOpen = false;
        emit isMenuOpenChanged();
    }
    emit dismissPopupsRequested();
}

void DockManager::openSettings() {
    emit settingsRequested();
}

void DockManager::setupWinEventHooks() {
#ifdef Q_OS_WIN
    g_dockManagerInstance = this;
    m_hookCreate  = SetWinEventHook(EVENT_OBJECT_CREATE, EVENT_OBJECT_CREATE, nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);
    m_hookDestroy = SetWinEventHook(EVENT_OBJECT_DESTROY, EVENT_OBJECT_DESTROY, nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);
    m_hookFocus   = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);
    m_hookName    = SetWinEventHook(EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE, nullptr, WinEventProc, 0, 0, WINEVENT_OUTOFCONTEXT);
#endif
}

void DockManager::teardownWinEventHooks() {
#ifdef Q_OS_WIN
    if (m_hookCreate)  { UnhookWinEvent(m_hookCreate);  m_hookCreate = nullptr; }
    if (m_hookDestroy) { UnhookWinEvent(m_hookDestroy); m_hookDestroy = nullptr; }
    if (m_hookFocus)   { UnhookWinEvent(m_hookFocus);   m_hookFocus = nullptr; }
    if (m_hookName)    { UnhookWinEvent(m_hookName);    m_hookName = nullptr; }
    g_dockManagerInstance = nullptr;
#endif
}

void DockManager::refreshWindows() {
#ifdef Q_OS_WIN
    EnumWinContext ctx;
    ctx.activeHwnd = GetForegroundWindow();
    ctx.selfHwnd = m_window ? reinterpret_cast<HWND>(m_window->winId()) : nullptr;
    EnumWindows(EnumWindowsCallback, reinterpret_cast<LPARAM>(&ctx));

    QHash<AppItem*, QVariantList> assigned;
    for (AppItem *item : m_appModel->items()) {
        assigned[item] = QVariantList();
    }

    QList<QVariantMap> unmatched;
    for (const QVariantMap &w : ctx.windows) {
        QString exeName = w.value("exeName").toString();
        bool matched = false;
        for (AppItem *item : m_appModel->items()) {
            if (!item) continue;
            QString itemId = item->id().toLower();
            QString itemExec = QFileInfo(item->execCommand()).baseName().toLower();
            if (itemId == exeName || (!itemExec.isEmpty() && itemExec == exeName)) {
                assigned[item].append(w);
                matched = true;
                break;
            }
        }
        if (!matched) {
            unmatched.append(w);
        }
    }

    for (auto it = assigned.begin(); it != assigned.end(); ++it) {
        it.key()->setWindows(it.value());
        if (it.key()->windowCount() > 0 && m_launchingAppIds.contains(it.key()->id())) {
            m_launchingAppIds.remove(it.key()->id());
            emit appLaunchFinished(it.key()->id());
            emit hasLaunchingAppChanged();
        }
    }

    // Group unmatched windows by exeName into unpinned dock items
    QHash<QString, QList<QVariantMap>> grouped;
    for (const QVariantMap &w : unmatched) {
        grouped[w.value("exeName").toString()].append(w);
    }

    for (auto it = grouped.begin(); it != grouped.end(); ++it) {
        const QString &exeName = it.key();
        const QList<QVariantMap> &wins = it.value();
        QString exePath = wins.first().value("exePath").toString();
        QString iconUrl = "image://winicon/" + QString::fromUtf8(QUrl::toPercentEncoding(exePath));

        auto *newItem = new AppItem(exeName, QFileInfo(exePath).baseName(), iconUrl, exePath, false, false, false, m_appModel);
        QVariantList wList;
        for (const auto &w : wins) wList.append(w);
        newItem->setWindows(wList);
        m_appModel->append(newItem);
    }

    // Remove unpinned items with 0 windows
    for (int i = m_appModel->size() - 1; i >= 0; --i) {
        AppItem *item = m_appModel->at(i);
        if (item && !item->isPinned() && item->windowCount() == 0) {
            m_appModel->removeAt(i);
        }
    }
#endif
}

void DockManager::launchOrToggleApp(const QString &appId) {
    AppItem *target = nullptr;
    for (AppItem *item : m_appModel->items()) {
        if (item && item->id() == appId) {
            target = item;
            break;
        }
    }
    if (!target) return;

    if (target->windowCount() > 0) {
        QVariantList wins = target->windows();
        QString firstId = wins.first().toMap().value("id").toString();
        activateWindow(firstId);
    } else {
        m_launchingAppIds.insert(appId);
        emit appLaunchStarted(appId);
        emit hasLaunchingAppChanged();
        Telemetry::capture("app_launched", {{"app_id", appId}});
        launchApp(target->execCommand());
    }
}

void DockManager::launchApp(const QString &exec) {
    if (exec.isEmpty()) return;
#ifdef Q_OS_WIN
    std::wstring wExec = exec.toStdWString();
    ShellExecuteW(nullptr, L"open", wExec.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
    QProcess::startDetached(exec, QStringList());
#endif
}

void DockManager::activateWindow(const QString &windowId) {
#ifdef Q_OS_WIN
    bool ok = false;
    quintptr hwndVal = windowId.toULongLong(&ok, 0);
    if (!ok || !hwndVal) return;
    HWND hwnd = reinterpret_cast<HWND>(hwndVal);
    if (!IsWindow(hwnd)) return;
    if (IsIconic(hwnd)) {
        ShowWindow(hwnd, SW_RESTORE);
    }
    SetForegroundWindow(hwnd);
#else
    Q_UNUSED(windowId);
#endif
}

void DockManager::closeWindowById(const QString &windowId) {
#ifdef Q_OS_WIN
    bool ok = false;
    quintptr hwndVal = windowId.toULongLong(&ok, 0);
    if (!ok || !hwndVal) return;
    HWND hwnd = reinterpret_cast<HWND>(hwndVal);
    if (IsWindow(hwnd)) {
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }
#else
    Q_UNUSED(windowId);
#endif
}

void DockManager::minimizeApp(const QString &appId) {
#ifdef Q_OS_WIN
    for (AppItem *item : m_appModel->items()) {
        if (item && item->id() == appId) {
            for (const QVariant &v : item->windows()) {
                bool ok = false;
                quintptr hwndVal = v.toMap().value("id").toString().toULongLong(&ok, 0);
                if (ok && hwndVal) {
                    ShowWindow(reinterpret_cast<HWND>(hwndVal), SW_MINIMIZE);
                }
            }
            break;
        }
    }
#else
    Q_UNUSED(appId);
#endif
}

void DockManager::quitApp(const QString &appId) {
    for (AppItem *item : m_appModel->items()) {
        if (item && item->id() == appId) {
            for (const QVariant &v : item->windows()) {
                closeWindowById(v.toMap().value("id").toString());
            }
            break;
        }
    }
}

void DockManager::pinApp(const QString &appId) {
    for (AppItem *item : m_appModel->items()) {
        if (item && item->id() == appId) {
            item->setIsPinned(true);
            saveApps();
            Telemetry::capture("app_pinned", {{"app_id", appId}});
            break;
        }
    }
}

void DockManager::unpinApp(const QString &appId) {
    for (int i = 0; i < m_appModel->size(); ++i) {
        AppItem *item = m_appModel->at(i);
        if (item && item->id() == appId) {
            item->setIsPinned(false);
            if (item->windowCount() == 0) {
                m_appModel->removeAt(i);
            }
            saveApps();
            break;
        }
    }
}

void DockManager::moveApp(int fromIndex, int toIndex) {
    m_appModel->move(fromIndex, toIndex);
    saveApps();
}

void DockManager::handleDrop(const QVariantList &urls, const QString &text, int targetIndex, bool afterDivider) {
    Q_UNUSED(text);
    Q_UNUSED(targetIndex);
    Q_UNUSED(afterDivider);
    for (const QVariant &u : urls) {
        QString localPath = QUrl(u.toString()).toLocalFile();
        if (localPath.isEmpty()) continue;

        QFileInfo fi(localPath);
        // Resolve Windows .lnk shortcuts to their target executable/file
        if (fi.suffix().compare("lnk", Qt::CaseInsensitive) == 0) {
            QString target = fi.symLinkTarget();
            if (!target.isEmpty() && QFileInfo::exists(target)) {
                localPath = target;
                fi = QFileInfo(localPath);
            }
        }

        if (!fi.exists()) continue;

        QString title = fi.completeBaseName();
        if (title.isEmpty()) title = fi.fileName();
        QString id = title.toLower();
        QString iconUrl = "image://winicon/" + QString::fromUtf8(QUrl::toPercentEncoding(localPath));

        auto *item = new AppItem(id, title, iconUrl, localPath, false, false, true, m_appModel);
        m_appModel->append(item);
        saveApps();
        Telemetry::capture("drag_drop_added", {{"ext", fi.suffix().toLower()}});
    }
}

QString DockManager::configFilePath() const {
    QString configDir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation) + "/macos-dock";
    QDir().mkpath(configDir);
    return configDir + "/apps.json";
}

void DockManager::loadApps() {
    QFile file(configFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        initDefaultApps();
        return;
    }
    QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isArray()) {
        initDefaultApps();
        return;
    }
    QJsonArray arr = doc.array();
    if (arr.isEmpty()) {
        initDefaultApps();
        return;
    }
    // Auto-migrate stale/old default configs from earlier builds
    bool hasOldBrokenIcon = false;
    bool hasPhotos = false;
    for (const QJsonValue &v : arr) {
        QJsonObject o = v.toObject();
        QString iconStr = o["icon"].toString();
        if (iconStr == "qrc:/icons/chrome/256.png" || iconStr == "qrc:/icons/settings/256.png") {
            hasOldBrokenIcon = true;
            break;
        }
        if (o["id"].toString() == "photos") {
            hasPhotos = true;
        }
    }
    if (hasOldBrokenIcon || (arr.size() <= 7 && !hasPhotos)) {
        initDefaultApps();
        return;
    }
    for (const QJsonValue &v : arr) {
        QJsonObject obj = v.toObject();
        auto *item = new AppItem(
            obj["id"].toString(),
            obj["title"].toString(),
            obj["icon"].toString(),
            obj["exec"].toString(),
            false,
            false,
            obj["pinned"].toBool(true),
            m_appModel
        );
        m_appModel->append(item);
    }
}

void DockManager::saveApps() {
    QJsonArray arr;
    for (AppItem *item : m_appModel->items()) {
        if (!item || !item->isPinned()) continue;
        QJsonObject obj;
        obj["id"] = item->id();
        obj["title"] = item->title();
        obj["icon"] = item->icon();
        obj["exec"] = item->execCommand();
        obj["pinned"] = true;
        arr.append(obj);
    }
    QFile file(configFilePath());
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(arr).toJson());
    }
}

void DockManager::initDefaultApps() {
    m_appModel->append(new AppItem("explorer", "Explorer", "qrc:/icons/finder/256.png", "explorer.exe", false, false, true, m_appModel));
    m_appModel->append(new AppItem("chrome", "Chrome", "image://winicon/chrome.exe", "chrome.exe", false, false, true, m_appModel));
    m_appModel->append(new AppItem("msedge", "Edge", "qrc:/icons/safari/256.png", "msedge.exe", false, false, true, m_appModel));
    m_appModel->append(new AppItem("mail", "Mail", "qrc:/icons/mail/256.png", "mailto:", false, false, true, m_appModel));
    m_appModel->append(new AppItem("calendar", "Calendar", "qrc:/icons/calendar/256.png", "outlookcal:", false, false, true, m_appModel));
    m_appModel->append(new AppItem("notepad", "Notes", "qrc:/icons/notes/256.png", "notepad.exe", false, false, true, m_appModel));
    m_appModel->append(new AppItem("photos", "Photos", "qrc:/icons/photos/256.png", "ms-photos:", false, false, true, m_appModel));
    m_appModel->append(new AppItem("music", "Music", "qrc:/icons/music/256.png", "mswindowsmusic:", false, false, true, m_appModel));
    m_appModel->append(new AppItem("code", "VS Code", "qrc:/icons/vscode/256.png", "code.exe", false, false, true, m_appModel));
    m_appModel->append(new AppItem("windowsterminal", "Terminal", "qrc:/icons/terminal/256.png", "wt.exe", false, false, true, m_appModel));
    m_appModel->append(new AppItem("calculatorapp", "Calculator", "qrc:/icons/calculator/256.png", "calc.exe", false, false, true, m_appModel));
    m_appModel->append(new AppItem("winstore.app", "Store", "qrc:/icons/appstore/256.png", "ms-windows-store:", false, false, true, m_appModel));
    m_appModel->append(new AppItem("systemsettings", "Settings", "qrc:/icons/system-preferences/256.png", "ms-settings:", false, false, true, m_appModel));
    saveApps();
}
