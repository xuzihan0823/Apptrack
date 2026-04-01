#ifndef APPMODELS_H
#define APPMODELS_H

#include <QDate>
#include <QDateTime>
#include <QString>

struct TrackedApp
{
    QString appKey;
    QString displayName;
    QString exePath;
    QString windowTitle;
};

struct AppUsageTotal
{
    QString appKey;
    QString displayName;
    QString exePath;
    qint64 foregroundSeconds = 0;
    qint64 backgroundSeconds = 0;
};

struct DailyUsagePoint
{
    QDate date;
    qint64 foregroundSeconds = 0;
    qint64 backgroundSeconds = 0;
};

struct UsageTotals
{
    qint64 foregroundSeconds = 0;
    qint64 backgroundSeconds = 0;
};

struct MonthlyUsagePoint
{
    QString monthLabel;
    qint64 foregroundSeconds = 0;
    qint64 backgroundSeconds = 0;
};

#endif // APPMODELS_H
