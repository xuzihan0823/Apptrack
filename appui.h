#ifndef APPUI_H
#define APPUI_H

#include "appmodels.h"

#include <QMainWindow>

class QCloseEvent;
class QLabel;
class QMenu;
class QSystemTrayIcon;

QT_BEGIN_NAMESPACE
namespace Ui {
class appui;
}
QT_END_NAMESPACE

class AppTracker;
class Appdialog;
class QTimer;
class UsageRepository;

class appui : public QMainWindow
{
    Q_OBJECT

public:
    appui(UsageRepository *repository, AppTracker *tracker, QWidget *parent = nullptr);
    ~appui();

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void refreshData();
    void updateStatus(const QString &statusText);
    void scheduleRefresh();
    void showStatisticsDialog();
    void showFromTray();
    void quitApplication();

private:
    void populateAppTable(const QList<AppUsageTotal> &apps);
    void updateSummary();
    void setupTrayIcon();
    QString formatDuration(qint64 seconds) const;

    Ui::appui *ui;
    UsageRepository *m_repository;
    AppTracker *m_tracker;
    Appdialog *m_statisticsDialog;
    QTimer *m_refreshTimer;
    QSystemTrayIcon *m_trayIcon;
    QMenu *m_trayMenu;
    bool m_refreshPending;
    bool m_quitRequested;
    bool m_trayMessageShown;
};
#endif // APPUI_H
