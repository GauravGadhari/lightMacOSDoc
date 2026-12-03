#ifndef TELEMETRY_H
#define TELEMETRY_H

#include <QString>
#include <QVariantMap>

class Telemetry {
public:
    static void init(const QString &apiKey, const QString &appVersion);
    static void capture(const QString &event, const QVariantMap &properties = QVariantMap());
    static void installCrashHandler();
    static void flushPendingCrash();
    static QString distinctId();

private:
    static void postAsync(const QByteArray &jsonPayload);
    static QString s_apiKey;
    static QString s_appVersion;
    static QString s_distinctId;
};

#endif // TELEMETRY_H
