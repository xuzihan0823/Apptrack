#include "apptracker.h"

#include "usagerepository.h"

#include <QCoreApplication>
#include <QDir>
#include <QTimer>

AppTracker::AppTracker(UsageRepository *repository, QObject *parent)
    : QObject(parent)
    , m_repository(repository)
    , m_timer(new QTimer(this))
{
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &AppTracker::sample);
}

void AppTracker::start()
{
    m_ignoredExePath = QDir::fromNativeSeparators(QCoreApplication::applicationFilePath()).toLower();
    m_lastSampleTime = QDateTime::currentDateTime();
    m_statusText = QStringLiteral("正在采集应用使用数据");
    emit statusChanged(m_statusText);
    m_timer->start();
}

bool AppTracker::isReady() const
{
    return m_repository != nullptr && m_repository->isReady();
}

QString AppTracker::statusText() const
{
    return m_statusText;
}

QString AppTracker::currentForegroundAppKey() const
{
    return m_currentForegroundAppKey;
}

TrackedApp AppTracker::trackedApp(const QString &appKey) const
{
    return m_knownApps.value(appKey);
}

void AppTracker::sample()
{
    if (!isReady()) {
        m_statusText = QStringLiteral("数据库未就绪，无法开始采集");
        emit statusChanged(m_statusText);
        return;
    }

    const QDateTime now = QDateTime::currentDateTime();
    const WindowEnumerator::Snapshot snapshot = m_enumerator.capture(m_ignoredExePath);
    m_knownApps = snapshot.openApps;

    if (m_lastSampleTime.isValid() && now > m_lastSampleTime && !snapshot.foregroundAppKey.isEmpty()) {
        const auto foregroundApp = snapshot.openApps.value(snapshot.foregroundAppKey);
        if (!foregroundApp.appKey.isEmpty()) {
            m_repository->recordInterval({foregroundApp},
                                         snapshot.foregroundAppKey,
                                         m_lastSampleTime,
                                         now);
        }
    }

    m_lastSampleTime = now;
    m_currentForegroundAppKey = snapshot.foregroundAppKey;
    const QString currentLabel = snapshot.foregroundAppKey.isEmpty()
                                     ? QStringLiteral("无前台应用")
                                     : snapshot.openApps.value(snapshot.foregroundAppKey).displayName;
    m_statusText = QStringLiteral("采集中：%1，已识别 %2 个应用")
                       .arg(currentLabel, QString::number(snapshot.openApps.size()));
    emit statusChanged(m_statusText);
    emit trackingUpdated();
}
