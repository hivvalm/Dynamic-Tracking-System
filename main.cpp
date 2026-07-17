#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle> // Added for styling
#include "balltracker.h"
#include "serialmanager.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    // Fixes the massive wall of red QML warnings
    QQuickStyle::setStyle("Basic");

    QQmlApplicationEngine engine;

    SerialManager serialManager;
    BallTracker ballTracker;
    // --- NEW: Wire the AI brain to the Arduino muscles ---
    QObject::connect(&ballTracker, &BallTracker::moveServos,
                     &serialManager, [&serialManager](int pan, int tilt) {
                         serialManager.sendServo1(pan);
                         serialManager.sendServo2(tilt);
                     });
    engine.rootContext()->setContextProperty("serialManager", &serialManager);
    engine.rootContext()->setContextProperty("ballTracker", &ballTracker);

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

    // No BallDetector test code here! It all lives in BallDetectorWorker now.

    return app.exec();
}