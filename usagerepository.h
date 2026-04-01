#ifndef USAGEREPOSITORY_H
#define USAGEREPOSITORY_H

#include "appmodels.h"

#include <QList>
#include <QSqlDatabase>

class UsageRepository
{
public:
    UsageRepository();
    ~UsageRepository();

    bool initialize();
    bool isReady() const;
    QString lastError() const;

    void recordInterval(const QList<TrackedApp> &openApps,
                        const QString &foregroundAppKey,
                        const QDateTime &start,
                        const QDateTime &end);

    QList<AppUsageTotal> fetchTopApps(int days = 30, int limit = 12) const;
    QList<AppUsageTotal> fetchTodayApps(int limit = 8) const;
    UsageTotals fetchTodayTotals() const;
    AppUsageTotal fetchTodayUsageForApp(const QString &appKey) const;
    QList<DailyUsagePoint> fetchDailyUsage(const QString &appKey, int days = 30) const;
    QList<MonthlyUsagePoint> fetchMonthlyUsage(const QString &appKey, int months = 6) const;

private:
    bool createTables();
    void cleanupOldData();
    void addDuration(const TrackedApp &app,
                     const QDateTime &start,
                     const QDateTime &end,
                     bool foreground);

    QSqlDatabase m_database;
    QString m_connectionName;
    QString m_lastError;
};

#endif // USAGEREPOSITORY_H
