// NuPhy Control for Air96 V2 Custom 4.9.2

#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    if (argc == 2 && QByteArray(argv[1]) == "--check") {
        QCoreApplication app(argc, argv);
        try {
            auto send = Via::openDevice();
            auto snapshot = Via::read(send);
            Macro::split(snapshot);
            if (!(snapshot == Via::read(send)))
                throw QString("Inconsistent device snapshots");
            QTextStream(stdout) << "Custom 4.9.2 | VIA 12 | 8 layers | 16 macro slots | RGB mode " << snapshot.rgb[1]
                                << " | side " << (snapshot.side == Via::noSide ? "keys" : "USB") << " | presets "
                                << (snapshot.presets.isEmpty() ? 0 : Via::presetCount) << " | battery "
                                << (snapshot.battery >= 0    ? "valid"
                                    : snapshot.battery == -2 ? "conflict"
                                                             : "unknown")
                                << Qt::endl;
            return 0;
        } catch (const QString &e) {
            QTextStream(stderr) << e << Qt::endl;
            return 1;
        }
    }
    QGuiApplication app(argc, argv);
    app.setApplicationName("nuphy-control");
    app.setApplicationVersion("0.4.0");

    // Matches the window to nuphy-control.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("nuphy-control");
    app.setWindowIcon(QIcon::fromTheme("nuphy-control", QIcon(":/nuphy-control.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;
    if (!app.arguments().contains("--offline") && !qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT"))
        QTimer::singleShot(0, &backend, [&backend] { backend.transfer(false); });

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0 &&
                        shortcut->property("enabled").toBool() &&
                        QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS")
                              ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS")
                              : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
