#include "updater.h"
#include "telemetry.h"
#include <QCoreApplication>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QVersionNumber>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QUrl>
#include <QDebug>
#include <thread>

#ifdef Q_OS_WIN
#include <windows.h>
#include <winhttp.h>
#endif

Updater::Updater(QObject *parent) : QObject(parent) {}

void Updater::startPeriodicChecks(const QString &currentVersion) {
    m_currentVersion = currentVersion;
    QTimer::singleShot(5000, this, [this]() { checkNow(m_currentVersion); });

    auto *timer = new QTimer(this);
    timer->setInterval(4 * 60 * 60 * 1000); // every 4 hours
    connect(timer, &QTimer::timeout, this, [this]() { checkNow(m_currentVersion); });
    timer->start();
}

#ifdef Q_OS_WIN
static QByteArray winHttpGet(const QUrl &url, int redirects = 0) {
    if (redirects > 5) return QByteArray();

    HINTERNET hSession = WinHttpOpen(L"macOS-Dock-Updater/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return QByteArray();

    std::wstring host = url.host().toStdWString();
    std::wstring path = url.path().toStdWString();
    if (url.hasQuery()) {
        path += L"?" + url.query().toStdWString();
    }

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    QByteArray result;
    if (hConnect) {
        HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"GET", path.c_str(),
                                                nullptr, WINHTTP_NO_REFERER,
                                                WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                WINHTTP_FLAG_SECURE);
        if (hRequest) {
            const wchar_t *headers = L"Accept: application/vnd.github+json\r\nUser-Agent: macOS-Dock-Windows\r\n";
            if (WinHttpSendRequest(hRequest, headers, static_cast<DWORD>(-1L), nullptr, 0, 0, 0) &&
                WinHttpReceiveResponse(hRequest, nullptr)) {

                DWORD statusCode = 0;
                DWORD statusSize = sizeof(statusCode);
                WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                    WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX);

                if (statusCode >= 300 && statusCode < 400) {
                    wchar_t locBuf[2048] = {0};
                    DWORD locSize = sizeof(locBuf);
                    if (WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_LOCATION,
                                            WINHTTP_HEADER_NAME_BY_INDEX, locBuf, &locSize, WINHTTP_NO_HEADER_INDEX)) {
                        WinHttpCloseHandle(hRequest);
                        WinHttpCloseHandle(hConnect);
                        WinHttpCloseHandle(hSession);
                        return winHttpGet(QUrl(QString::fromWCharArray(locBuf)), redirects + 1);
                    }
                }

                if (statusCode == 200) {
                    DWORD avail = 0;
                    while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0) {
                        QByteArray chunk(static_cast<int>(avail), Qt::Uninitialized);
                        DWORD read = 0;
                        if (WinHttpReadData(hRequest, chunk.data(), avail, &read) && read > 0) {
                            result.append(chunk.constData(), static_cast<int>(read));
                        } else {
                            break;
                        }
                    }
                }
            }
            WinHttpCloseHandle(hRequest);
        }
        WinHttpCloseHandle(hConnect);
    }
    WinHttpCloseHandle(hSession);
    return result;
}
#endif

void Updater::checkNow(const QString &currentVersion) {
#ifdef Q_OS_WIN
    QString appDir = QCoreApplication::applicationDirPath();
    QString exePath = QCoreApplication::applicationFilePath();
    DWORD pid = GetCurrentProcessId();

    std::thread([currentVersion, appDir, exePath, pid]() {
        QByteArray jsonBytes = winHttpGet(QUrl(QStringLiteral("https://api.github.com/repos/GauravGadhari/lightMacOSDoc/releases/latest")));
        if (jsonBytes.isEmpty()) return;

        QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
        if (!doc.isObject()) return;
        QJsonObject obj = doc.object();

        QString tag = obj["tag_name"].toString();
        if (tag.startsWith('v') || tag.startsWith('V')) tag = tag.mid(1);

        QVersionNumber latestVer = QVersionNumber::fromString(tag);
        QVersionNumber curVer = QVersionNumber::fromString(currentVersion);
        if (latestVer.isNull() || latestVer <= curVer) return;

        QString downloadUrl;
        QJsonArray assets = obj["assets"].toArray();
        for (const QJsonValue &a : assets) {
            QJsonObject asset = a.toObject();
            QString name = asset["name"].toString();
            if (name.endsWith(".zip", Qt::CaseInsensitive) && name.contains("windows", Qt::CaseInsensitive)) {
                downloadUrl = asset["browser_download_url"].toString();
                break;
            }
        }
        if (downloadUrl.isEmpty()) return;

        QByteArray zipData = winHttpGet(QUrl(downloadUrl));
        if (zipData.size() < 100000) return;

        QString zipPath = QDir::tempPath() + "/macos-dock-update.zip";
        QFile zipFile(zipPath);
        if (!zipFile.open(QIODevice::WriteOnly)) return;
        zipFile.write(zipData);
        zipFile.close();

        QVariantMap props;
        props["from_version"] = currentVersion;
        props["to_version"] = tag;
        Telemetry::capture("ota_update_started", props);

        QString cmdPath = QDir::tempPath() + "/macos-dock-apply-update.cmd";
        QFile cmdFile(cmdPath);
        if (cmdFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QString nativeZip = QDir::toNativeSeparators(zipPath);
            QString nativeDir = QDir::toNativeSeparators(appDir);
            QString nativeExe = QDir::toNativeSeparators(exePath);

            QByteArray script;
            script += "@echo off\r\n";
            script += QString("taskkill /F /PID %1 >nul 2>&1\r\n").arg(pid).toUtf8();
            script += "timeout /t 1 /nobreak >nul\r\n";
            script += QString("powershell -NoProfile -WindowStyle Hidden -Command \"Expand-Archive -LiteralPath '%1' -DestinationPath '%2' -Force\"\r\n")
                          .arg(nativeZip, nativeDir).toUtf8();
            script += QString("del /f /q \"%1\" >nul 2>&1\r\n").arg(nativeZip).toUtf8();
            script += QString("start \"\" \"%1\"\r\n").arg(nativeExe).toUtf8();
            script += "del \"%~f0\"\r\n";
            cmdFile.write(script);
            cmdFile.close();

            QProcess::startDetached("cmd.exe", {"/c", cmdPath});
        }
    }).detach();
#else
    Q_UNUSED(currentVersion);
#endif
}
