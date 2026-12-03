#include "win_icon_provider.h"
#include <QUrl>
#include <QFileInfo>
#include <QSettings>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#endif

WinIconProvider::WinIconProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

static QString resolveExePath(const QString &input) {
    if (QFileInfo::exists(input)) return input;

#ifdef Q_OS_WIN
    // Check Windows App Paths registry (handles chrome.exe, msedge.exe, etc. regardless of install dir)
    QString baseName = QFileInfo(input).fileName();
    QString regKeys[] = {
        QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\%1").arg(baseName),
        QStringLiteral("HKEY_CURRENT_USER\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\%1").arg(baseName)
    };
    for (const QString &key : regKeys) {
        QSettings reg(key, QSettings::NativeFormat);
        QString val = reg.value(QStringLiteral(".")).toString().remove('"').trimmed();
        if (!val.isEmpty() && QFileInfo::exists(val)) {
            return val;
        }
    }

    // Fallback to PATH search
    wchar_t found[MAX_PATH] = {0};
    std::wstring wName = baseName.toStdWString();
    if (SearchPathW(nullptr, wName.c_str(), nullptr, MAX_PATH, found, nullptr) > 0) {
        return QString::fromWCharArray(found);
    }
#endif
    return input;
}

QImage WinIconProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize) {
    QString rawPath = QUrl::fromPercentEncoding(id.toUtf8()).trimmed();
    if (rawPath.isEmpty()) {
        return QImage();
    }

    QString exePath = resolveExePath(rawPath);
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

    QImage result = QImage::fromHICON(hIcon);
    DestroyIcon(hIcon);
    return result;
#else
    Q_UNUSED(exePath);
    Q_UNUSED(desiredSize);
    return QImage();
#endif
}
