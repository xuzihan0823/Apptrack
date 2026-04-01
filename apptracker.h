#ifndef APPTRACKER_H
#define APPTRACKER_H

#include "windowenumerator.h"

#include <QDateTime>
#include <QObject>

class UsageRepository;
class QTimer;

class AppTracker : public QObject
{
    Q_OBJECT

public:
    explicit AppTracker(UsageRepository *repository, QObject *parent = nullptr);

    void start();
    bool isReady() const;
    QString statusText() const;
    QString currentForegroundAppKey() const;
    TrackedApp trackedApp(const QString &appKey) const;

signals:
    void trackingUpdated();
    void statusChanged(const QString &statusText);

private slots:
    void sample();

private:
    UsageRepository *m_repository;
    WindowEnumerator m_enumerator;
    QTimer *m_timer;
    QDateTime m_lastSampleTime;
    QString m_ignoredExePath;
    QString m_statusText;
    QString m_currentForegroundAppKey;
    QHash<QString, TrackedApp> m_knownApps;
};

#endif // APPTRACKER_H
