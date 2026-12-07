#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include "backend.h"
#include <QLockFile>
#include <QIcon>

int main(int argc,char *argv[]) {
    QGuiApplication app(argc,argv);
    app.setWindowIcon(QIcon(":/AutoRent.ico"));
    app.setOrganizationName("Coursework");
    app.setApplicationName("AutoRent");
    QString folder=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(folder);
    QLockFile lock(folder+"/agency.lock");
    if(!lock.tryLock(100))return 2;
    Backend backend;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("agency",&backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if(engine.rootObjects().isEmpty())return 1;
    return app.exec();
}
