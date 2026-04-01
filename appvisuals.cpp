#include "appvisuals.h"

#include <QApplication>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QHash>
#include <QStyle>
#include <QtGui/QIcon>
#include <QtGui/QPixmap>

#include <windows.h>
#include <shellapi.h>

namespace {
QIcon fallbackIcon()
{
    return QApplication::style()->standardIcon(QStyle::SP_FileIcon);
}

QIcon extractNativeIcon(const QString &exePath)
{
    if (exePath.isEmpty()) {
        return {};
    }

    SHFILEINFOW fileInfo{};
    const DWORD_PTR result = SHGetFileInfoW(reinterpret_cast<LPCWSTR>(exePath.utf16()),
                                            FILE_ATTRIBUTE_NORMAL,
                                            &fileInfo,
                                            sizeof(fileInfo),
                                            SHGFI_ICON | SHGFI_LARGEICON);
    if (result == 0 || fileInfo.hIcon == nullptr) {
        return {};
    }

    QPixmap pixmap = QPixmap::fromImage(QImage::fromHICON(fileInfo.hIcon));
    DestroyIcon(fileInfo.hIcon);
    if (pixmap.isNull()) {
        return {};
    }

    return QIcon(pixmap);
}
}

QIcon AppVisuals::iconForApp(const QString &exePath, const QString &appKey)
{
    static QFileIconProvider provider;
    static QHash<QString, QIcon> cache;

    const QString cacheKey = !exePath.isEmpty() ? exePath.toLower() : appKey.toLower();
    if (cacheKey.isEmpty()) {
        return fallbackIcon();
    }

    const auto cached = cache.constFind(cacheKey);
    if (cached != cache.constEnd()) {
        return cached.value();
    }

    QIcon icon = extractNativeIcon(exePath);
    if (icon.isNull() && !exePath.isEmpty()) {
        icon = provider.icon(QFileInfo(exePath));
    }
    if (icon.isNull()) {
        icon = fallbackIcon();
    }

    cache.insert(cacheKey, icon);
    return icon;
}
