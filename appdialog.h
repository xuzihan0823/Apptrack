#ifndef APPDIALOG_H
#define APPDIALOG_H

#include <QDialog>
#include <QList>

#include "appmodels.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class Appdialog;
}
QT_END_NAMESPACE

class AppTracker;
class UsageRepository;
class QChartView;

class Appdialog : public QDialog
{
    Q_OBJECT

public:
    explicit Appdialog(UsageRepository *repository, AppTracker *tracker, QWidget *parent = nullptr);
    ~Appdialog();

    void refresh();

private slots:
    void refreshCharts();

private:
    void populateAppSelector();
    void updateSummary(const AppUsageTotal &appUsage,
                       const QList<DailyUsagePoint> &dailyUsage,
                       const QList<MonthlyUsagePoint> &monthlyUsage);
    void updateDailyChart(const QList<DailyUsagePoint> &dailyUsage);
    void updateMonthlyChart(const QList<MonthlyUsagePoint> &monthlyUsage);
    QString currentAppKey() const;
    QString formatDuration(qint64 seconds) const;
    qreal calculateAxisMax(const QList<qint64> &values) const;

    Ui::Appdialog *ui;
    UsageRepository *m_repository;
    AppTracker *m_tracker;
    QChartView *m_dailyChartView;
    QChartView *m_monthlyChartView;
};

#endif // APPDIALOG_H
