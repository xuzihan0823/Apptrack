#ifndef APPVISUALS_H
#define APPVISUALS_H

#include <QtCore/QString>

class QIcon;

class AppVisuals
{
public:
    static QIcon iconForApp(const QString &exePath, const QString &appKey);
};

#endif // APPVISUALS_H
