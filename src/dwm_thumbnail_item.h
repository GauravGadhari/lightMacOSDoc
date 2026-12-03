#ifndef DWM_THUMBNAIL_ITEM_H
#define DWM_THUMBNAIL_ITEM_H

#include <QQuickItem>
#include <QQuickWindow>
#include <QSize>

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif

class DwmThumbnailItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QString windowId READ windowId WRITE setWindowId NOTIFY windowIdChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(QSize streamSize READ streamSize NOTIFY streamSizeChanged)

public:
    explicit DwmThumbnailItem(QQuickItem *parent = nullptr);
    ~DwmThumbnailItem() override;

    QString windowId() const { return m_windowId; }
    void setWindowId(const QString &id);

    bool ready() const { return m_ready; }
    QSize streamSize() const { return m_streamSize; }

signals:
    void windowIdChanged();
    void readyChanged();
    void streamSizeChanged();

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData &value) override;

private slots:
    void updateThumbnail();

private:
    void registerThumbnail();
    void unregisterThumbnail();

    QString m_windowId;
    bool m_ready = false;
    QSize m_streamSize;
    QTimer *m_syncTimer = nullptr;

#ifdef Q_OS_WIN
    HTHUMBNAIL m_thumb = nullptr;
#endif
};

#endif // DWM_THUMBNAIL_ITEM_H
