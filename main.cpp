#include "appui.h"

#include "apptracker.h"
#include "usagerepository.h"

#include <QApplication>
#include <QIcon>
#include <QLocale>
#include <QMessageBox>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QApplication::setQuitOnLastWindowClosed(false);
    a.setWindowIcon(QIcon(QStringLiteral(":/icons/app_logo.png")));

    QTranslator translator;
    const QStringList uiLanguages = QLocale::system().uiLanguages();
    for (const QString &locale : uiLanguages) {
        const QString baseName = "Apptrack_" + QLocale(locale).name();
        if (translator.load(":/i18n/" + baseName)) {
            a.installTranslator(&translator);
            break;
        }
    }

    UsageRepository repository;
    if (!repository.initialize()) {
        QMessageBox::critical(nullptr,
                              QStringLiteral("摸鱼计时器"),
                              QStringLiteral("数据库初始化失败：%1").arg(repository.lastError()));
        return 1;
    }

    AppTracker tracker(&repository);
    tracker.start();

    appui w(&repository, &tracker);
    w.show();
    return a.exec();
}
