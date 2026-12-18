#include "cli/App.h"
#include <QCoreApplication>
#include <QStringList>

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("VESC"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("vesc-project.com"));
    QCoreApplication::setApplicationName(QStringLiteral("motor-cli"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    App cli;
    return cli.run(QCoreApplication::arguments().mid(1));
}
