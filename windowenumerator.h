#ifndef WINDOWENUMERATOR_H
#define WINDOWENUMERATOR_H

#include "appmodels.h"

#include <QHash>
#include <QString>

class WindowEnumerator
{
public:
    struct Snapshot {
        QString foregroundAppKey;
        QHash<QString, TrackedApp> openApps;
    };

    Snapshot capture(const QString &ignoredExePath) const;

private:
    static QString normalizePath(const QString &path);
};

#endif // WINDOWENUMERATOR_H
