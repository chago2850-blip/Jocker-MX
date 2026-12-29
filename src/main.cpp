// SPDX-FileCopyrightText: 2026 Santiago Miguel y colaboradores de Jocker-MX
// SPDX-License-Identifier: GPL-3.0-or-later
#include "app/DeckController.h"
#include "app/LibraryModel.h"
#include "app/Mixer.h"
#include "app/RecordingController.h"
#include "app/AutomixController.h"
#include "app/EventScheduler.h"
#include "app/KaraokeController.h"
#include "app/BroadcastController.h"
#include "app/UiPrefs.h"
#include "app/RadioController.h"
#include "app/RequestsController.h"
#include "app/AssistantController.h"
#include "app/DvsController.h"
#include "app/Language.h"
#include "app/VisualController.h"
#include "app/StreamController.h"
#include "app/CameraController.h"
#include "app/MicController.h"
#include "app/SamplerController.h"
#include "app/UpdateChecker.h"
#include "app/RemoteController.h"
#include "app/CrashLog.h"
#include "app/SandboxController.h"
#include "app/LinkController.h"
#include "app/LightsController.h"
#include "library/Importers.h"
#include "control/MidiManager.h"
#include "control/HidManager.h"
#include "engine/AudioEngine.h"
#include "library/LibraryDb.h"

#include <QCommandLineParser>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QKeyEvent>
#include <QTimer>
#include <QSettings>
#include <QStandardPaths>
#ifdef Q_OS_ANDROID
#include <QtCore/private/qandroidextras_p.h>
#include <QJniObject>
#include <QCoreApplication>
#endif

#ifndef JOCKER_VERSION
#define JOCKER_VERSION "0.15.0-dev"
#endif

int main(int argc, char* argv[]) {
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID) && QT_VERSION < QT_VERSION_CHECK(6, 5, 0)
    // Sólo con el Qt 6.4 del sistema (.deb/.rpm); el AppImage trae Qt 6.8 y usa Wayland directo.
    // En sesiones Wayland (GNOME, Zorin, Ubuntu…) el cliente Wayland de Qt 6.4 se cae al crear la interfaz
    // (QWaylandInputDevice::textInput). Se usa X11 por XWayland y, si no hay, Wayland. QT_QPA_PLATFORM lo cambia.
    const bool wayland = qgetenv("XDG_SESSION_TYPE") == "wayland" || !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY");
    if (wayland && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "xcb;wayland");
    // El cierre viene del método de entrada de texto de Wayland: con otro módulo (compose, que respeta las teclas
    // muertas para acentos) ya no se toca. Si el sistema ya define uno (ibus, fcitx…) se respeta.
    if (wayland && qEnvironmentVariableIsEmpty("QT_IM_MODULE"))
        qputenv("QT_IM_MODULE", "compose");
#endif
    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationName(QStringLiteral("Jocker-MX"));
    QGuiApplication::setOrganizationDomain(QStringLiteral("jocker-mx.org"));
    QGuiApplication::setApplicationName(QStringLiteral("Jocker-MX"));
    QGuiApplication::setApplicationVersion(QStringLiteral(JOCKER_VERSION));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/JockerMX/resources/icon-256.png")));
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    jx::CrashLog::install(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation), QStringLiteral(JOCKER_VERSION));

    QCommandLineParser cli;
    cli.setApplicationDescription(QStringLiteral("Jocker-MX — software DJ libre (GPL-3.0-or-later)"));
    cli.addHelpOption();
    cli.addVersionOption();
    QCommandLineOption optA({"a", "load-a"}, "Cargar archivo en el deck A", "archivo");
    QCommandLineOption optB({"b", "load-b"}, "Cargar archivo en el deck B", "archivo");
    QCommandLineOption optC("load-c", "Cargar archivo en el deck C (activa los 4 decks)", "archivo");
    QCommandLineOption optD("load-d", "Cargar archivo en el deck D (activa los 4 decks)", "archivo");
    QCommandLineOption optDecks("decks", "Número de decks: de 2 a 99 (se guarda)", "n");
    QCommandLineOption optPlay("play", "Reproducir los decks cargados al iniciar");
    QCommandLineOption optShot("screenshot", "Guardar captura de la ventana y salir", "png");
    QCommandLineOption optWait("wait", "Milisegundos antes de la captura", "ms", "2500");
    QCommandLineOption optLib("library", "Carpeta de música para el navegador", "carpeta");
    QCommandLineOption optPanel("panel", "Abrir un panel al iniciar (midi, sampler, automix, programacion, karaoke, video, camara, envivo, radio, videovivo, mic, pide, asistente, remoto, luces, dvs, atajos, audio)", "nombre");
    QCommandLineOption optQueue("queue", "Agregar un archivo a la cola de Automix (se puede repetir)", "archivo");
    QCommandLineOption optAutomix("automix", "Encender el Automix al iniciar");
    QCommandLineOption optBroadcast("broadcast", "Salir en vivo al iniciar (con la configuración guardada)");
    QCommandLineOption optRadio("radio", "Encender la radio local al iniciar");
    QCommandLineOption optRequests("requests", "Encender Pide-MX (peticiones del público) al iniciar");
    QCommandLineOption optUi("ui", "Interfaz: tactil o escritorio (sin guardar la preferencia)", "modo");
    QCommandLineOption optSize("size", "Tamaño de la ventana, p. ej. 800x400 (pruebas)", "AxB");
    // «--visual» lo toma Qt en Linux/X11 como id de visual de X (y la ventana no abre): por eso «visual-style»
    QCommandLineOption optVisual("visual-style", "Estilo de visuales al iniciar (0 espectro, 1 ondas, 2 partículas, 3 túnel, 4 láser)", "n");
    QCommandLineOption optFx("fx", "Efecto de video al iniciar (0 ninguno … 6 pulso)", "n");
    QCommandLineOption optStream("stream", "Empezar el video en vivo al iniciar (con la configuración guardada)");
    QCommandLineOption optStreamUrl("stream-url", "Servidor RTMP para el video en vivo (se guarda), p. ej. rtmp://localhost/live", "url");
    QCommandLineOption optStreamKey("stream-key", "Clave de transmisión (se guarda)", "clave");
    QCommandLineOption optStreamRecord("stream-record", "Guardar el programa (video + audio) en un .flv, sin servidor", "archivo");
    QCommandLineOption optStreamQuality("stream-quality", "Calidad del video en vivo: 480, 720 o 1080 (se guarda)", "p");
    QCommandLineOption optDvs("dvs", "Encender los vinilos de control (DVS) al iniciar (JX_FAKE_DVS=1: tocadiscos de prueba)");
    QCommandLineOption optMic("mic", "Abrir el micrófono al iniciar (JX_FAKE_MIC=1: voz de prueba)");
    QCommandLineOption optCamera("camera", "Encender la cámara web al iniciar (JX_FAKE_CAMERA=1: cámara de prueba)");
    QCommandLineOption optImport("import", "Importar una biblioteca: .xml de Rekordbox, collection.nml de Traktor o carpeta _Serato_", "ruta");
    QCommandLineOption optRemote("remote", "Encender el control remoto web (celular) al iniciar");
    QCommandLineOption optAudience("audience", "Abrir la pantalla del público al iniciar (con --screenshot se guarda también como …-publico.png)");
    cli.addOptions({optA, optB, optC, optD, optDecks, optPlay, optShot, optWait, optLib, optPanel, optQueue, optAutomix, optBroadcast, optUi, optSize, optRadio,
                    optVisual, optFx, optAudience, optStream, optStreamUrl, optStreamKey, optStreamRecord, optStreamQuality, optCamera, optMic, optRequests, optDvs, optImport, optRemote});
    cli.process(app);

    // Tipografía propia (Montserrat fija + iconos; ver tools/build_ui_font.py)
    QString uiFamily;
    for (const char* w : {"Medium", "SemiBold", "Bold", "Black"}) {
        const int id = QFontDatabase::addApplicationFont(QStringLiteral(":/JockerMX/resources/fonts/JockerSans-%1.ttf").arg(QLatin1String(w)));
        if (id >= 0 && uiFamily.isEmpty()) uiFamily = QFontDatabase::applicationFontFamilies(id).value(0);
    }
    if (!uiFamily.isEmpty()) {
        QFont f(uiFamily);
        f.setPixelSize(13);
        f.setWeight(QFont::Medium);
        QGuiApplication::setFont(f);
    }

    if (!jx::LibraryDb::open()) qWarning("No se pudo abrir la base de datos de la biblioteca.");

    // A-D siempre; más (hasta 99) si se pidieron: se crean al arrancar
    if (cli.isSet(optDecks)) QSettings().setValue("mixer/decks", std::clamp(cli.value(optDecks).toInt(), 2, jx::Mixer::kMaxDecks));
    const int nDecks = std::max(4, jx::Mixer::savedDecksSetting());
    jx::AudioEngine engine(nDecks);
    if (!engine.start(QSettings().value("audio/device").toString(), QSettings().value("audio/period", 256).toInt())) qWarning("Sin dispositivo de audio: la interfaz funcionará en silencio.");

    std::vector<std::unique_ptr<jx::DeckController>> deckStore;
    QList<jx::DeckController*> allDecks;
    for (int i = 0; i < nDecks; ++i) {
        deckStore.push_back(std::make_unique<jx::DeckController>(&engine, i));
        allDecks << deckStore.back().get();
    }
    jx::DeckController &deckA = *allDecks[0], &deckB = *allDecks[1], &deckC = *allDecks[2], &deckD = *allDecks[3];
    for (int i = 0; i < nDecks; ++i) {
        allDecks[i]->setPartner(allDecks[i < 2 ? 1 - i : i % 2]);   // A↔B; los de la izquierda con A, los de la derecha con B
        allDecks[i]->setPeers(allDecks);
    }
    jx::Mixer mixer(&engine, allDecks);
    jx::LibraryModel library;
    jx::SamplerController sampler(&engine);
    jx::RecordingController recorder(&engine, allDecks);
    jx::MidiManager midi(allDecks, &mixer, &sampler, &recorder);
    jx::HidManager hid(&midi);
    jx::AutomixController automix(&deckA, &deckB, &mixer);
    midi.setAutomix(&automix);
    jx::EventScheduler scheduler(&automix, &deckA, &deckB, &mixer, &recorder);
    jx::KaraokeController karaoke(&deckA, &deckB, &mixer);
    jx::BroadcastController broadcast(&engine, &deckA, &deckB, &mixer);
    jx::RadioController radio(&engine, &deckA, &deckB, &mixer);
    jx::RequestsController requests(&library, &automix, &deckA, &deckB, &mixer);
    jx::AssistantController assistant(&library, &automix, &deckA, &deckB);
    jx::VisualController visuals(&engine, &deckA, &deckB, &mixer);
    if (cli.isSet(optVisual)) { visuals.setAutoCycle(false); visuals.setStyle(cli.value(optVisual).toInt()); }
    if (cli.isSet(optFx)) visuals.setEffect(cli.value(optFx).toInt());
    jx::StreamController stream(&engine, &deckA, &deckB, &mixer, &karaoke, &visuals, &recorder);
    jx::CameraController camera;
    jx::MicController mic(&engine);
    jx::DvsController dvs(&engine, &deckA, &deckB);
    jx::SandboxController sandbox(&engine, allDecks, &mixer);
    midi.setSandbox(&sandbox);
    jx::LinkController abletonLink(&engine, allDecks);
    jx::LightsController lights(allDecks);
    jx::RemoteController remote(allDecks, &mixer, &automix, &sampler, &recorder);
    jx::UpdateChecker updates(QStringLiteral(JOCKER_VERSION));
    jx::CrashLog crashes;
    stream.setCamera(&camera);
    if (cli.isSet(optStreamUrl)) { stream.setService(3); stream.setServer(cli.value(optStreamUrl)); }
    if (cli.isSet(optStreamKey)) stream.setStreamKey(cli.value(optStreamKey));
    if (cli.isSet(optStreamQuality)) { const int q = cli.value(optStreamQuality).toInt(); stream.setQuality(q >= 1080 ? 2 : q >= 720 ? 1 : 0); }
    if (cli.isSet(optQueue)) { automix.clear(); automix.add(cli.values(optQueue)); }
    if (cli.isSet(optLib)) library.setFolder(cli.value(optLib));
    for (jx::DeckController* d : allDecks) {
        QObject::connect(d, &jx::DeckController::trackLoaded, &library, &jx::LibraryModel::setAnalysis);
        QObject::connect(d, &jx::DeckController::played, &library, &jx::LibraryModel::onPlayed);
    }

#ifdef Q_OS_ANDROID
    // Permiso para leer la música del teléfono/tableta (Android 13+: READ_MEDIA_AUDIO; antes: almacenamiento)
    {
        bool granted = false;
        for (const QString perm : {QStringLiteral("android.permission.READ_MEDIA_AUDIO"),
                                   QStringLiteral("android.permission.READ_EXTERNAL_STORAGE")}) {
            if (QtAndroidPrivate::checkPermission(perm).result() == QtAndroidPrivate::Authorized) { granted = true; break; }
            if (QtAndroidPrivate::requestPermission(perm).result() == QtAndroidPrivate::Authorized) { granted = true; break; }
        }
        if (granted) library.rescan();
    }
#endif

    jx::UiPrefs ui;   // antes del motor QML: debe sobrevivirle al cerrar
    if (cli.isSet(optUi)) ui.forceTouch(cli.value(optUi).startsWith(QLatin1String("t")));
    jx::Language language;   // antes del motor QML: debe vivir más que él
    QQmlApplicationEngine qml;
    language.setEngine(&qml);
    language.apply();
    qml.rootContext()->setContextProperty(QStringLiteral("deckA"), &deckA);
    qml.rootContext()->setContextProperty(QStringLiteral("deckB"), &deckB);
    qml.rootContext()->setContextProperty(QStringLiteral("deckC"), &deckC);
    qml.rootContext()->setContextProperty(QStringLiteral("deckD"), &deckD);
    qml.rootContext()->setContextProperty(QStringLiteral("mixer"), &mixer);
    qml.rootContext()->setContextProperty(QStringLiteral("library"), &library);
    qml.rootContext()->setContextProperty(QStringLiteral("midi"), &midi);
    qml.rootContext()->setContextProperty(QStringLiteral("hid"), &hid);
    qml.rootContext()->setContextProperty(QStringLiteral("sampler"), &sampler);
    qml.rootContext()->setContextProperty(QStringLiteral("recorder"), &recorder);
    qml.rootContext()->setContextProperty(QStringLiteral("automix"), &automix);
    qml.rootContext()->setContextProperty(QStringLiteral("scheduler"), &scheduler);
    qml.rootContext()->setContextProperty(QStringLiteral("karaoke"), &karaoke);
    qml.rootContext()->setContextProperty(QStringLiteral("broadcast"), &broadcast);
    qml.rootContext()->setContextProperty(QStringLiteral("uiPrefs"), &ui);
    qml.rootContext()->setContextProperty(QStringLiteral("radio"), &radio);
    qml.rootContext()->setContextProperty(QStringLiteral("requests"), &requests);
    qml.rootContext()->setContextProperty(QStringLiteral("assistant"), &assistant);
    qml.rootContext()->setContextProperty(QStringLiteral("visuals"), &visuals);
    qml.rootContext()->setContextProperty(QStringLiteral("stream"), &stream);
    qml.rootContext()->setContextProperty(QStringLiteral("camera"), &camera);
    qml.rootContext()->setContextProperty(QStringLiteral("mic"), &mic);
    qml.rootContext()->setContextProperty(QStringLiteral("dvs"), &dvs);
    qml.rootContext()->setContextProperty(QStringLiteral("i18n"), &language);
    qml.rootContext()->setContextProperty(QStringLiteral("remote"), &remote);
    qml.rootContext()->setContextProperty(QStringLiteral("updates"), &updates);
    qml.rootContext()->setContextProperty(QStringLiteral("crashes"), &crashes);
    qml.rootContext()->setContextProperty(QStringLiteral("sandbox"), &sandbox);
    qml.rootContext()->setContextProperty(QStringLiteral("abletonLink"), &abletonLink);
    qml.rootContext()->setContextProperty(QStringLiteral("lights"), &lights);
    qml.rootContext()->setContextProperty(QStringLiteral("startupAudience"), cli.isSet(optAudience));
    qml.rootContext()->setContextProperty(QStringLiteral("startupPanel"), cli.value(optPanel));
    qml.rootContext()->setContextProperty(QStringLiteral("appVersion"), QStringLiteral(JOCKER_VERSION));
    QObject::connect(&qml, &QQmlApplicationEngine::objectCreationFailed, &app,
                     []() { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    // El módulo JockerMX (qmldir con el singleton Theme) vive en qrc:/JockerMX;
    // sin esta ruta solo se encontraba al ejecutar desde el directorio de compilación.
    qml.addImportPath(QStringLiteral("qrc:/"));
    qml.load(QUrl(QStringLiteral("qrc:/JockerMX/qml/Main.qml")));
    if (qml.rootObjects().isEmpty()) return 1;
    if (cli.isSet(optSize)) {
        const QStringList wh = cli.value(optSize).split(QLatin1Char('x'));
        if (auto* win = qobject_cast<QQuickWindow*>(qml.rootObjects().first()); win && wh.size() == 2)
            win->resize(wh[0].toInt(), wh[1].toInt());
    }
#ifdef Q_OS_ANDROID
    // Pantalla siempre encendida mientras Jocker-MX está abierto (FLAG_KEEP_SCREEN_ON)
    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([]() {
        QJniObject activity = QNativeInterface::QAndroidApplication::context();
        QJniObject window = activity.callObjectMethod("getWindow", "()Landroid/view/Window;");
        if (window.isValid()) window.callMethod<void>("addFlags", "(I)V", 128);
    });
#endif

    if ((cli.isSet(optC) || cli.isSet(optD)) && mixer.deckCount() < 4) mixer.setDeckCount(4);
    if (cli.isSet(optA)) deckA.load(cli.value(optA));
    if (cli.isSet(optC)) deckC.load(cli.value(optC));
    if (cli.isSet(optD)) deckD.load(cli.value(optD));
    if (cli.isSet(optB)) deckB.load(cli.value(optB));
    if (cli.isSet(optAutomix)) automix.setEnabled(true);
    if (cli.isSet(optBroadcast)) broadcast.start();
    if (cli.isSet(optRadio)) radio.start();
    if (cli.isSet(optRequests)) requests.start();
    if (cli.isSet(optCamera)) camera.setEnabled(true);
    if (cli.isSet(optMic)) mic.setOn(true);
    if (cli.isSet(optDvs)) dvs.setOn(true);
    if (cli.isSet(optStream)) stream.start();
    if (cli.isSet(optRemote) || remote.autoStart()) remote.start();
    if (cli.isSet(optImport)) library.importFrom(cli.value(optImport));
    if (!cli.isSet(optShot)) QTimer::singleShot(5000, &updates, &jx::UpdateChecker::checkIfDue);
    if (cli.isSet(optStreamRecord)) stream.startRecordingOnly(cli.value(optStreamRecord));
    if (cli.isSet(optPlay)) {
        auto startWhenReady = [](jx::DeckController* d) {
            QObject::connect(d, &jx::DeckController::trackChanged, d, [d]() {
                if (d->loaded() && !d->playing()) d->playPause();
            });
        };
        startWhenReady(&deckA);
        startWhenReady(&deckB);
        if (cli.isSet(optC)) startWhenReady(&deckC);
        if (cli.isSet(optD)) startWhenReady(&deckD);
    }
    // Pruebas de la navegación con control remoto: JX_SIMULATE_KEYS="Up,Right,Return,Back"
    if (const QByteArray keys = qgetenv("JX_SIMULATE_KEYS"); !keys.isEmpty()) {
        auto* win = qobject_cast<QQuickWindow*>(qml.rootObjects().first());
        int delay = 1500;
        for (const QByteArray& k : keys.split(',')) {
            const int key = k == "Up" ? Qt::Key_Up : k == "Down" ? Qt::Key_Down : k == "Left" ? Qt::Key_Left
                          : k == "Right" ? Qt::Key_Right : k == "Back" ? Qt::Key_Back : Qt::Key_Return;
            QTimer::singleShot(delay, &app, [win, key]() {
                QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier);
                QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier);
                QCoreApplication::sendEvent(win, &press);
                QCoreApplication::sendEvent(win, &release);
            });
            delay += 250;
        }
    }
    if (cli.isSet(optShot)) {
        const QString file = cli.value(optShot);
        QTimer::singleShot(cli.value(optWait).toInt(), &app, [&qml, file]() {
            auto* win = qobject_cast<QQuickWindow*>(qml.rootObjects().first());
            if (win) win->grabWindow().save(file);
            for (QWindow* w : QGuiApplication::topLevelWindows()) {   // pantalla del público, si está abierta
                auto* qw = qobject_cast<QQuickWindow*>(w);
                if (qw && qw != win && qw->isVisible()) {
                    QString other = file;
                    other.insert(other.lastIndexOf(QLatin1Char('.')), QStringLiteral("-publico"));
                    qw->grabWindow().save(other);
                }
            }
            QCoreApplication::quit();
        });
    }
    const int rc = app.exec();
    requests.stop();
    remote.stop();
    stream.stop();     // cierra el video en vivo (y su copia .flv)
    camera.setEnabled(false);
    mic.setOn(false);
    recorder.stop();   // cierra el WAV y escribe la lista de canciones
    engine.stop();
    return rc;
}
