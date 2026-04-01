#include "usagerepository.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>
#include <QVariant>

namespace {
QString databaseFilePath()
{
    QString basePath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (basePath.isEmpty()) {
        basePath = QDir::homePath() + "/Apptrack";
    }

    QDir dir(basePath);
    dir.mkpath(".");
    return dir.filePath("usage.db");
}
}

UsageRepository::UsageRepository()
    : m_connectionName(QUuid::createUuid().toString(QUuid::WithoutBraces))
{
}

UsageRepository::~UsageRepository()
{
    if (m_database.isValid()) {
        m_database.close();
    }
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool UsageRepository::initialize()
{
    m_database = QSqlDatabase::addDatabase("QSQLITE", m_connectionName);
    m_database.setDatabaseName(databaseFilePath());

    if (!m_database.open()) {
        m_lastError = m_database.lastError().text();
        return false;
    }

    return createTables();
}

bool UsageRepository::isReady() const
{
    return m_database.isValid() && m_database.isOpen();
}

QString UsageRepository::lastError() const
{
    return m_lastError;
}

bool UsageRepository::createTables()
{
    QSqlQuery query(m_database);
    if (!query.exec(
            "CREATE TABLE IF NOT EXISTS daily_app_usage ("
            "usage_date TEXT NOT NULL,"
            "app_key TEXT NOT NULL,"
            "display_name TEXT NOT NULL,"
            "exe_path TEXT NOT NULL DEFAULT '',"
            "foreground_seconds INTEGER NOT NULL DEFAULT 0,"
            "background_seconds INTEGER NOT NULL DEFAULT 0,"
            "last_seen_at TEXT NOT NULL,"
            "PRIMARY KEY (usage_date, app_key))")) {
        m_lastError = query.lastError().text();
        return false;
    }

    QSqlQuery alterQuery(m_database);
    alterQuery.exec("ALTER TABLE daily_app_usage ADD COLUMN exe_path TEXT NOT NULL DEFAULT ''");

    cleanupOldData();
    return true;
}

void UsageRepository::recordInterval(const QList<TrackedApp> &openApps,
                                     const QString &foregroundAppKey,
                                     const QDateTime &start,
                                     const QDateTime &end)
{
    if (!isReady() || !start.isValid() || !end.isValid() || start >= end) {
        return;
    }

    if (!m_database.transaction()) {
        return;
    }

    for (const TrackedApp &app : openApps) {
        addDuration(app, start, end, app.appKey == foregroundAppKey);
    }

    m_database.commit();
    cleanupOldData();
}

void UsageRepository::addDuration(const TrackedApp &app,
                                  const QDateTime &start,
                                  const QDateTime &end,
                                  bool foreground)
{
    QDateTime chunkStart = start;
    while (chunkStart < end) {
        const QDateTime endOfDay(chunkStart.date().addDays(1), QTime(0, 0));
        const QDateTime chunkEnd = end < endOfDay ? end : endOfDay;
        const qint64 seconds = chunkStart.secsTo(chunkEnd);
        if (seconds <= 0) {
            break;
        }

        QSqlQuery query(m_database);
        query.prepare(
            "INSERT INTO daily_app_usage "
            "(usage_date, app_key, display_name, exe_path, foreground_seconds, background_seconds, last_seen_at) "
            "VALUES (:usage_date, :app_key, :display_name, :exe_path, :foreground_seconds, :background_seconds, :last_seen_at) "
            "ON CONFLICT(usage_date, app_key) DO UPDATE SET "
            "display_name = excluded.display_name, "
            "exe_path = CASE WHEN excluded.exe_path <> '' THEN excluded.exe_path ELSE exe_path END, "
            "foreground_seconds = foreground_seconds + excluded.foreground_seconds, "
            "background_seconds = background_seconds + excluded.background_seconds, "
            "last_seen_at = excluded.last_seen_at");
        query.bindValue(":usage_date", chunkStart.date().toString(Qt::ISODate));
        query.bindValue(":app_key", app.appKey);
        query.bindValue(":display_name", app.displayName);
        query.bindValue(":exe_path", app.exePath);
        query.bindValue(":foreground_seconds", foreground ? seconds : 0);
        query.bindValue(":background_seconds", foreground ? 0 : seconds);
        query.bindValue(":last_seen_at", chunkEnd.toString(Qt::ISODate));
        query.exec();

        chunkStart = chunkEnd;
    }
}

void UsageRepository::cleanupOldData()
{
    if (!isReady()) {
        return;
    }

    QSqlQuery query(m_database);
    query.prepare("DELETE FROM daily_app_usage WHERE usage_date < :cutoff");
    query.bindValue(":cutoff", QDate::currentDate().addDays(-29).toString(Qt::ISODate));
    query.exec();
}

QList<AppUsageTotal> UsageRepository::fetchTopApps(int days, int limit) const
{
    QList<AppUsageTotal> results;
    if (!isReady()) {
        return results;
    }

    QSqlQuery query(m_database);
    query.prepare(
        "SELECT app_key, MAX(display_name), MAX(exe_path), SUM(foreground_seconds), SUM(background_seconds) "
        "FROM daily_app_usage "
        "WHERE usage_date >= :cutoff "
        "GROUP BY app_key "
        "ORDER BY SUM(foreground_seconds + background_seconds) DESC, app_key ASC "
        "LIMIT :limit");
    query.bindValue(":cutoff", QDate::currentDate().addDays(-(days - 1)).toString(Qt::ISODate));
    query.bindValue(":limit", limit);
    query.exec();

    while (query.next()) {
        AppUsageTotal item;
        item.appKey = query.value(0).toString();
        item.displayName = query.value(1).toString();
        item.exePath = query.value(2).toString();
        item.foregroundSeconds = query.value(3).toLongLong();
        item.backgroundSeconds = query.value(4).toLongLong();
        results.append(item);
    }

    return results;
}

QList<AppUsageTotal> UsageRepository::fetchTodayApps(int limit) const
{
    QList<AppUsageTotal> results;
    if (!isReady()) {
        return results;
    }

    QSqlQuery query(m_database);
    query.prepare(
        "SELECT app_key, MAX(display_name), MAX(exe_path), SUM(foreground_seconds), SUM(background_seconds) "
        "FROM daily_app_usage "
        "WHERE usage_date = :usage_date "
        "GROUP BY app_key "
        "ORDER BY SUM(foreground_seconds) DESC, app_key ASC "
        "LIMIT :limit");
    query.bindValue(":usage_date", QDate::currentDate().toString(Qt::ISODate));
    query.bindValue(":limit", limit);
    query.exec();

    while (query.next()) {
        AppUsageTotal item;
        item.appKey = query.value(0).toString();
        item.displayName = query.value(1).toString();
        item.exePath = query.value(2).toString();
        item.foregroundSeconds = query.value(3).toLongLong();
        item.backgroundSeconds = query.value(4).toLongLong();
        results.append(item);
    }

    return results;
}

UsageTotals UsageRepository::fetchTodayTotals() const
{
    UsageTotals totals;
    if (!isReady()) {
        return totals;
    }

    QSqlQuery query(m_database);
    query.prepare(
        "SELECT COALESCE(SUM(foreground_seconds), 0), COALESCE(SUM(background_seconds), 0) "
        "FROM daily_app_usage WHERE usage_date = :usage_date");
    query.bindValue(":usage_date", QDate::currentDate().toString(Qt::ISODate));
    query.exec();

    if (query.next()) {
        totals.foregroundSeconds = query.value(0).toLongLong();
        totals.backgroundSeconds = query.value(1).toLongLong();
    }

    return totals;
}

AppUsageTotal UsageRepository::fetchTodayUsageForApp(const QString &appKey) const
{
    AppUsageTotal result;
    result.appKey = appKey;
    if (!isReady() || appKey.isEmpty()) {
        return result;
    }

    QSqlQuery query(m_database);
    query.prepare(
        "SELECT app_key, MAX(display_name), MAX(exe_path), COALESCE(SUM(foreground_seconds), 0), COALESCE(SUM(background_seconds), 0) "
        "FROM daily_app_usage "
        "WHERE usage_date = :usage_date AND app_key = :app_key "
        "GROUP BY app_key");
    query.bindValue(":usage_date", QDate::currentDate().toString(Qt::ISODate));
    query.bindValue(":app_key", appKey);
    query.exec();

    if (query.next()) {
        result.appKey = query.value(0).toString();
        result.displayName = query.value(1).toString();
        result.exePath = query.value(2).toString();
        result.foregroundSeconds = query.value(3).toLongLong();
        result.backgroundSeconds = query.value(4).toLongLong();
    }

    return result;
}

QList<DailyUsagePoint> UsageRepository::fetchDailyUsage(const QString &appKey, int days) const
{
    QList<DailyUsagePoint> results;
    if (!isReady()) {
        return results;
    }

    const QDate startDate = QDate::currentDate().addDays(-(days - 1));
    for (int offset = 0; offset < days; ++offset) {
        DailyUsagePoint point;
        point.date = startDate.addDays(offset);
        results.append(point);
    }

    QSqlQuery query(m_database);
    query.prepare(
        "SELECT usage_date, foreground_seconds, background_seconds "
        "FROM daily_app_usage "
        "WHERE app_key = :app_key AND usage_date >= :cutoff "
        "ORDER BY usage_date ASC");
    query.bindValue(":app_key", appKey);
    query.bindValue(":cutoff", startDate.toString(Qt::ISODate));
    query.exec();

    while (query.next()) {
        const QDate date = QDate::fromString(query.value(0).toString(), Qt::ISODate);
        const int index = startDate.daysTo(date);
        if (index >= 0 && index < results.size()) {
            results[index].foregroundSeconds = query.value(1).toLongLong();
            results[index].backgroundSeconds = query.value(2).toLongLong();
        }
    }

    return results;
}

QList<MonthlyUsagePoint> UsageRepository::fetchMonthlyUsage(const QString &appKey, int months) const
{
    QList<MonthlyUsagePoint> results;
    if (!isReady() || appKey.isEmpty() || months <= 0) {
        return results;
    }

    const QDate currentMonth(QDate::currentDate().year(), QDate::currentDate().month(), 1);
    for (int offset = months - 1; offset >= 0; --offset) {
        MonthlyUsagePoint point;
        const QDate monthDate = currentMonth.addMonths(-offset);
        point.monthLabel = monthDate.toString("yyyy-MM");
        results.append(point);
    }

    QSqlQuery query(m_database);
    query.prepare(
        "SELECT substr(usage_date, 1, 7) AS month_key, "
        "COALESCE(SUM(foreground_seconds), 0), COALESCE(SUM(background_seconds), 0) "
        "FROM daily_app_usage "
        "WHERE app_key = :app_key AND usage_date >= :cutoff "
        "GROUP BY month_key "
        "ORDER BY month_key ASC");
    query.bindValue(":app_key", appKey);
    query.bindValue(":cutoff", currentMonth.addMonths(-(months - 1)).toString(Qt::ISODate));
    query.exec();

    while (query.next()) {
        const QString monthKey = query.value(0).toString();
        for (MonthlyUsagePoint &point : results) {
            if (point.monthLabel == monthKey) {
                point.foregroundSeconds = query.value(1).toLongLong();
                point.backgroundSeconds = query.value(2).toLongLong();
                break;
            }
        }
    }

    return results;
}
