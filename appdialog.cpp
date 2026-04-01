#include "appdialog.h"
#include "ui_appdialog.h"

#include "apptracker.h"
#include "appvisuals.h"
#include "usagerepository.h"

#include <QtCharts/QBarCategoryAxis>
#include <QtCharts/QBarSeries>
#include <QtCharts/QBarSet>
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QValueAxis>
#include <QComboBox>
#include <QHBoxLayout>
#include <QtGui/QIcon>
#include <QMargins>
#include <QPainter>
#include <QSignalBlocker>
#include <QStringList>

namespace {
constexpr int kDailyDays = 30;
constexpr int kMonthlyMonths = 6;

QString statisticsDialogStyleSheet()
{
    return QStringLiteral(
        "QDialog { background: #f5f7fb; }"
        "QLabel#titleLabel { color: #0f172a; font-size: 32px; font-weight: 700; }"
        "QLabel#subtitleLabel, QLabel#selectorLabel { color: #64748b; font-size: 14px; }"
        "QComboBox#appComboBox { background: #ffffff; border: 1px solid #dbe2ea; border-radius: 14px; padding: 10px 14px; min-height: 22px; }"
        "QComboBox#appComboBox::drop-down { border: 0px; width: 28px; }"
        "QGroupBox { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 22px; margin-top: 12px; font-weight: 600; color: #334155; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 18px; padding: 0 6px; }"
        "QLabel#selectedAppLabel { color: #0f172a; font-size: 26px; font-weight: 700; }"
        "QLabel#recent30DaysValueLabel, QLabel#currentMonthValueLabel { color: #0f172a; font-size: 34px; font-weight: 700; }"
    );
}
}

Appdialog::Appdialog(UsageRepository *repository, AppTracker *tracker, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::Appdialog)
    , m_repository(repository)
    , m_tracker(tracker)
    , m_dailyChartView(new QChartView(this))
    , m_monthlyChartView(new QChartView(this))
{
    ui->setupUi(this);
    resize(1120, 780);
    setStyleSheet(statisticsDialogStyleSheet());

    m_dailyChartView->setRenderHint(QPainter::Antialiasing, false);
    m_monthlyChartView->setRenderHint(QPainter::Antialiasing, false);

    auto *dailyLayout = new QHBoxLayout(ui->dailyChartContainer);
    dailyLayout->setContentsMargins(0, 0, 0, 0);
    dailyLayout->addWidget(m_dailyChartView);

    auto *monthlyLayout = new QHBoxLayout(ui->monthlyChartContainer);
    monthlyLayout->setContentsMargins(0, 0, 0, 0);
    monthlyLayout->addWidget(m_monthlyChartView);

    connect(ui->appComboBox, &QComboBox::currentIndexChanged, this, &Appdialog::refreshCharts);

    refresh();
}

Appdialog::~Appdialog()
{
    delete ui;
}

void Appdialog::refresh()
{
    populateAppSelector();
    refreshCharts();
}

void Appdialog::refreshCharts()
{
    if (m_repository == nullptr || !m_repository->isReady()) {
        ui->selectedAppLabel->setText(QStringLiteral("数据库未就绪"));
        ui->recent30DaysValueLabel->setText(QStringLiteral("0 秒"));
        ui->currentMonthValueLabel->setText(QStringLiteral("0 秒"));
        updateDailyChart({});
        updateMonthlyChart({});
        return;
    }

    const QString appKey = currentAppKey();
    if (appKey.isEmpty()) {
        ui->selectedAppLabel->setText(QStringLiteral("暂无数据"));
        ui->recent30DaysValueLabel->setText(QStringLiteral("0 秒"));
        ui->currentMonthValueLabel->setText(QStringLiteral("0 秒"));
        updateDailyChart({});
        updateMonthlyChart({});
        return;
    }

    const AppUsageTotal appUsage = m_repository->fetchTodayUsageForApp(appKey);
    const QList<DailyUsagePoint> dailyUsage = m_repository->fetchDailyUsage(appKey, kDailyDays);
    const QList<MonthlyUsagePoint> monthlyUsage = m_repository->fetchMonthlyUsage(appKey, kMonthlyMonths);

    updateSummary(appUsage, dailyUsage, monthlyUsage);
    updateDailyChart(dailyUsage);
    updateMonthlyChart(monthlyUsage);
}

void Appdialog::populateAppSelector()
{
    const QString previousKey = currentAppKey();
    const QString currentForegroundAppKey = m_tracker != nullptr ? m_tracker->currentForegroundAppKey() : QString();
    const QList<AppUsageTotal> apps = m_repository != nullptr ? m_repository->fetchTopApps(kDailyDays, 10)
                                                              : QList<AppUsageTotal>();

    QSignalBlocker blocker(ui->appComboBox);
    ui->appComboBox->clear();

    for (const AppUsageTotal &app : apps) {
        const QString label = app.displayName.isEmpty() ? app.appKey : app.displayName;
        const TrackedApp trackedApp = m_tracker != nullptr ? m_tracker->trackedApp(app.appKey) : TrackedApp();
        const QString iconPath = trackedApp.exePath.isEmpty() ? app.exePath : trackedApp.exePath;
        const QIcon appIcon = AppVisuals::iconForApp(iconPath, app.appKey);
        ui->appComboBox->addItem(appIcon, label, app.appKey);
    }

    int selectedIndex = -1;
    if (!previousKey.isEmpty()) {
        selectedIndex = ui->appComboBox->findData(previousKey);
    }
    if (selectedIndex < 0 && !currentForegroundAppKey.isEmpty()) {
        selectedIndex = ui->appComboBox->findData(currentForegroundAppKey);
    }
    if (selectedIndex < 0 && ui->appComboBox->count() > 0) {
        selectedIndex = 0;
    }
    if (selectedIndex >= 0) {
        ui->appComboBox->setCurrentIndex(selectedIndex);
    }
}

void Appdialog::updateSummary(const AppUsageTotal &appUsage,
                              const QList<DailyUsagePoint> &dailyUsage,
                              const QList<MonthlyUsagePoint> &monthlyUsage)
{
    ui->selectedAppLabel->setText(appUsage.displayName.isEmpty() ? appUsage.appKey : appUsage.displayName);

    qint64 recent30DaysSeconds = 0;
    for (const DailyUsagePoint &point : dailyUsage) {
        recent30DaysSeconds += point.foregroundSeconds;
    }
    ui->recent30DaysValueLabel->setText(formatDuration(recent30DaysSeconds));

    const qint64 currentMonthSeconds = monthlyUsage.isEmpty() ? 0 : monthlyUsage.constLast().foregroundSeconds;
    ui->currentMonthValueLabel->setText(formatDuration(currentMonthSeconds));
}

void Appdialog::updateDailyChart(const QList<DailyUsagePoint> &dailyUsage)
{
    auto *chart = new QChart();
    chart->setTitle(QStringLiteral("近 30 天每日前台时长"));
    chart->legend()->hide();
    chart->setAnimationOptions(QChart::NoAnimation);
    chart->setBackgroundVisible(false);
    chart->setPlotAreaBackgroundVisible(false);
    chart->setMargins(QMargins(12, 12, 12, 12));

    auto *set = new QBarSet(QStringLiteral("前台时长"));
    QStringList categories;
    QList<qint64> values;

    for (const DailyUsagePoint &point : dailyUsage) {
        const qint64 minutes = (point.foregroundSeconds + 59) / 60;
        *set << minutes;
        categories << point.date.toString(QStringLiteral("MM-dd"));
        values.append(minutes);
    }

    auto *series = new QBarSeries(chart);
    series->append(set);
    chart->addSeries(series);

    auto *axisX = new QBarCategoryAxis(chart);
    axisX->append(categories);
    chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    auto *axisY = new QValueAxis(chart);
    axisY->setTitleText(QStringLiteral("分钟"));
    axisY->setLabelFormat(QStringLiteral("%d"));
    axisY->setRange(0, calculateAxisMax(values));
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);

    m_dailyChartView->setChart(chart);
}

void Appdialog::updateMonthlyChart(const QList<MonthlyUsagePoint> &monthlyUsage)
{
    auto *chart = new QChart();
    chart->setTitle(QStringLiteral("近 6 个月每月前台时长"));
    chart->legend()->hide();
    chart->setAnimationOptions(QChart::NoAnimation);
    chart->setBackgroundVisible(false);
    chart->setPlotAreaBackgroundVisible(false);
    chart->setMargins(QMargins(12, 12, 12, 12));

    auto *set = new QBarSet(QStringLiteral("前台时长"));
    QStringList categories;
    QList<qint64> values;

    for (const MonthlyUsagePoint &point : monthlyUsage) {
        const qint64 hours = (point.foregroundSeconds + 3599) / 3600;
        *set << hours;
        categories << point.monthLabel;
        values.append(hours);
    }

    auto *series = new QBarSeries(chart);
    series->append(set);
    chart->addSeries(series);

    auto *axisX = new QBarCategoryAxis(chart);
    axisX->append(categories);
    chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    auto *axisY = new QValueAxis(chart);
    axisY->setTitleText(QStringLiteral("小时"));
    axisY->setLabelFormat(QStringLiteral("%d"));
    axisY->setRange(0, calculateAxisMax(values));
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);

    m_monthlyChartView->setChart(chart);
}

QString Appdialog::currentAppKey() const
{
    return ui->appComboBox->currentData().toString();
}

QString Appdialog::formatDuration(qint64 seconds) const
{
    const qint64 hours = seconds / 3600;
    const qint64 minutes = (seconds % 3600) / 60;
    const qint64 remainingSeconds = seconds % 60;

    if (hours > 0) {
        return QStringLiteral("%1 小时 %2 分钟").arg(hours).arg(minutes);
    }

    if (minutes > 0) {
        return QStringLiteral("%1 分钟 %2 秒").arg(minutes).arg(remainingSeconds);
    }

    return QStringLiteral("%1 秒").arg(remainingSeconds);
}

qreal Appdialog::calculateAxisMax(const QList<qint64> &values) const
{
    qint64 maxValue = 0;
    for (qint64 value : values) {
        if (value > maxValue) {
            maxValue = value;
        }
    }

    return maxValue <= 0 ? 1.0 : static_cast<qreal>(maxValue + qMax<qint64>(1, maxValue / 5));
}
