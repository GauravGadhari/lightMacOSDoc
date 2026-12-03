#ifndef UPDATER_H
#define UPDATER_H

#include <QObject>
#include <QString>

class Updater : public QObject {
    Q_OBJECT
public:
    explicit Updater(QObject *parent = nullptr);
    void startPeriodicChecks(const QString &currentVersion);
    void checkNow(const QString &currentVersion);

private:
    QString m_currentVersion;
};

#endif // UPDATER_H
