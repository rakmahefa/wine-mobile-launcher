#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTextStream>
#include <QUrl>
#include <QSocketNotifier>

#include <csignal>
#include <unistd.h>

#include "phonefeatures.h"
#include "virtualgamepad.h"

#ifdef HAVE_LAYERSHELLQT
#include <LayerShellQt/Shell>
#endif

namespace {
int signalPipe[2] = {-1, -1};

void onTerminate(int)
{
    const char byte = 1;
    [[maybe_unused]] const auto n = ::write(signalPipe[1], &byte, 1);
}

// SIGTERM (fin du jeu, désinstallation) : sortir proprement de la boucle Qt pour
// que les destructeurs coupent le vibreur et retirent la manette virtuelle.
void quitOnTerminate(QCoreApplication *app)
{
    if (::pipe(signalPipe) != 0)
        return;
    auto *notifier = new QSocketNotifier(signalPipe[0], QSocketNotifier::Read, app);
    QObject::connect(notifier, &QSocketNotifier::activated, app, &QCoreApplication::quit);
    std::signal(SIGTERM, onTerminate);
    std::signal(SIGINT, onTerminate);
}
} // namespace

// Mode « --gamepad-overlay <rotation> » : processus séparé qui crée la manette
// virtuelle (uinput) et affiche la manette à l'écran dans une couche layer-shell
// au-dessus des fenêtres plein écran. Séparé du launcher pour que seule cette
// fenêtre-là soit une surface layer-shell.
static int runGamepadOverlay(int argc, char *argv[], int rotation, bool editMode, bool standalone,
                             bool vibration, int motionMode, double motionSensitivity, bool padOnly,
                             const QString &layoutProfile)
{
#ifdef HAVE_LAYERSHELLQT
    LayerShellQt::Shell::useLayerShell();
#endif
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("wine-mobile-launcher-gamepad"));
    quitOnTerminate(&app);

    VirtualGamepad pad;
    // Disposition de manette : profil propre au jeu, sinon la disposition commune.
    pad.setLayoutProfile(layoutProfile);
    QString error;
    // Mode édition : pas besoin de manette uinput, on ne fait que déplacer les boutons.
    if (!standalone && !pad.open(&error)) {
        QTextStream(stderr) << error << Qt::endl;
        return 3;
    }
    // Vibrations et mouvement du téléphone ; traite aussi les requêtes de retour de force de la manette.
    PhoneFeatures phone(&pad, rotation, vibration, motionMode, motionSensitivity);
    if (!standalone)
        phone.start();

    if (!VirtualGamepad::layerShellAvailable())
        QTextStream(stderr) << "Manette à l'écran : layer-shell-qt absent, l'overlay peut "
                               "rester sous les fenêtres plein écran." << Qt::endl;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("pad"), &pad);
    engine.rootContext()->setContextProperty(QStringLiteral("overlayRotation"), rotation);
    engine.rootContext()->setContextProperty(QStringLiteral("overlayEdit"), editMode);
    engine.rootContext()->setContextProperty(QStringLiteral("overlayStandalone"), standalone);
    engine.rootContext()->setContextProperty(QStringLiteral("overlayPadOnly"), padOnly);
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral(
        "qrc:/qt/qml/org/rakhenmanoa/wineLauncher/qml/GamepadOverlay.qml")));
    return app.exec();
}

int main(int argc, char *argv[])
{
    for (int i = 1; i < argc; ++i) {
        if (qstrcmp(argv[i], "--gamepad-overlay") == 0) {
            bool edit = false, standalone = false, vibration = false, padOnly = false;
            int motionMode = 0;
            double motionSensitivity = 1.0;
            QString layoutProfile;
            for (int j = i + 1; j < argc; ++j) {
                edit = edit || qstrcmp(argv[j], "--edit") == 0;
                standalone = standalone || qstrcmp(argv[j], "--standalone") == 0;
                vibration = vibration || qstrcmp(argv[j], "--vibration") == 0;
                padOnly = padOnly || qstrcmp(argv[j], "--pad-only") == 0;
                if (qstrcmp(argv[j], "--layout") == 0 && j + 1 < argc)
                    layoutProfile = QString::fromLocal8Bit(argv[j + 1]);
                if (qstrcmp(argv[j], "--motion") == 0 && j + 2 < argc) {
                    motionMode = QByteArray(argv[j + 1]).toInt();
                    motionSensitivity = QByteArray(argv[j + 2]).toDouble();
                }
            }
            return runGamepadOverlay(argc, argv, i + 1 < argc ? QByteArray(argv[i + 1]).toInt() : 0,
                                     edit || standalone, standalone, vibration, motionMode,
                                     motionSensitivity, padOnly, layoutProfile);
        }
    }

    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationName(QStringLiteral("org.rakhenmanoa"));
    QGuiApplication::setApplicationName(QStringLiteral("wine-mobile-launcher"));
    QGuiApplication::setApplicationVersion(QStringLiteral(WML_VERSION));

    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));

    QQmlApplicationEngine engine;
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    engine.load(QUrl(QStringLiteral(
        "qrc:/qt/qml/org/rakhenmanoa/wineLauncher/qml/main.qml")));

    // Test de l'empaquetage : bibliothèques et modules QML présents, puis sortie.
    if (app.arguments().contains(QStringLiteral("--smoke-test")))
        return engine.rootObjects().isEmpty() ? 1 : 0;

    return app.exec();
}
