// SPDX-License-Identifier: MIT
#include "director.h"

#include <QCommandLineParser>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTimer>

namespace {

QStringList g_qmlProblems;
QtMessageHandler g_previousHandler = nullptr;

void collectQmlProblems(QtMsgType type, const QMessageLogContext &ctx, const QString &msg)
{
    const bool fromQml = msg.contains(QLatin1String(".qml")) || msg.startsWith(QLatin1String("qrc:"))
                         || (ctx.category && QByteArray(ctx.category).startsWith("qt.qml"));
    if (type >= QtWarningMsg && fromQml)
        g_qmlProblems << msg;
    if (g_previousHandler)
        g_previousHandler(type, ctx, msg);
}

// Builds a small project so every view renders with real content.
void seedDemoProject(director::Director &core, const QString &dir)
{
    core.createProjectAt(dir, QStringLiteral("Smoke Test"));
    core.setVibeText(QStringLiteral("1940s film noir, high-contrast black and white."));
    const QString bill = core.addCharacter(QStringLiteral("Bill"));
    core.updateCharacter(bill, {{QStringLiteral("description"), QStringLiteral("Tall detective in a trench coat.")}});
    core.addOutfit(bill, QStringLiteral("Courtroom Attire"), QStringLiteral("Navy suit"));
    const QString loc = core.addLocation(QStringLiteral("Courthouse"));
    core.updateLocation(loc, {{QStringLiteral("description"), QStringLiteral("Marble hall.")}});
    const QString scene = core.addScene(QStringLiteral("Opening"));
    core.updateScene(scene, {{QStringLiteral("description"), QStringLiteral("@Bill:courtroom paces.")},
                             {QStringLiteral("location"), loc},
                             {QStringLiteral("dialogue"), QVariantList{QVariantMap{{QStringLiteral("character"), bill}, {QStringLiteral("line"), QStringLiteral("Order!")}}}}});
    core.addPerformance(QStringLiteral("Shrug"), QString());
    core.setCurrentScene(scene);
}

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication::setOrganizationName(QStringLiteral("cd-4"));
    QGuiApplication::setOrganizationDomain(QStringLiteral("cd-4.github.io"));
    // "Director" is the internal name: settings and keychain entries are stored under it.
    QGuiApplication::setApplicationName(QStringLiteral("Director"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Genesis Studio"));
    QGuiApplication::setApplicationVersion(QStringLiteral(DIRECTOR_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.cd_4.Director"));

    QGuiApplication app(argc, argv);
    app.setWindowIcon(QIcon(QStringLiteral(":/qt/qml/Director/resources/icons/director.svg")));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Genesis Studio: an AI-forward video editor"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption screenshot(QStringLiteral("screenshot"),
                                  QStringLiteral("Render the window to <file> after a delay and quit."),
                                  QStringLiteral("file"));
    QCommandLineOption delay(QStringLiteral("screenshot-delay"), QStringLiteral("Delay in ms."), QStringLiteral("ms"),
                             QStringLiteral("1500"));
    QCommandLineOption view(QStringLiteral("view"), QStringLiteral("Initial section (vibe, characters, locations, performances, scenes, timeline)."),
                            QStringLiteral("name"));
    QCommandLineOption smoke(QStringLiteral("smoke-test"),
                             QStringLiteral("Open a demo project, visit every view and exit non-zero on QML warnings."));
    QCommandLineOption demo(QStringLiteral("demo"), QStringLiteral("Create and open a demo project in <dir>."), QStringLiteral("dir"));
    QCommandLineOption stepOpt(QStringLiteral("step"), QStringLiteral("Run a UI step (preview, graybox) after start."), QStringLiteral("name"));
    parser.addOptions({screenshot, delay, view, smoke, demo, stepOpt});
    parser.addPositionalArgument(QStringLiteral("project"), QStringLiteral("Project folder to open."));
    parser.process(app);

    // Fusion renders identically on every platform and follows our palette.
    QQuickStyle::setStyle(QStringLiteral("Fusion"));

    const bool smokeTest = parser.isSet(smoke);
    QTemporaryDir smokeDir;
    if (smokeTest) {
        g_previousHandler = qInstallMessageHandler(collectQmlProblems);
        QGuiApplication::setApplicationName(QStringLiteral("Director-smoke-test"));
    }

    director::Director core(smokeTest ? smokeDir.filePath(QStringLiteral("config")) : QString());
    qmlRegisterSingletonInstance("Director.Core", 1, 0, "App", &core);

    if (smokeTest)
        seedDemoProject(core, smokeDir.filePath(QStringLiteral("project")));
    else if (parser.isSet(demo))
        seedDemoProject(core, parser.value(demo));
    else if (!parser.positionalArguments().isEmpty())
        core.openProject(parser.positionalArguments().first());

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("initialView"), parser.value(view));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Director", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    QObject *root = engine.rootObjects().first();

    if (smokeTest) {
        const QStringList sections{QStringLiteral("vibe"), QStringLiteral("characters"), QStringLiteral("locations"),
                                   QStringLiteral("performances"), QStringLiteral("scenes"), QStringLiteral("timeline")};
        auto step = std::make_shared<int>(0);
        auto *timer = new QTimer(&app);
        timer->setInterval(400);
        QObject::connect(timer, &QTimer::timeout, &app, [=, &core] {
            const int i = (*step)++;
            if (i < sections.size()) {
                root->setProperty("section", sections[i]);
                root->setProperty("jobsOpen", i % 2 == 0);
                return;
            }
            const QStringList extra{QStringLiteral("preview"), QStringLiteral("graybox"), QStringLiteral("closeGraybox"), QStringLiteral("prefs")};
            const int e = i - int(sections.size());
            if (e < extra.size()) {
                if (extra[e] == QLatin1String("prefs"))
                    QMetaObject::invokeMethod(root, "openPreferences", Qt::DirectConnection);
                else
                    QMetaObject::invokeMethod(root, "smokeStep", Qt::DirectConnection, Q_ARG(QVariant, extra[e]));
                return;
            }
            if (e == extra.size()) {
                core.closeProject(); // back to the welcome screen
                return;
            }
            timer->stop();
            if (g_qmlProblems.isEmpty()) {
                fprintf(stdout, "Smoke test passed: %lld views, no QML warnings.\n", qlonglong(sections.size() + 5));
                QCoreApplication::exit(0);
            } else {
                fprintf(stderr, "Smoke test found %lld QML problem(s):\n", qlonglong(g_qmlProblems.size()));
                for (const auto &p : g_qmlProblems)
                    fprintf(stderr, "  %s\n", qPrintable(p));
                QCoreApplication::exit(3);
            }
        });
        timer->start();
    }

    if (parser.isSet(stepOpt)) {
        const QVariant name = parser.value(stepOpt);
        QTimer::singleShot(300, root, [root, name] { QMetaObject::invokeMethod(root, "smokeStep", Q_ARG(QVariant, name)); });
    }

    if (parser.isSet(screenshot)) {
        const QString file = parser.value(screenshot);
        QTimer::singleShot(parser.value(delay).toInt(), &app, [root, file] {
            auto *window = qobject_cast<QQuickWindow *>(root);
            const bool ok = window && window->grabWindow().save(file);
            QCoreApplication::exit(ok ? 0 : 2);
        });
    }
    return app.exec();
}
