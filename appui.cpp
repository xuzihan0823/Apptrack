#include "appui.h"
#include "./ui_appui.h"

#include "appdialog.h"
#include "apptracker.h"
#include "appvisuals.h"
#include "usagerepository.h"

#include <QAction>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QHeaderView>
#include <QtGui/QIcon>
#include <QMenu>
#include <QtGui/QPixmap>
#include <QPushButton>
#include <QStyle>
#include <QSystemTrayIcon>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>

namespace {
QString mainWindowStyleSheet()
{
    return QStringLiteral(
        "QMainWindow { background: #f5f7fb; }"
        "QWidget#centralwidget { background: #f5f7fb; }"
        "QLabel#titleLabel { color: #0f172a; font-size: 34px; font-weight: 700; }"
        "QLabel#rangeLabel { color: #64748b; font-size: 15px; }"
        "QPushButton#detailsButton { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #dbeafe, stop:1 #bfdbfe); color: #0f172a; border: 1px solid #bfdbfe; border-radius: 14px; padding: 12px 22px; font-size: 15px; font-weight: 600; }"
        "QPushButton#detailsButton:hover { background: #cfe3ff; }"
        "QLabel#statusLabel { padding: 10px 14px; background: #eff6ff; color: #1d4ed8; border: 1px solid #bfdbfe; border-radius: 14px; font-weight: 600; }"
        "QGroupBox { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 22px; margin-top: 12px; font-weight: 600; color: #334155; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 18px; padding: 0 6px; }"
        "QLabel#foregroundValueLabel, QLabel#appsCountLabel { color: #0f172a; font-size: 36px; font-weight: 700; }"
        "QLabel#currentAppLabel { color: #0f172a; font-size: 26px; font-weight: 700; }"
        "QLabel#currentAppDurationLabel { color: #64748b; font-size: 14px; }"
        "QTableWidget { background: #ffffff; alternate-background-color: #f8fafc; gridline-color: #e2e8f0; border: 0px; border-radius: 18px; color: #0f172a; padding: 8px; }"
        "QHeaderView::section { background: transparent; color: #64748b; border: 0px; border-bottom: 1px solid #e2e8f0; padding: 12px 10px; font-size: 13px; font-weight: 600; }"
        "QTableWidget::item { padding: 12px 8px; border-bottom: 1px solid #eef2f7; }"
        "QTableWidget::item:selected { background: #dbeafe; color: #0f172a; border-radius: 10px; }"
        "QStatusBar { background: #f5f7fb; color: #64748b; }"
    );
}
}

appui::appui(UsageRepository *repository, AppTracker *tracker, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::appui)
    , m_repository(repository)
    , m_tracker(tracker)
    , m_statisticsDialog(nullptr)
    , m_refreshTimer(new QTimer(this))
    , m_trayIcon(nullptr)
    , m_trayMenu(nullptr)
    , m_refreshPending(false)
    , m_quitRequested(false)
    , m_trayMessageShown(false)
{
    ui->setupUi(this);
    resize(1080, 820);
    setStyleSheet(mainWindowStyleSheet());

    const QIcon appLogo(QStringLiteral(":/icons/app_logo.png"));
    if (!appLogo.isNull()) {
        setWindowIcon(appLogo);
    }

    const QPixmap logoPixmap(QStringLiteral(":/icons/app_logo.png"));
    if (!logoPixmap.isNull()) {
        ui->logoLabel->setPixmap(logoPixmap.scaled(56, 56, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }

    ui->appTableWidget->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->appTableWidget->verticalHeader()->setVisible(false);
    ui->appTableWidget->setShowGrid(false);
    ui->appTableWidget->setIconSize(QSize(24, 24));
    ui->appTableWidget->verticalHeader()->setDefaultSectionSize(40);
    ui->appTableWidget->setRowCount(0);

    m_refreshTimer->setInterval(3000);
    m_refreshTimer->setSingleShot(true);
    connect(m_refreshTimer, &QTimer::timeout, this, &appui::refreshData);
    connect(ui->detailsButton, &QPushButton::clicked, this, &appui::showStatisticsDialog);

    if (m_tracker != nullptr) {
        connect(m_tracker, &AppTracker::trackingUpdated, this, &appui::scheduleRefresh);
        connect(m_tracker, &AppTracker::statusChanged, this, &appui::updateStatus);
        updateStatus(m_tracker->statusText().isEmpty() ? QStringLiteral("准备中") : m_tracker->statusText());
    }

    setupTrayIcon();
    refreshData();
}

appui::~appui()
{
    delete ui;
}

void appui::closeEvent(QCloseEvent *event)
{
    if (m_quitRequested || m_trayIcon == nullptr || !m_trayIcon->isVisible()) {
        QMainWindow::closeEvent(event);
        return;
    }

    event->ignore();
    hide();

    if (!m_trayMessageShown) {
        m_trayIcon->showMessage(QStringLiteral("摸鱼计时器"),
                                QStringLiteral("已最小化到托盘，仍会继续统计使用时间。"),
                                QSystemTrayIcon::Information,
                                3000);
        m_trayMessageShown = true;
    }
}

void appui::refreshData()
{
    m_refreshPending = false;

    if (m_repository == nullptr || !m_repository->isReady()) {
        ui->appTableWidget->setRowCount(0);
        ui->foregroundValueLabel->setText(QStringLiteral("0 秒"));
        ui->currentAppLabel->setText(QStringLiteral("无前台应用"));
        ui->currentAppDurationLabel->setText(QStringLiteral("今日累计：0 秒"));
        ui->appsCountLabel->setText(QStringLiteral("0"));
        return;
    }

    const QList<AppUsageTotal> apps = m_repository->fetchTodayApps();
    populateAppTable(apps);
    updateSummary();

    if (m_statisticsDialog != nullptr && m_statisticsDialog->isVisible()) {
        m_statisticsDialog->refresh();
    }
}

void appui::updateStatus(const QString &statusText)
{
    ui->statusLabel->setText(statusText);
    statusBar()->showMessage(statusText);
    if (m_trayIcon != nullptr) {
        m_trayIcon->setToolTip(QStringLiteral("摸鱼计时器\n%1").arg(statusText));
    }
}

void appui::scheduleRefresh()
{
    if (m_refreshPending) {
        return;
    }

    m_refreshPending = true;
    m_refreshTimer->start();
}

void appui::showStatisticsDialog()
{
    if (m_statisticsDialog == nullptr) {
        m_statisticsDialog = new Appdialog(m_repository, m_tracker, this);
    }

    m_statisticsDialog->refresh();
    m_statisticsDialog->show();
    m_statisticsDialog->raise();
    m_statisticsDialog->activateWindow();
}

void appui::showFromTray()
{
    show();
    raise();
    activateWindow();
    refreshData();
}

void appui::quitApplication()
{
    m_quitRequested = true;
    if (m_statisticsDialog != nullptr) {
        m_statisticsDialog->close();
    }
    close();
    QCoreApplication::quit();
}

void appui::populateAppTable(const QList<AppUsageTotal> &apps)
{
    ui->appTableWidget->setRowCount(apps.size());

    for (int row = 0; row < apps.size(); ++row) {
        const AppUsageTotal &app = apps.at(row);
        const qint64 totalSeconds = app.foregroundSeconds + app.backgroundSeconds;
        const QString appLabel = app.displayName.isEmpty() ? app.appKey : app.displayName;
        const TrackedApp trackedApp = m_tracker != nullptr ? m_tracker->trackedApp(app.appKey) : TrackedApp();
        const QString iconPath = trackedApp.exePath.isEmpty() ? app.exePath : trackedApp.exePath;
        const QIcon appIcon = AppVisuals::iconForApp(iconPath, app.appKey);

        auto *nameItem = new QTableWidgetItem(appIcon, appLabel);
        ui->appTableWidget->setItem(row, 0, nameItem);
        ui->appTableWidget->setItem(row, 1, new QTableWidgetItem(formatDuration(app.foregroundSeconds)));
        ui->appTableWidget->setItem(row, 2, new QTableWidgetItem(formatDuration(app.backgroundSeconds)));
        ui->appTableWidget->setItem(row, 3, new QTableWidgetItem(formatDuration(totalSeconds)));
    }
}

void appui::updateSummary()
{
    const UsageTotals totals = m_repository->fetchTodayTotals();
    ui->foregroundValueLabel->setText(formatDuration(totals.foregroundSeconds));

    const QString currentAppKey = m_tracker != nullptr ? m_tracker->currentForegroundAppKey() : QString();
    if (currentAppKey.isEmpty()) {
        ui->currentAppIconLabel->clear();
        ui->currentAppLabel->setText(QStringLiteral("无前台应用"));
        ui->currentAppDurationLabel->setText(QStringLiteral("今日累计：0 秒"));
    } else {
        const AppUsageTotal currentAppUsage = m_repository->fetchTodayUsageForApp(currentAppKey);
        const QString currentAppLabel = currentAppUsage.displayName.isEmpty() ? currentAppKey
                                                                              : currentAppUsage.displayName;
        const TrackedApp trackedApp = m_tracker != nullptr ? m_tracker->trackedApp(currentAppKey) : TrackedApp();
        const QString iconPath = trackedApp.exePath.isEmpty() ? currentAppUsage.exePath : trackedApp.exePath;
        const QIcon appIcon = AppVisuals::iconForApp(iconPath, currentAppKey);
        ui->currentAppIconLabel->setPixmap(appIcon.pixmap(48, 48));
        ui->currentAppLabel->setText(currentAppLabel);
        ui->currentAppDurationLabel->setText(
            QStringLiteral("今日累计：%1").arg(formatDuration(currentAppUsage.foregroundSeconds)));
    }

    ui->appsCountLabel->setText(QString::number(m_repository->fetchTodayApps(1000).size()));
}

void appui::setupTrayIcon()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        return;
    }

    m_trayIcon = new QSystemTrayIcon(this);
    m_trayIcon->setIcon(windowIcon().isNull() ? style()->standardIcon(QStyle::SP_ComputerIcon) : windowIcon());

    m_trayMenu = new QMenu(this);
    QAction *openAction = m_trayMenu->addAction(QStringLiteral("打开主界面"));
    QAction *detailsAction = m_trayMenu->addAction(QStringLiteral("查看详细统计"));
    m_trayMenu->addSeparator();
    QAction *quitAction = m_trayMenu->addAction(QStringLiteral("退出程序"));

    connect(openAction, &QAction::triggered, this, &appui::showFromTray);
    connect(detailsAction, &QAction::triggered, this, &appui::showStatisticsDialog);
    connect(quitAction, &QAction::triggered, this, &appui::quitApplication);
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
            showFromTray();
        }
    });

    m_trayIcon->setContextMenu(m_trayMenu);
    m_trayIcon->show();
}

QString appui::formatDuration(qint64 seconds) const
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
