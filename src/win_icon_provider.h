#ifndef WIN_ICON_PROVIDER_H
#define WIN_ICON_PROVIDER_H

#include <QQuickImageProvider>
#include <QHash>
#include <QMutex>
#include <QImage>

class WinIconProvider : public QQuickImageProvider {
public:
    WinIconProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

private:
    QImage extractIconFromExe(const QString &exePath, int desiredSize);
    QHash<QString, QImage> m_cache;
    QMutex m_mutex;
};

#endif // WIN_ICON_PROVIDER_H
