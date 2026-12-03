#include "win_icon_provider.h"
#include <QUrl>
#include <QFileInfo>
#include <cstring>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <commoncontrols.h>
#endif

WinIconProvider::WinIconProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage WinIconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
    QString exePath = QUrl::fromPercentEncoding(id.toUtf8()).trimmed();
    if (exePath.isEmpty()) {
        return QImage();
    }

    int targetSize = (requestedSize.width() > 0) ? requestedSize.width() : 128;

    {
        QMutexLocker locker(&m_mutex);
        if (m_cache.contains(exePath)) {
            QImage cached = m_cache.value(exePath);
            if (size) *size = cached.size();
            return cached;
        }
    }

    QImage img = extractIconFromExe(exePath, targetSize);
    if (!img.isNull()) {
        QMutexLocker locker(&m_mutex);
        m_cache.insert(exePath, img);
        if (size) *size = img.size();
    }
    return img;
}

QImage WinIconProvider::extractIconFromExe(const QString &exePath, int desiredSize) {
#ifdef Q_OS_WIN
    std::wstring wPath = exePath.toStdWString();
    HICON hIcon = nullptr;

    // Try PrivateExtractIconsW for high-res (128x128 or 256x256) icon
    UINT iconId = 0;
    UINT extracted = PrivateExtractIconsW(wPath.c_str(), 0, desiredSize, desiredSize, &hIcon, &iconId, 1, LR_LOADFROMFILE);
    if (extracted == 0 || !hIcon) {
        SHFILEINFOW sfi{};
        if (SHGetFileInfoW(wPath.c_str(), 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON)) {
            hIcon = sfi.hIcon;
        }
    }

    if (!hIcon) {
        return QImage();
    }

    ICONINFO iconInfo{};
    if (!GetIconInfo(hIcon, &iconInfo)) {
        DestroyIcon(hIcon);
        return QImage();
    }

    BITMAP bm{};
    GetObjectW(iconInfo.hbmColor ? iconInfo.hbmColor : iconInfo.hbmMask, sizeof(bm), &bm);
    int w = bm.bmWidth;
    int h = iconInfo.hbmColor ? bm.bmHeight : bm.bmHeight / 2;

    QImage result(w, h, QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);

    HDC screenDC = GetDC(nullptr);
    HDC memDC = CreateCompatibleDC(screenDC);

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h; // top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void *bits = nullptr;
    HBITMAP dib = CreateDIBSection(memDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (dib && bits) {
        HGDIOBJ oldBmp = SelectObject(memDC, dib);
        DrawIconEx(memDC, 0, 0, hIcon, w, h, 0, nullptr, DI_NORMAL);
        memcpy(result.bits(), bits, static_cast<size_t>(w) * h * 4);
        SelectObject(memDC, oldBmp);
        DeleteObject(dib);
    }

    DeleteDC(memDC);
    ReleaseDC(nullptr, screenDC);
    if (iconInfo.hbmColor) DeleteObject(iconInfo.hbmColor);
    if (iconInfo.hbmMask) DeleteObject(iconInfo.hbmMask);
    DestroyIcon(hIcon);

    return result;
#else
    Q_UNUSED(exePath);
    Q_UNUSED(desiredSize);
    return QImage();
#endif
}
