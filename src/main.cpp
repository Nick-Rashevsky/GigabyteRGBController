#include "Config.h"
#include "Controller.h"
#include "LampArray.h"
#include "Localization.h"
#include "RgbFusion2.h"
#include "UiPreferences.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QHash>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QTextStream>
#include <QThread>
#include <QTimer>

#include <pwd.h>
#include <unistd.h>

namespace {

struct Cli
{
    Q_DECLARE_TR_FUNCTIONS(Cli)
};

// Set by CMake from the project version.
#ifndef GRC_VERSION
#define GRC_VERSION "0.0.0"
#endif

// Must match the installed desktop file's basename: on Wayland the compositor
// matches a window to its .desktop entry - and therefore to its icon and its
// name in the task switcher - through the app ID Qt derives from this.
const QString kDesktopFileName = QStringLiteral("GigabyteRGBController");

// One socket per user, so two people on the same machine do not collide.
QString instanceSocketName()
{
    return QStringLiteral("GigabyteRGBController-%1").arg(::getuid());
}

// A second copy would fight the first over one controller and one config file,
// so the request is handed to whoever is already running.
bool handedOverToRunningInstance()
{
    QLocalSocket sock;
    sock.connectToServer(instanceSocketName());
    if (!sock.waitForConnected(300))
        return false;

    sock.write("raise");
    sock.waitForBytesWritten(300);
    sock.disconnectFromServer();
    return true;
}

// Headless diagnostics: enumerate every hidraw node, show which one matches the
// RGB Fusion lighting collection, and try to talk to it. Useful over SSH and
// when debugging permissions.
int runProbe()
{
    QTextStream out(stdout);

    out << Cli::tr("=== hidraw device enumeration ===") << "\n";
    const QVector<HidRawInfo> nodes = HidRawDevice::enumerate();
    if (nodes.isEmpty())
        out << Cli::tr("(No visible hidraw devices)") << "\n";

    static const QByteArray kLightingUsage  = QByteArray::fromHex("0689FF09CC");
    static const QByteArray kLampArrayUsage = QByteArray::fromHex("055909 01A101");

    for (const HidRawInfo &info : nodes) {
        const bool isIte      = (info.vendorId == RgbFusion2::kVendorId);
        const bool isLighting = info.reportDescriptor.contains(kLightingUsage);
        const bool isLamp     = info.reportDescriptor.startsWith(kLampArrayUsage);

        const QString tag = isLighting ? Cli::tr("<= RGB Fusion interface (0xFF89/0xCC)")
                        : isLamp     ? Cli::tr("<= HID LampArray interface (0x59)")
                        : isIte      ? Cli::tr("(ITE, another interface)")
                                     : QString();

        out << QString::asprintf("%-16s %04x:%04x  %-34s %s\n",
                                 qPrintable(info.path),
                                 info.vendorId, info.productId,
                                 qPrintable(info.name), qPrintable(tag));
    }

    out << "\n" << Cli::tr("=== Opening the lighting interface ===") << "\n";
    RgbFusion2 rgb;
    QString error;
    if (!rgb.openFirstDevice(&error)) {
        out << Cli::tr("Failed: %1").arg(error) << "\n";
        return 1;
    }
    out << Cli::tr("Opened: %1").arg(rgb.devicePath()) << "\n";

    if (!rgb.initialize(&error)) {
        out << Cli::tr("Initialization failed: %1").arg(error) << "\n";
        return 1;
    }

    const RgbFusion2::DeviceInfo &info = rgb.deviceInfo();
    out << Cli::tr("Product name  : %1").arg(info.productName) << "\n"
        << Cli::tr("Firmware      : %1").arg(info.firmwareVersion) << "\n"
        << "Product       : " << info.product << "\n"
        << "DeviceNum     : " << info.deviceNum << "\n"
        << "StripDetect   : 0x" << QString::number(info.stripDetect, 16) << "\n"
        << "StripCtrlLen0 : " << info.stripCtrlLength0 << "\n"
        << "StripCtrlLen1 : " << info.stripCtrlLength1 << "\n"
        << "SuppCmdFlag   : 0x" << QString::number(info.suppCmdFlag, 16) << "\n"
        << "ChipId        : 0x" << QString::number(info.chipId, 16) << "\n"
        << "\n" << Cli::tr("Raw information report:") << "\n" << RgbFusion2::hexDump(info.raw) << "\n";

    out << "\n" << Cli::tr("=== Addressable RGB strip headers ===") << "\n";
    for (int h = 0; h < RgbFusion2::kStripHeaderCount; ++h) {
        RgbFusion2::StripInfo si;
        if (!rgb.scanStripHeader(h, &si, true, &error)) {
            out << Cli::tr("  Strip header %1: scan failed — %2").arg(h).arg(error) << "\n";
            continue;
        }
        if (si.numStrip == 0) {
            out << Cli::tr("  Strip header %1: no strip connected").arg(h) << "\n";
        } else {
            QStringList parts;
            for (uint16_t n : si.ledCounts)
                parts << QString::number(n);
            out << Cli::tr("  Strip header %1: segments: %2, LEDs: %3 = %4").arg(h).arg(si.numStrip)
                       .arg(parts.join(QLatin1Char('+'))).arg(si.totalLeds) << "\n";
        }
    }

    out << "\n" << Cli::tr("=== HID LampArray interface ===") << "\n";
    LampArray lamp;
    if (!lamp.openFirstDevice(&error)) {
        out << Cli::tr("Could not open: %1").arg(error) << "\n";
        return 0;
    }
    out << Cli::tr("Opened: %1").arg(lamp.devicePath()) << "\n";
    if (!lamp.queryAttributes(&error)) {
        out << Cli::tr("Could not read attributes: %1").arg(error) << "\n";
        return 0;
    }
    const LampArray::Attributes &a = lamp.attributes();
    out << Cli::tr("Lamp count    : %1").arg(a.lampCount) << "\n"
        << Cli::tr("Bounds (µm)   : %1 x %2 x %3").arg(a.boundingBoxWidthUm)
               .arg(a.boundingBoxHeightUm).arg(a.boundingBoxDepthUm) << "\n"
        << Cli::tr("Kind          : %1").arg(LampArray::kindName(a.kind)) << "\n"
        << Cli::tr("Min. update interval: %1 µs").arg(a.minUpdateIntervalUs) << "\n\n";

    for (const LampArray::LampInfo &l : lamp.lamps()) {
        out << Cli::tr("  Lamp %1  Position (%2, %3, %4) µm  Purpose %5 %6")
                   .arg(l.id, -4).arg(l.positionXUm, 8).arg(l.positionYUm, 8)
                   .arg(l.positionZUm, 8).arg(LampArray::purposeNames(l.purposes), -12)
                   .arg(l.isProgrammable ? Cli::tr("Programmable") : QString())
            << "\n";
    }

    return 0;
}

// Opens and initialises the lighting interface, optionally waiting for it to
// turn up. Resume and login both race the USB stack: the unit used to paper
// over that with a fixed `sleep 3`, which is both too long when the controller
// is already there and too short when it is not.
bool openWithWait(RgbFusion2 *rgb, int waitSeconds, QString *error)
{
    QElapsedTimer clock;
    clock.start();

    for (;;) {
        if (rgb->openFirstDevice(error) && rgb->initialize(error))
            return true;
        rgb->close();

        if (clock.elapsed() >= qint64(waitSeconds) * 1000)
            return false;
        QThread::msleep(500);
    }
}

// Resolves another account's config file. A restore that runs at resume is a
// root system unit, and root's own XDG paths are not where the settings are.
QString configPathForUser(const QString &user)
{
    const struct passwd *pw = ::getpwnam(user.toLocal8Bit().constData());
    if (!pw)
        return QString();
    return QString::fromLocal8Bit(pw->pw_dir)
           + QStringLiteral("/.config/GigabyteRGBController/zones.ini");
}

bool parseMode(const QString &s, RgbFusion2::Mode *mode)
{
    static const QHash<QString, RgbFusion2::Mode> kNames = {
        {QStringLiteral("off"),       RgbFusion2::Mode::Off},
        {QStringLiteral("static"),    RgbFusion2::Mode::Static},
        {QStringLiteral("breathing"), RgbFusion2::Mode::Breathing},
        {QStringLiteral("flash"),     RgbFusion2::Mode::Flash},
        {QStringLiteral("dflash"),    RgbFusion2::Mode::DoubleFlash},
        {QStringLiteral("cycle"),     RgbFusion2::Mode::ColorCycle},
    };
    const auto it = kNames.constFind(s.toLower());
    if (it == kNames.constEnd())
        return false;
    *mode = it.value();
    return true;
}

// Applies a saved profile without opening the UI - the point of profiles for
// anyone who, quite reasonably, does not keep this program running: the effects
// stay in the controller, so a keybinding that runs one command is the whole
// interaction.
int runProfile(const QString &name, int waitSeconds)
{
    QTextStream out(stdout);

    ZoneSetting zones[RgbFusion2::kZoneCount];
    if (!Config::loadProfile(name, zones)) {
        out << Cli::tr("No profile named “%1”. Available profiles:").arg(name) << "\n";
        const QStringList names = Config::profileNames();
        if (names.isEmpty())
            out << Cli::tr("  (None)") << "\n";
        for (const QString &n : names)
            out << "  " << n << "\n";
        return 2;
    }

    RgbFusion2 rgb;
    QString error;
    if (!openWithWait(&rgb, waitSeconds, &error)) {
        out << Cli::tr("Failed: %1").arg(error) << "\n";
        return 1;
    }
    if (!Config::apply(rgb, zones, &error)) {
        out << Cli::tr("Could not apply: %1").arg(error) << "\n";
        return 1;
    }

    // The live state follows, so the GUI and a later --restore agree with what
    // is actually on the board.
    Config::save(zones);
    Config::setActiveProfile(name);

    out << Cli::tr("Applied profile “%1”").arg(name) << "\n";
    return 0;
}

// Headless control, so the tool is usable from scripts and systemd units.
int runSet(const QStringList &args)
{
    QTextStream out(stdout);

    RgbFusion2::Mode  mode  = RgbFusion2::Mode::Static;
    RgbFusion2::Speed speed = RgbFusion2::Speed::Normal;
    QColor colour(255, 0, 0);
    int zone = -1, brightness = -1, minBright = 0;

    if (args.isEmpty() || !parseMode(args.first(), &mode)) {
        out << Cli::tr("Unknown mode. Available modes: off static breathing flash dflash cycle") << "\n";
        return 2;
    }

    for (int i = 1; i < args.size(); ++i) {
        const QString a = args.at(i);
        const QString v = (i + 1 < args.size()) ? args.at(i + 1) : QString();
        if (a == QLatin1String("--color") && !v.isEmpty()) {
            colour = QColor(v);
            if (!colour.isValid()) { out << Cli::tr("Invalid color: %1").arg(v) << "\n"; return 2; }
            ++i;
        } else if (a == QLatin1String("--zone") && !v.isEmpty()) {
            zone = v.toInt(); ++i;
        } else if (a == QLatin1String("--brightness") && !v.isEmpty()) {
            brightness = v.toInt(); ++i;
        } else if (a == QLatin1String("--min-brightness") && !v.isEmpty()) {
            minBright = v.toInt(); ++i;
        } else if (a == QLatin1String("--speed") && !v.isEmpty()) {
            speed = static_cast<RgbFusion2::Speed>(qBound(0, v.toInt(), 5)); ++i;
        } else {
            out << Cli::tr("Unknown argument: %1").arg(a) << "\n";
            return 2;
        }
    }

    if (brightness < 0)
        brightness = RgbFusion2::maxBrightness(mode);

    RgbFusion2 rgb;
    QString error;
    if (!rgb.openFirstDevice(&error) || !rgb.initialize(&error)) {
        out << Cli::tr("Failed: %1").arg(error) << "\n";
        return 1;
    }

    for (int z = 0; z < RgbFusion2::kZoneCount; ++z) {
        if (zone >= 0 && z != zone)
            continue;
        if (!rgb.setZone(z, mode, colour, brightness, speed, minBright, &error)) {
            out << Cli::tr("Could not set zone %1: %2").arg(z).arg(error) << "\n";
            return 1;
        }
    }
    if (!rgb.apply(&error)) {
        out << Cli::tr("Could not commit changes: %1").arg(error) << "\n";
        return 1;
    }

    // Merge into the saved config so --restore reproduces this state. Only the
    // effect fields are touched - zone detection results and custom names must
    // survive a --set.
    ZoneSetting saved[RgbFusion2::kZoneCount];
    Config::load(saved);
    for (int z = 0; z < RgbFusion2::kZoneCount; ++z) {
        if (zone >= 0 && z != zone)
            continue;
        ZoneSetting &s = saved[z];
        s.mode          = mode;
        s.colour        = colour;
        s.brightness    = brightness;
        s.minBrightness = minBright;
        s.speed         = speed;
        s.managed       = true;
    }
    Config::save(saved);

    out << Cli::tr("Applied %1").arg(RgbFusion2::modeName(mode));
    if (RgbFusion2::modeUsesColor(mode))
        out << " " << colour.name().toUpper();
    out << "  " << Cli::tr("Brightness %1").arg(brightness)
        << "  " << (zone < 0 ? Cli::tr("All zones") : Cli::tr("Zone %1").arg(zone))
        << "\n";
    return 0;
}

// Brings up the Qt Quick UI. With `screenshotPath` set it renders one frame,
// writes it out and exits instead of entering the event loop.
int runGui(int argc, char *argv[], const QString &screenshotPath = QString(),
           int screenshotPage = 0)
{
    // The software renderer keeps `-platform offscreen` working on machines
    // with no GPU context available, which is the whole point of screenshot
    // mode.
    const bool takingScreenshot = !screenshotPath.isEmpty();
    if (takingScreenshot)
        qputenv("QT_QUICK_BACKEND", "software");

    QGuiApplication app(argc, argv);
    const ApplicationTranslations translations;
    app.setApplicationName(QStringLiteral("GigabyteRGBController"));
    app.setApplicationDisplayName(QStringLiteral("Gigabyte RGB Controller"));
    app.setOrganizationName(QStringLiteral("GigabyteRGBController"));
    app.setApplicationVersion(QStringLiteral(GRC_VERSION));
    app.setDesktopFileName(kDesktopFileName);
    // Wayland takes the icon from the desktop entry above; this is what X11 and
    // the window list on some compositors use. Resolves to nothing when the
    // icon has not been installed, which is harmless.
    app.setWindowIcon(QIcon::fromTheme(kDesktopFileName));

    // Screenshot mode is a build-time aid and deliberately exempt: it must work
    // while a normal instance is up.
    if (screenshotPath.isEmpty() && handedOverToRunningInstance()) {
        QTextStream(stdout) << Cli::tr("Another instance is running. Asked it to show its window.") << "\n";
        return 0;
    }

    Controller controller(takingScreenshot ? Controller::Startup::Screenshot
                                           : Controller::Startup::Live);

    UiPreferences preferences;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("Preferences"), &preferences);
    engine.rootContext()->setContextProperty(QStringLiteral("ScreenshotMode"), takingScreenshot);
    engine.rootContext()->setContextProperty(QStringLiteral("Ctl"), &controller);

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, []() { QCoreApplication::exit(1); },
                     Qt::QueuedConnection);

    engine.loadFromModule("GigabyteRGBController", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;

    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if (!window) {
        QTextStream(stdout) << Cli::tr("The root object is not a window.") << "\n";
        return 1;
    }

    // The other half of the single-instance handshake: a later launch connects
    // here instead of opening a second window.
    QLocalServer instanceServer;
    if (screenshotPath.isEmpty()) {
        // A crash leaves the socket file behind and every later launch would
        // then fail to listen; removing it first is the documented remedy.
        QLocalServer::removeServer(instanceSocketName());
        instanceServer.listen(instanceSocketName());
        QObject::connect(&instanceServer, &QLocalServer::newConnection, window, [&]() {
            while (QLocalSocket *conn = instanceServer.nextPendingConnection())
                conn->deleteLater();
            window->show();
            // Wayland only honours this with an activation token from the other
            // side, so treat it as best effort rather than a guarantee. raise()
            // is deliberately not called: no Wayland plugin implements it and
            // it only prints a warning.
            window->requestActivate();
        });
    }

    if (screenshotPath.isEmpty())
        return app.exec();

    // Give the scene graph a moment to lay out and paint before grabbing;
    // grabWindow() on a window that has not settled yields a blank frame.
    // Tab strip lives in QML; screenshot mode reaches it through the root
    // object so the README's images can be regenerated rather than hand-taken.
    window->setProperty("currentPage", qBound(0, screenshotPage, 3));

    int result = 0;
    QTimer::singleShot(600, &app, [&]() {
        const bool ok = window->grabWindow().save(screenshotPath);
        QTextStream(stdout) << (ok ? Cli::tr("Saved %1") : Cli::tr("Could not save %1")).arg(screenshotPath) << "\n";
        result = ok ? 0 : 1;
        QCoreApplication::quit();
    });

    app.exec();
    return result;
}

} // namespace

int main(int argc, char *argv[])
{
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);

    // These apply to every mode, so they are pulled out of the list before the
    // mode is dispatched on args.first(), and may appear at either end.
    int waitSeconds = 0;
    for (int i = 0; i + 1 < args.size();) {
        const QString &opt = args.at(i);
        const QString &val = args.at(i + 1);

        if (opt == QLatin1String("--config")) {
            Config::setPath(val);
        } else if (opt == QLatin1String("--user")) {
            const QString path = configPathForUser(val);
            if (path.isEmpty()) {
                QCoreApplication app(argc, argv);
                const ApplicationTranslations translations;
                QTextStream(stdout) << Cli::tr("No such user: %1").arg(val) << "\n";
                return 2;
            }
            Config::setPath(path);
        } else if (opt == QLatin1String("--wait")) {
            waitSeconds = qBound(0, val.toInt(), 300);
        } else {
            ++i;
            continue;
        }

        args.removeAt(i);
        args.removeAt(i);
    }

    if (!args.isEmpty()) {
        if (args.first() == QLatin1String("--probe")) {
            QCoreApplication app(argc, argv);
            const ApplicationTranslations translations;
            return runProbe();
        }
        if (args.first() == QLatin1String("--set")) {
            QCoreApplication app(argc, argv);
            const ApplicationTranslations translations;
            return runSet(args.mid(1));
        }
        if (args.first() == QLatin1String("--restore")) {
            QCoreApplication app(argc, argv);
            const ApplicationTranslations translations;
            QTextStream out(stdout);

            ZoneSetting zones[RgbFusion2::kZoneCount];
            if (!Config::load(zones)) {
                out << Cli::tr("No saved configuration (%1)").arg(Config::path()) << "\n";
                return 0;
            }

            QString error;

            // With the fallback on, the vendor interface is the one channel
            // known not to work, and going through it would print a success
            // the lighting does not back up. See Config::lampFallback().
            if (Config::lampFallback()) {
                LampArray lamp;
                if (!lamp.openFirstDevice(&error)) {
                    out << Cli::tr("Failed: %1").arg(error) << "\n";
                    return 1;
                }
                if (!Config::applyViaLamp(lamp, zones, &error)) {
                    out << Cli::tr("Restore failed: %1").arg(error) << "\n";
                    return 1;
                }
                out << Cli::tr("Restored lighting from %1 (via LampArray)").arg(Config::path()) << "\n";
                return 0;
            }

            RgbFusion2 rgb;
            if (!openWithWait(&rgb, waitSeconds, &error)) {
                out << Cli::tr("Failed: %1").arg(error) << "\n";
                return 1;
            }
            if (!Config::apply(rgb, zones, &error)) {
                out << Cli::tr("Restore failed: %1").arg(error) << "\n";
                return 1;
            }
            out << Cli::tr("Restored lighting from %1").arg(Config::path()) << "\n";
            return 0;
        }
        if (args.first() == QLatin1String("--profile") && args.size() >= 2) {
            QCoreApplication app(argc, argv);
            const ApplicationTranslations translations;
            return runProfile(args.at(1), waitSeconds);
        }
        if (args.first() == QLatin1String("--list-profiles")) {
            QCoreApplication app(argc, argv);
            const ApplicationTranslations translations;
            QTextStream out(stdout);
            const QStringList names = Config::profileNames();
            const QString active = Config::activeProfile();
            if (names.isEmpty())
                out << Cli::tr("(No profiles saved in %1)").arg(Config::path()) << "\n";
            for (const QString &n : names)
                out << (n == active ? "* " : "  ") << n << "\n";
            return 0;
        }
        // Dev aid: render the window straight to a PNG. Combined with
        // `-platform offscreen` this verifies layout without a display server
        // and produces the screenshots used in the README.
        if (args.first() == QLatin1String("--screenshot") && args.size() >= 2) {
            const int page = args.size() >= 3 ? args.at(2).toInt() : 0;
            return runGui(argc, argv, args.at(1), page);
        }
        if (args.first() == QLatin1String("--version") || args.first() == QLatin1String("-v")) {
            QTextStream(stdout)
                << "GigabyteRGBController " << GRC_VERSION
                << "  (Qt " << qVersion() << ")\n";
            return 0;
        }
        if (args.first() == QLatin1String("--help") || args.first() == QLatin1String("-h")) {
            QCoreApplication app(argc, argv);
            const ApplicationTranslations translations;
            QTextStream(stdout)
                << Cli::tr("Usage: GigabyteRGBController [options]") << "\n"
                << Cli::tr("  (no arguments)           Open the graphical interface") << "\n"
                << Cli::tr("  --probe                   List interfaces and read controller information") << "\n"
                << Cli::tr("  --set <MODE> [OPTIONS]    Set lighting from the command line") << "\n"
                << Cli::tr("  --restore                 Restore the last saved lighting settings") << "\n"
                << Cli::tr("  --profile <NAME>          Apply a saved profile") << "\n"
                << Cli::tr("  --list-profiles           List saved profiles (* marks the active profile)") << "\n"
                << Cli::tr("  --screenshot <FILE> [PAGE]  Capture a PNG and exit (pages 0/1/2/3)") << "\n"
                << Cli::tr("  --version                 Show the version") << "\n"
                << Cli::tr("\nGlobal options:") << "\n"
                << Cli::tr("  --config <FILE>      Use a configuration file (default: %1)").arg(Config::path()) << "\n"
                << Cli::tr("  --user <USER>        Use another user's configuration for root restore") << "\n"
                << Cli::tr("  --wait <SECONDS>     Wait for the controller to appear (default: 0)") << "\n"
                << Cli::tr("\nModes: off static breathing flash dflash cycle") << "\n"
                << Cli::tr("Options:") << "\n"
                << Cli::tr("  --color #RRGGBB      Color (default: #FF0000)") << "\n"
                << Cli::tr("  --zone N             Zone 0–7 (default: all zones)") << "\n"
                << Cli::tr("  --brightness N       Brightness 0–100 (default: mode maximum)") << "\n"
                << Cli::tr("  --min-brightness N   Minimum fade brightness (default: 0)") << "\n"
                << Cli::tr("  --speed N            Speed 0–5 (default: 2)") << "\n";
            return 0;
        }
    }

    return runGui(argc, argv);
}
