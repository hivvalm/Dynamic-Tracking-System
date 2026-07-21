#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle> // Added for styling
#include "targettracker.h"
#include "serialmanager.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    // Fixes the massive wall of red QML warnings
    QQuickStyle::setStyle("Basic");

    QQmlApplicationEngine engine;

    SerialManager serialManager;
    TargetTracker targetTracker; // <-- نام کلاس آپدیت شد

    // --- NEW: Wire the AI brain to the Arduino muscles ---
    QObject::connect(&targetTracker, &TargetTracker::moveServos,
                     &serialManager, [&serialManager](int pan, int tilt) {
                         serialManager.sendServo1(pan);
                         serialManager.sendServo2(tilt);
                     });

    engine.rootContext()->setContextProperty("serialManager", &serialManager);

    // <-- کانتکست QML آپدیت شد تا با نام جدید مچ شود
    engine.rootContext()->setContextProperty("targetTracker", &targetTracker);

    const QUrl url(QStringLiteral("qrc:/Main.qml"));
    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreated,
        &app,
        [url](QObject *obj, const QUrl &objUrl) {
            if (!obj && url == objUrl)
                QCoreApplication::exit(-1);
        },
        Qt::QueuedConnection);
    engine.load(url);

    return app.exec();
}