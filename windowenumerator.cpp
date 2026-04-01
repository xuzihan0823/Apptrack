#include "windowenumerator.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QStringList>

#include <windows.h>

namespace {
struct WindowContext {
    QHash<QString, TrackedApp> *apps = nullptr;
    QString foregroundAppKey;
    QString ignoredExePath;
};

QString normalizeNativePath(const QString &path)
{
    return QDir::fromNativeSeparators(path).toLower();
}

QString friendlyAppName(const QString &appKey)
{
    const QString normalizedKey = appKey.trimmed().toLower();
    static const QHash<QString, QString> kFriendlyNames = {
        {QStringLiteral("qq.exe"), QStringLiteral("QQ")},
        {QStringLiteral("weixin.exe"), QStringLiteral("微信")},
        {QStringLiteral("wechat.exe"), QStringLiteral("微信")},
        {QStringLiteral("tim.exe"), QStringLiteral("TIM")},
        {QStringLiteral("code.exe"), QStringLiteral("Visual Studio Code")},
        {QStringLiteral("chrome.exe"), QStringLiteral("Google Chrome")},
        {QStringLiteral("msedge.exe"), QStringLiteral("Microsoft Edge")},
        {QStringLiteral("firefox.exe"), QStringLiteral("Firefox")},
        {QStringLiteral("explorer.exe"), QStringLiteral("文件资源管理器")},
        {QStringLiteral("notepad.exe"), QStringLiteral("记事本")},
        {QStringLiteral("powershell.exe"), QStringLiteral("PowerShell")},
        {QStringLiteral("cmd.exe"), QStringLiteral("命令提示符")},
        {QStringLiteral("taskmgr.exe"), QStringLiteral("任务管理器")},
        {QStringLiteral("devenv.exe"), QStringLiteral("Visual Studio")},
        {QStringLiteral("idea64.exe"), QStringLiteral("IntelliJ IDEA")},
        {QStringLiteral("pycharm64.exe"), QStringLiteral("PyCharm")},
        {QStringLiteral("webstorm64.exe"), QStringLiteral("WebStorm")},
        {QStringLiteral("discord.exe"), QStringLiteral("Discord")},
        {QStringLiteral("spotify.exe"), QStringLiteral("Spotify")},
        {QStringLiteral("obs64.exe"), QStringLiteral("OBS Studio")}
    };

    const auto it = kFriendlyNames.constFind(normalizedKey);
    if (it != kFriendlyNames.constEnd()) {
        return it.value();
    }

    QString baseName = normalizedKey;
    if (baseName.endsWith(QStringLiteral(".exe"))) {
        baseName.chop(4);
    }

    const QStringList parts = baseName.split(QChar('-'), Qt::SkipEmptyParts);
    if (parts.size() > 1) {
        QStringList titledParts;
        for (const QString &part : parts) {
            titledParts.append(part.left(1).toUpper() + part.mid(1));
        }
        return titledParts.join(QChar(' '));
    }

    return baseName.left(1).toUpper() + baseName.mid(1);
}

QString executablePathForWindow(HWND hwnd)
{
    DWORD processId = 0;
    GetWindowThreadProcessId(hwnd, &processId);
    if (processId == 0) {
        return {};
    }

    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (process == nullptr) {
        return {};
    }

    wchar_t buffer[MAX_PATH];
    DWORD size = MAX_PATH;
    QString result;
    if (QueryFullProcessImageNameW(process, 0, buffer, &size)) {
        result = QString::fromWCharArray(buffer, static_cast<int>(size));
    }
    CloseHandle(process);
    return result;
}

QString windowTitleForWindow(HWND hwnd)
{
    const int titleLength = GetWindowTextLengthW(hwnd);
    if (titleLength <= 0) {
        return {};
    }

    std::wstring title(static_cast<size_t>(titleLength) + 1, L'\0');
    const int written = GetWindowTextW(hwnd, title.data(), titleLength + 1);
    if (written <= 0) {
        return {};
    }

    return QString::fromWCharArray(title.data(), written).trimmed();
}

bool shouldTrackWindow(HWND hwnd)
{
    if (hwnd == nullptr || !IsWindowVisible(hwnd)) {
        return false;
    }

    if (GetWindow(hwnd, GW_OWNER) != nullptr) {
        return false;
    }

    const LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if ((exStyle & WS_EX_TOOLWINDOW) != 0) {
        return false;
    }

    return true;
}

bool describeWindow(HWND hwnd, const QString &ignoredExePath, TrackedApp &app)
{
    if (!shouldTrackWindow(hwnd)) {
        return false;
    }

    const QString exePath = executablePathForWindow(hwnd);
    if (exePath.isEmpty()) {
        return false;
    }

    const QString normalizedExePath = normalizeNativePath(exePath);
    if (!ignoredExePath.isEmpty() && normalizedExePath == ignoredExePath) {
        return false;
    }

    const QString title = windowTitleForWindow(hwnd);
    if (title.isEmpty()) {
        return false;
    }

    QFileInfo fileInfo(exePath);
    const QString appKey = fileInfo.fileName();
    if (appKey.isEmpty()) {
        return false;
    }

    app.appKey = appKey;
    app.displayName = friendlyAppName(appKey);
    app.exePath = exePath;
    app.windowTitle = title;
    return true;
}

BOOL CALLBACK enumWindowsProc(HWND hwnd, LPARAM lParam)
{
    auto *context = reinterpret_cast<WindowContext *>(lParam);
    TrackedApp app;
    if (!describeWindow(hwnd, context->ignoredExePath, app)) {
        return TRUE;
    }

    if (!context->apps->contains(app.appKey)) {
        context->apps->insert(app.appKey, app);
    }

    if (hwnd == GetForegroundWindow()) {
        context->foregroundAppKey = app.appKey;
    }

    return TRUE;
}
} // namespace

WindowEnumerator::Snapshot WindowEnumerator::capture(const QString &ignoredExePath) const
{
    Snapshot snapshot;

    WindowContext context;
    context.apps = &snapshot.openApps;
    context.ignoredExePath = normalizePath(ignoredExePath);

    EnumWindows(enumWindowsProc, reinterpret_cast<LPARAM>(&context));
    snapshot.foregroundAppKey = context.foregroundAppKey;

    return snapshot;
}

QString WindowEnumerator::normalizePath(const QString &path)
{
    return normalizeNativePath(path);
}
