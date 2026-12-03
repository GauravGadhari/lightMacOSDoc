#include "telemetry.h"
#include <QSettings>
#include <QCryptographicHash>
#include <QSysInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDir>
#include <QFile>
#include <QDateTime>
#include <thread>

#ifdef Q_OS_WIN
#include <windows.h>
#include <winhttp.h>
#endif

QString Telemetry::s_apiKey;
QString Telemetry::s_appVersion;
QString Telemetry::s_distinctId;

QString Telemetry::distinctId() {
    if (!s_distinctId.isEmpty()) return s_distinctId;
#ifdef Q_OS_WIN
    QSettings reg(QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Cryptography"), QSettings::NativeFormat);
    QString guid = reg.value(QStringLiteral("MachineGuid")).toString();
    if (!guid.isEmpty()) {
        s_distinctId = QString::fromLatin1(QCryptographicHash::hash(guid.toUtf8(), QCryptographicHash::Sha256).toHex().left(24));
        return s_distinctId;
    }
#endif
    s_distinctId = QStringLiteral("win-unknown");
    return s_distinctId;
}

void Telemetry::init(const QString &apiKey, const QString &appVersion) {
    s_apiKey = apiKey;
    s_appVersion = appVersion;
    distinctId();
    installCrashHandler();
    flushPendingCrash();

    QVariantMap props;
    props["os"] = QSysInfo::prettyProductName();
    props["arch"] = QSysInfo::currentCpuArchitecture();
    props["app_version"] = s_appVersion;
    capture("app_started", props);
}

void Telemetry::capture(const QString &event, const QVariantMap &properties) {
    if (s_apiKey.isEmpty()) return;

    QJsonObject propsObj = QJsonObject::fromVariantMap(properties);
    propsObj["$os"] = "Windows";
    propsObj["app_version"] = s_appVersion;

    QJsonObject payload;
    payload["api_key"] = s_apiKey;
    payload["event"] = event;
    payload["distinct_id"] = distinctId();
    payload["properties"] = propsObj;
    payload["timestamp"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    postAsync(QJsonDocument(payload).toJson(QJsonDocument::Compact));
}

void Telemetry::postAsync(const QByteArray &jsonPayload) {
#ifdef Q_OS_WIN
    std::string body(jsonPayload.constData(), static_cast<size_t>(jsonPayload.size()));
    std::thread([body]() {
        HINTERNET hSession = WinHttpOpen(L"macOS-Dock-Windows/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                         WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!hSession) return;

        HINTERNET hConnect = WinHttpConnect(hSession, L"us.i.posthog.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (hConnect) {
            HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", L"/capture/",
                                                    nullptr, WINHTTP_NO_REFERER,
                                                    WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                    WINHTTP_FLAG_SECURE);
            if (hRequest) {
                const wchar_t *headers = L"Content-Type: application/json\r\n";
                WinHttpSendRequest(hRequest, headers, static_cast<DWORD>(-1L),
                                   const_cast<char*>(body.data()),
                                   static_cast<DWORD>(body.size()),
                                   static_cast<DWORD>(body.size()), 0);
                WinHttpReceiveResponse(hRequest, nullptr);
                WinHttpCloseHandle(hRequest);
            }
            WinHttpCloseHandle(hConnect);
        }
        WinHttpCloseHandle(hSession);
    }).detach();
#else
    Q_UNUSED(jsonPayload);
#endif
}

#ifdef Q_OS_WIN
static LONG WINAPI CrashFilter(EXCEPTION_POINTERS *exInfo) {
    QJsonObject crash;
    crash["exception_code"] = QString("0x%1").arg(exInfo->ExceptionRecord->ExceptionCode, 8, 16, QChar('0'));
    crash["exception_address"] = QString("0x%1").arg(reinterpret_cast<quintptr>(exInfo->ExceptionRecord->ExceptionAddress), 0, 16);
    crash["timestamp"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    QFile f(QDir::tempPath() + "/macos-dock-crash.json");
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(crash).toJson(QJsonDocument::Compact));
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

void Telemetry::installCrashHandler() {
#ifdef Q_OS_WIN
    SetUnhandledExceptionFilter(CrashFilter);
#endif
}

void Telemetry::flushPendingCrash() {
    QString crashPath = QDir::tempPath() + "/macos-dock-crash.json";
    QFile f(crashPath);
    if (!f.exists()) return;
    if (f.open(QIODevice::ReadOnly)) {
        QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        f.close();
        if (doc.isObject()) {
            capture("app_crashed", doc.object().toVariantMap());
        }
    }
    QFile::remove(crashPath);
}
