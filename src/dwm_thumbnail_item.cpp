#include "dwm_thumbnail_item.h"
#include <QTimer>

DwmThumbnailItem::DwmThumbnailItem(QQuickItem *parent)
    : QQuickItem(parent)
{
    m_syncTimer = new QTimer(this);
    m_syncTimer->setInterval(16);
    connect(m_syncTimer, &QTimer::timeout, this, &DwmThumbnailItem::updateThumbnail);

    connect(this, &QQuickItem::visibleChanged, this, [this]() {
        if (isVisible()) m_syncTimer->start();
        else m_syncTimer->stop();
        updateThumbnail();
    });
    connect(this, &QQuickItem::opacityChanged, this, &DwmThumbnailItem::updateThumbnail);
}

DwmThumbnailItem::~DwmThumbnailItem() {
    unregisterThumbnail();
}

void DwmThumbnailItem::setWindowId(const QString &id) {
    if (m_windowId == id) return;
    m_windowId = id;
    emit windowIdChanged();
    unregisterThumbnail();
    registerThumbnail();
}

void DwmThumbnailItem::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    updateThumbnail();
}

void DwmThumbnailItem::itemChange(ItemChange change, const ItemChangeData &value) {
    QQuickItem::itemChange(change, value);
    if (change == ItemSceneChange) {
        unregisterThumbnail();
        if (value.window) {
            QTimer::singleShot(0, this, &DwmThumbnailItem::registerThumbnail);
        }
    }
}

void DwmThumbnailItem::registerThumbnail() {
#ifdef Q_OS_WIN
    if (m_thumb || m_windowId.isEmpty() || !window()) return;

    bool ok = false;
    quintptr hwndVal = m_windowId.toULongLong(&ok, 0);
    if (!ok || hwndVal == 0) return;

    HWND srcHwnd = reinterpret_cast<HWND>(hwndVal);
    HWND destHwnd = reinterpret_cast<HWND>(window()->winId());
    if (!srcHwnd || !destHwnd || !IsWindow(srcHwnd)) return;

    HRESULT hr = DwmRegisterThumbnail(destHwnd, srcHwnd, &m_thumb);
    if (SUCCEEDED(hr) && m_thumb) {
        SIZE srcSize{};
        if (SUCCEEDED(DwmQueryThumbnailSourceSize(m_thumb, &srcSize))) {
            m_streamSize = QSize(srcSize.cx, srcSize.cy);
            emit streamSizeChanged();
        }
        m_ready = true;
        emit readyChanged();
        if (isVisible()) m_syncTimer->start();
        updateThumbnail();
    }
#endif
}

void DwmThumbnailItem::unregisterThumbnail() {
#ifdef Q_OS_WIN
    if (m_thumb) {
        DwmUnregisterThumbnail(m_thumb);
        m_thumb = nullptr;
    }
#endif
    if (m_ready) {
        m_ready = false;
        emit readyChanged();
    }
}

void DwmThumbnailItem::updateThumbnail() {
#ifdef Q_OS_WIN
    if (!m_thumb || !window()) return;

    qreal dpr = window()->devicePixelRatio();
    QRectF sceneRect = mapRectToScene(QRectF(0, 0, width(), height()));

    RECT destRect;
    destRect.left   = qRound(sceneRect.left() * dpr);
    destRect.top    = qRound(sceneRect.top() * dpr);
    destRect.right  = qRound(sceneRect.right() * dpr);
    destRect.bottom = qRound(sceneRect.bottom() * dpr);

    DWM_THUMBNAIL_PROPERTIES props{};
    props.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_VISIBLE | DWM_TNP_OPACITY | DWM_TNP_SOURCECLIENTAREAONLY;
    props.rcDestination = destRect;
    props.fVisible = isVisible() && opacity() > 0.01 && width() > 1 && height() > 1;
    props.opacity = static_cast<BYTE>(qBound(0, qRound(opacity() * 255.0), 255));
    props.fSourceClientAreaOnly = FALSE;

    DwmUpdateThumbnailProperties(m_thumb, &props);
#endif
}
