#include "Controller.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QTextStream>
#include <QVariantMap>

namespace {

// Presentation order for the effect rail: the useful effects first, "off" last.
// The enum's own order starts with Off because that is the protocol's natural
// zero, which is not what you want at the top of a picker.
const RgbFusion2::Mode kRailOrder[] = {
    RgbFusion2::Mode::Static,      RgbFusion2::Mode::Breathing,
    RgbFusion2::Mode::Flash,       RgbFusion2::Mode::DoubleFlash,
    RgbFusion2::Mode::ColorCycle,  RgbFusion2::Mode::Off,
};

// Icon keys the QML side draws; kept here so the rail stays data-driven.
const char *iconFor(RgbFusion2::Mode m)
{
    switch (m) {
    case RgbFusion2::Mode::Static:      return "sun";
    case RgbFusion2::Mode::Breathing:   return "wave";
    case RgbFusion2::Mode::Flash:       return "spark";
    case RgbFusion2::Mode::DoubleFlash: return "spark2";
    case RgbFusion2::Mode::ColorCycle:  return "cycle";
    case RgbFusion2::Mode::Off:         return "off";
    }
    return "sun";
}

// One line of help per effect, shown under the settings panel heading.
QString hintFor(RgbFusion2::Mode m)
{
    switch (m) {
    case RgbFusion2::Mode::Static:
        return Controller::tr("Keeps the selected color steady.");
    case RgbFusion2::Mode::Breathing:
        return Controller::tr("Fades smoothly between minimum and maximum brightness.");
    case RgbFusion2::Mode::Flash:
        return Controller::tr("Flashes once per cycle.");
    case RgbFusion2::Mode::DoubleFlash:
        return Controller::tr("Flashes twice in quick succession per cycle.");
    case RgbFusion2::Mode::ColorCycle:
        return Controller::tr("The controller cycles through hues independently of the selected color.");
    case RgbFusion2::Mode::Off:
        return Controller::tr("Turns off the zone. Select an effect to resume with the saved settings.");
    }
    return QString();
}

const QColor kPresets[] = {
    QColor(255,   0,   0), QColor(255, 213,   0), QColor(  0, 255,  60),
    QColor(  0, 211, 255), QColor(  0,  80, 255), QColor(180,   0, 255),
    QColor(255, 102,   0), QColor(255, 255, 255),
};

} // namespace

Controller::Controller(Startup startup, QObject *parent)
    : QObject(parent)
    , m_customColours(Config::kCustomColourSlots)
    , m_startup(startup)
{
    // Render defaults in screenshot mode. Do not initialize the lighting
    // backend, read or write its config, start timers or subscribe to logind.
    if (m_startup == Startup::Screenshot) {
        setStatus(tr("Screenshot mode"));
        return;
    }

    connect(&m_rgb, &RgbFusion2::traffic, this, &Controller::onTraffic);
    connect(&m_lamp, &LampArray::traffic, this, &Controller::onTraffic);

    // Coalesces a slider drag into a single pair of HID transactions.
    m_flushTimer.setSingleShot(true);
    m_flushTimer.setInterval(120);
    connect(&m_flushTimer, &QTimer::timeout, this, &Controller::flush);

    if (Config::load(m_zones)) {
        log(tr("Loaded configuration %1").arg(Config::path()));
        // A full power cycle wipes the controller, and it offers no way to read
        // its current effects back - so a loaded config counts as pending until
        // it has actually been pushed, otherwise the apply button would be
        // greyed out exactly when it is needed most.
        for (const ZoneSetting &z : m_zones) {
            if (z.managed) {
                m_pending = true;
                break;
            }
        }
    }
    m_lampFallback  = Config::lampFallback();
    m_customColours = Config::loadCustomColours();
    if (m_customColours.size() != Config::kCustomColourSlots)
        m_customColours.resize(Config::kCustomColourSlots);

    m_profiles      = Config::profileNames();
    m_activeProfile = Config::activeProfile();
    m_window        = Config::loadWindow();

    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(1000);
    connect(&m_saveTimer, &QTimer::timeout, this, &Controller::saveNow);

    m_watchTimer.setInterval(3000);
    connect(&m_watchTimer, &QTimer::timeout, this, &Controller::watchdogTick);
    m_watchTimer.start();

    // Suspend can cut power to the controller, and it has no command to read
    // its effects back - so logind's resume announcement is the cue to push the
    // saved ones again. Fails quietly where there is no system bus or no
    // logind, which costs nothing but this feature.
    const bool sleepSignal = QDBusConnection::systemBus().connect(
        QStringLiteral("org.freedesktop.login1"),
        QStringLiteral("/org/freedesktop/login1"),
        QStringLiteral("org.freedesktop.login1.Manager"),
        QStringLiteral("PrepareForSleep"),
        this, SLOT(onPrepareForSleep(bool)));
    if (!sleepSignal)
        log(tr("Could not subscribe to logind sleep signals. Lighting will not be restored automatically after wake."));

    connectDevice();
    connectLampArray();
}

Controller::~Controller()
{
    if (m_saveTimer.isActive())
        saveNow();
}

QString Controller::appVersion() const
{
    return QCoreApplication::applicationVersion();
}

void Controller::scheduleSave()
{
    if (m_startup == Startup::Live)
        m_saveTimer.start();
}

void Controller::saveNow()
{
    m_saveTimer.stop();
    Config::save(m_zones);
}

// ---- device ----------------------------------------------------------------

void Controller::connectDevice()
{
    if (m_startup == Startup::Screenshot)
        return;

    m_rgb.close();
    // A rescan is the one thing that can legitimately follow a power cycle, so
    // it is also the only thing that clears the hang.
    m_wedged = false;

    QString error;
    if (!m_rgb.openFirstDevice(&error)) {
        // Kept so the device bar can say why, not just that. On a first run
        // this string is the whole answer - it carries the udev recipe - and
        // the device bar is where someone looks when the dot is red.
        m_lastOpenError = error;
        setStatus(error, true);
        emit deviceChanged();
        return;
    }
    m_lastOpenError.clear();
    if (!m_rgb.initialize(&error)) {
        setStatus(tr("Opened %1, but initialization failed: %2")
                      .arg(m_rgb.devicePath(), error), true);
        emit deviceChanged();
        return;
    }

    setStatus(tr("RGB Fusion interface ready."));
    emit deviceChanged();
}

QString Controller::deviceName() const
{
    if (!m_rgb.isOpen())
        return tr("Disconnected");
    const QString n = m_rgb.deviceInfo().productName;
    return n.isEmpty() ? tr("(Unnamed controller)") : n;
}

QString Controller::deviceDetail() const
{
    if (!m_rgb.isOpen()) {
        return m_lastOpenError.isEmpty()
                   ? tr("RGB Fusion interface not found")
                   : m_lastOpenError;
    }

    const RgbFusion2::DeviceInfo &i = m_rgb.deviceInfo();
    return tr("Firmware %1  ·  Chip 0x%2  ·  %3")
        .arg(i.firmwareVersion)
        .arg(i.chipId, 0, 16)
        .arg(m_rgb.devicePath());
}

void Controller::rescan()
{
    connectDevice();
    connectLampArray();
}

bool Controller::hasManagedZones() const
{
    for (const ZoneSetting &z : m_zones) {
        if (z.managed)
            return true;
    }
    return false;
}

void Controller::watchdogTick()
{
    // The probe drives the device zone by zone and cannot tolerate the handle
    // being pulled out from under it.
    if (m_detecting)
        return;

    if (m_rgb.isOpen()) {
        if (QFileInfo::exists(m_rgb.devicePath()))
            return;

        const QString gone = m_rgb.devicePath();
        m_rgb.close();
        emit deviceChanged();
        // Nothing of the previous state survives in the controller, so whatever
        // is on screen counts as unsent again.
        setPending(hasManagedZones());
        // A hung controller usually takes its node with it a moment later, and
        // "waiting for it to come back" is the wrong thing to leave on screen -
        // it is not coming back on its own. checkWedged() already said so.
        if (!m_wedged)
            setStatus(tr("Controller disconnected (%1 disappeared). Waiting for it to return…").arg(gone), true);
        return;
    }

    // Retried quietly: on a machine without the hardware this fires every three
    // seconds forever, and logging each attempt would bury everything else.
    QString error;
    if (!m_rgb.openFirstDevice(&error))
        return;
    if (!m_rgb.initialize(&error)) {
        m_rgb.close();
        return;
    }

    // An INIT that answers means this is a controller that has been through a
    // power cycle, not the hung one wearing the same node.
    m_wedged = false;

    emit deviceChanged();
    reapplySaved(tr("Controller reconnected"));
}

void Controller::reapplySaved(const QString &reason)
{
    if (m_lampFallback) {
        if (!m_lamp.isOpen())
            return;
    } else if (!m_rgb.isOpen() || m_wedged) {
        return;
    }

    if (!hasManagedZones()) {
        setStatus(tr("%1. No saved lighting to restore.").arg(reason));
        return;
    }

    QString error;
    const bool ok = m_lampFallback ? Config::applyViaLamp(m_lamp, m_zones, &error)
                                   : Config::apply(m_rgb, m_zones, &error);
    if (m_autoApply && ok) {
        setPending(false);
        setStatus(tr("%1. Lighting restored.").arg(reason));
        return;
    }

    // With auto-apply off, pushing effects the user did not ask for would be
    // the wrong call - the button lighting up is the whole signal.
    setPending(true);
    setStatus(m_autoApply
                  ? tr("%1. Could not restore lighting: %2").arg(reason, error)
                  : tr("%1. Select Apply to restore lighting.").arg(reason),
              m_autoApply);
}

void Controller::onPrepareForSleep(bool sleeping)
{
    if (sleeping) {
        log(tr("The system is about to sleep."));
        return;
    }

    // The node can take a moment to come back, and if it went away entirely the
    // watchdog owns the reconnect. This timer covers the other case: the node
    // survived, but the controller lost its state to the power cut.
    QTimer::singleShot(2000, this, [this]() {
        reapplySaved(tr("System resumed from sleep"));
    });
}

bool Controller::checkWedged()
{
    if (!m_wedged && !RgbFusion2::isFirmwareHang(m_rgb.lastErrno()))
        return false;

    // Restated on every refused write, not just the first: whoever pressed the
    // button wants to know why nothing happened, and the status line by then
    // may be showing something else entirely.
    m_wedged = true;
    m_flushTimer.stop();
    setPending(hasManagedZones());
    setStatus(tr("The controller firmware stopped responding. Shut down and disconnect power for about 10 seconds, then start the computer again. The chip receives standby power (+5VSB) through a reboot."),
              true);
    return true;
}

void Controller::handleIoFailure(const QString &message)
{
    setStatus(message, true);

    // Distinguished from the two cases below because nothing here can fix it:
    // the controller has stopped answering and will keep doing so until the
    // board loses power, so the only useful move is to stop writing and say so.
    if (checkWedged())
        return;

    // A write can fail for a passing reason; only a node that is no longer
    // there means the handle is dead. Dropping it hands the retry to the
    // watchdog instead of leaving every later write to fail the same way.
    if (m_rgb.isOpen() && !QFileInfo::exists(m_rgb.devicePath())) {
        m_rgb.close();
        emit deviceChanged();
        setPending(hasManagedZones());
    }
}

// ---- zones -----------------------------------------------------------------

QVariantList Controller::zones() const
{
    QVariantList out;
    for (int i = 0; i < RgbFusion2::kZoneCount; ++i) {
        const ZoneSetting &z = m_zones[i];
        QVariantMap m;
        m[QStringLiteral("index")]     = i;
        m[QStringLiteral("name")]      = z.name;
        m[QStringLiteral("label")]     = z.name.isEmpty()
                                             ? tr("Zone %1").arg(i + 1)
                                             : z.name;
        m[QStringLiteral("colour")]    = z.colour;
        m[QStringLiteral("lit")]       = z.mode != RgbFusion2::Mode::Off;
        m[QStringLiteral("connected")] = z.connected;
        m[QStringLiteral("probed")]    = z.probed;
        m[QStringLiteral("managed")]   = z.managed;
        m[QStringLiteral("modeName")]  = RgbFusion2::modeName(z.mode);
        m[QStringLiteral("command")]   = QStringLiteral("0x%1")
                                             .arg(0x20 + i, 2, 16, QLatin1Char('0'));
        out << m;
    }
    return out;
}

int Controller::selectedZone() const
{
    // Exactly one, or nothing: callers that ask this question - renaming, for
    // one - have no sensible answer for a multi-zone selection.
    int found = -1;
    for (int i = 0; i < RgbFusion2::kZoneCount; ++i) {
        if (!isSelected(i))
            continue;
        if (found >= 0)
            return -1;
        found = i;
    }
    return found;
}

void Controller::setSelection(quint8 mask)
{
    if (mask == 0 || mask == m_selection)
        return;
    m_selection = mask;
    emit selectedZoneChanged();
    emit settingsChanged();
}

void Controller::setSelectedZone(int zone)
{
    if (zone < 0)
        selectAllZones();
    else
        selectOnlyZone(zone);
}

void Controller::selectAllZones()
{
    setSelection(0xFF);
}

void Controller::selectOnlyZone(int zone)
{
    if (zone < 0 || zone >= RgbFusion2::kZoneCount)
        return;
    setSelection(static_cast<quint8>(1u << zone));
}

void Controller::toggleZone(int zone)
{
    if (zone < 0 || zone >= RgbFusion2::kZoneCount)
        return;

    const quint8 bit = static_cast<quint8>(1u << zone);
    // Turning off the last selected zone would leave the editor pointing at
    // nothing; treat it as a no-op rather than as an empty selection.
    if (m_selection == bit)
        return;

    setSelection(static_cast<quint8>(m_selection ^ bit));
}

QString Controller::selectionLabel() const
{
    if (m_selection == 0xFF)
        return tr("All zones");

    const int one = selectedZone();
    if (one >= 0) {
        const QString &n = m_zones[one].name;
        return n.isEmpty() ? tr("Zone %1").arg(one + 1) : n;
    }

    int count = 0;
    for (int i = 0; i < RgbFusion2::kZoneCount; ++i)
        count += isSelected(i) ? 1 : 0;
    return tr("%n zone(s)", nullptr, count);
}

int Controller::representativeZone() const
{
    // A lit zone says more about what the controls should show than an empty
    // one does, so a connected zone wins over a merely selected one.
    int first = -1;
    for (int i = 0; i < RgbFusion2::kZoneCount; ++i) {
        if (!isSelected(i))
            continue;
        if (first < 0)
            first = i;
        if (m_zones[i].connected)
            return i;
    }
    return first < 0 ? 0 : first;
}

template <typename F>
void Controller::forSelectedZones(F fn)
{
    for (int i = 0; i < RgbFusion2::kZoneCount; ++i) {
        if (isSelected(i))
            fn(m_zones[i]);
    }
}

void Controller::renameZone(int zone, const QString &name)
{
    if (zone < 0 || zone >= RgbFusion2::kZoneCount)
        return;
    m_zones[zone].name = name.trimmed();
    scheduleSave();
    emit zonesChanged();
    emit selectedZoneChanged();
    setStatus(m_zones[zone].name.isEmpty()
                  ? tr("Zone %1 was reset to its default name.").arg(zone + 1)
                  : tr("Zone %1 was renamed to “%2”.")
                        .arg(zone + 1).arg(m_zones[zone].name));
}

void Controller::setZoneConnected(int zone, bool connected)
{
    if (zone < 0 || zone >= RgbFusion2::kZoneCount)
        return;
    m_zones[zone].connected = connected;
    m_zones[zone].probed    = true;
    scheduleSave();
    emit zonesChanged();
}

// ---- effect catalogue ------------------------------------------------------

QVariantList Controller::effects() const
{
    QVariantList out;
    for (RgbFusion2::Mode m : kRailOrder) {
        QVariantMap e;
        e[QStringLiteral("mode")]       = static_cast<int>(m);
        e[QStringLiteral("name")]       = RgbFusion2::modeName(m);
        e[QStringLiteral("icon")]       = QString::fromLatin1(iconFor(m));
        e[QStringLiteral("hint")]       = hintFor(m);
        e[QStringLiteral("usesColour")] = RgbFusion2::modeUsesColor(m);
        e[QStringLiteral("usesSpeed")]  = RgbFusion2::modeUsesSpeed(m);
        e[QStringLiteral("maxBright")]  = RgbFusion2::maxBrightness(m);
        out << e;
    }
    return out;
}

// ---- current settings ------------------------------------------------------

int    Controller::mode() const { return static_cast<int>(m_zones[representativeZone()].mode); }
QColor Controller::colour() const { return m_zones[representativeZone()].colour; }
int    Controller::brightness() const { return m_zones[representativeZone()].brightness; }
int    Controller::minBrightness() const { return m_zones[representativeZone()].minBrightness; }
int    Controller::speed() const { return static_cast<int>(m_zones[representativeZone()].speed); }

bool Controller::usesColour() const
{
    return RgbFusion2::modeUsesColor(m_zones[representativeZone()].mode);
}

bool Controller::usesSpeed() const
{
    return RgbFusion2::modeUsesSpeed(m_zones[representativeZone()].mode);
}

int Controller::brightnessCap() const
{
    const int cap = RgbFusion2::maxBrightness(m_zones[representativeZone()].mode);
    return cap > 0 ? cap : 100;
}

QString Controller::speedName() const
{
    return RgbFusion2::speedName(m_zones[representativeZone()].speed);
}

void Controller::setMode(int mode)
{
    if (mode < 0 || mode > static_cast<int>(RgbFusion2::Mode::ColorCycle))
        return;
    const auto m = static_cast<RgbFusion2::Mode>(mode);
    if (m == m_zones[representativeZone()].mode)
        return;

    // ZoneSetting::setMode carries the brightness ceiling with the switch.
    forSelectedZones([&](ZoneSetting &z) { z.setMode(m); });

    emit settingsChanged();
    emit zonesChanged();
    scheduleFlush();
}

void Controller::setColour(const QColor &c)
{
    if (!c.isValid() || c == m_zones[representativeZone()].colour)
        return;
    forSelectedZones([&](ZoneSetting &z) { z.colour = c; z.managed = true; });
    emit settingsChanged();
    emit zonesChanged();
    scheduleFlush();
}

void Controller::setBrightness(int v)
{
    const int clamped = qBound(0, v, brightnessCap());
    if (clamped == m_zones[representativeZone()].brightness)
        return;
    forSelectedZones([&](ZoneSetting &z) {
        // Selected zones may use different effects. Off keeps the stored level
        // for when lighting is enabled again.
        const int cap = RgbFusion2::maxBrightness(z.mode);
        z.brightness = cap > 0 ? qMin(clamped, cap) : clamped;
        z.managed = true;
        if (z.minBrightness > z.brightness)
            z.minBrightness = z.brightness;
    });
    emit settingsChanged();
    scheduleFlush();
}

void Controller::setMinBrightness(int v)
{
    const int clamped = qBound(0, v, brightness());
    if (clamped == m_zones[representativeZone()].minBrightness)
        return;
    forSelectedZones([&](ZoneSetting &z) { z.minBrightness = clamped; z.managed = true; });
    emit settingsChanged();
    scheduleFlush();
}

void Controller::setSpeed(int v)
{
    const int clamped = qBound(0, v, 5);
    if (clamped == static_cast<int>(m_zones[representativeZone()].speed))
        return;
    const auto s = static_cast<RgbFusion2::Speed>(clamped);
    forSelectedZones([&](ZoneSetting &z) { z.speed = s; z.managed = true; });
    emit settingsChanged();
    scheduleFlush();
}

void Controller::setAutoApply(bool on)
{
    if (on == m_autoApply)
        return;
    m_autoApply = on;
    emit autoApplyChanged();
}

// ---- applying --------------------------------------------------------------

void Controller::setPending(bool on)
{
    if (on == m_pending)
        return;
    m_pending = on;
    emit pendingChanged();
}

void Controller::scheduleFlush()
{
    setPending(true);
    const bool live = m_lampFallback ? m_lamp.isOpen() : (m_rgb.isOpen() && !m_wedged);
    if (m_autoApply && live && !m_detecting)
        m_flushTimer.start();
}

bool Controller::pushCurrent(QString *error)
{
    if (m_lampFallback)
        return Config::applyViaLamp(m_lamp, m_zones, error);

    for (int i = 0; i < RgbFusion2::kZoneCount; ++i) {
        if (!isSelected(i))
            continue;
        const ZoneSetting &z = m_zones[i];
        if (!m_rgb.setZone(i, z.mode, z.colour, z.brightness, z.speed,
                           z.minBrightness, error)) {
            if (error)
                *error = tr("Could not set zone %1: %2").arg(i + 1).arg(*error);
            return false;
        }
    }
    if (!m_rgb.apply(error)) {
        if (error)
            *error = tr("Could not commit changes: %1").arg(*error);
        return false;
    }
    return true;
}

void Controller::setLampFallback(bool on)
{
    if (on == m_lampFallback)
        return;
    m_lampFallback = on;
    Config::setLampFallback(on);
    emit lampFallbackChanged();

    if (on && !m_lamp.isOpen())
        connectLampArray();

    if (!on) {
        // Leaving the fallback hands the LEDs back to the board's own effect
        // engine. That only does anything once the Fusion path is alive again,
        // but doing it here means one power cycle is all it takes.
        QString error;
        if (m_lamp.isOpen())
            m_lamp.setAutonomousMode(true, &error);
        setStatus(tr("Switched back to hardware effects."));
        setPending(hasManagedZones());
        return;
    }

    QString error;
    if (!pushCurrent(&error)) {
        setStatus(tr("Switched to LampArray, but the update failed: %1").arg(error), true);
        setPending(true);
        return;
    }
    setPending(false);
    setStatus(tr("Switched to LampArray. All eight zones share one color and animated effects are unavailable."));
}

void Controller::flush()
{
    if (m_detecting || m_wedged)
        return;
    if (m_lampFallback ? !m_lamp.isOpen() : !m_rgb.isOpen())
        return;

    QString error;
    if (!pushCurrent(&error)) {
        handleIoFailure(error);
        return;
    }
    scheduleSave();
    setPending(false);
}

void Controller::apply()
{
    if (m_lampFallback ? !m_lamp.isOpen() : !m_rgb.isOpen()) {
        setStatus(tr("The device is disconnected."), true);
        return;
    }
    if (!m_lampFallback && checkWedged())
        return;

    m_flushTimer.stop();

    QString error;
    if (!pushCurrent(&error)) {
        handleIoFailure(error);
        return;
    }

    int sent = 0;
    for (int i = 0; i < RgbFusion2::kZoneCount; ++i) {
        if (isSelected(i))
            ++sent;
    }

    scheduleSave();
    setPending(false);
    emit zonesChanged();
    setStatus(m_lampFallback
                  ? tr("Applied via LampArray and saved the configuration.")
                  : tr("Zones updated: %1. Configuration saved.").arg(sent));
}

void Controller::allOff()
{
    if (m_lampFallback ? !m_lamp.isOpen() : !m_rgb.isOpen()) {
        setStatus(tr("The device is disconnected."), true);
        return;
    }
    if (!m_lampFallback && checkWedged())
        return;

    m_flushTimer.stop();

    QString error;
    for (int i = 0; i < RgbFusion2::kZoneCount; ++i) {
        // Keeps the stored brightness intact - "off" has a ceiling of 0, and
        // setMode leaves the field alone in that case, which is what makes
        // picking an effect again restore the previous look.
        m_zones[i].setMode(RgbFusion2::Mode::Off);
    }

    if (m_lampFallback) {
        if (!Config::applyViaLamp(m_lamp, m_zones, &error)) {
            handleIoFailure(tr("Could not turn off lighting: %1").arg(error));
            return;
        }
    } else {
        for (int i = 0; i < RgbFusion2::kZoneCount; ++i) {
            if (!m_rgb.setZone(i, RgbFusion2::Mode::Off, QColor(), 0,
                               RgbFusion2::Speed::Normal, 0, &error)) {
                handleIoFailure(tr("Could not turn off zone %1: %2").arg(i + 1).arg(error));
                return;
            }
        }
        if (!m_rgb.apply(&error)) {
            handleIoFailure(tr("Could not commit changes: %1").arg(error));
            return;
        }
    }

    scheduleSave();
    setPending(false);
    emit zonesChanged();
    emit settingsChanged();
    setStatus(tr("All zones are off."));
}

// ---- profiles --------------------------------------------------------------

void Controller::selectProfile(const QString &name)
{
    if (!Config::loadProfile(name, m_zones)) {
        setStatus(tr("Profile “%1” does not exist.").arg(name), true);
        return;
    }

    m_activeProfile = name;
    Config::setActiveProfile(name);
    scheduleSave();

    emit profilesChanged();
    emit zonesChanged();
    emit settingsChanged();

    // Same route as any other edit: auto-apply pushes it, otherwise the apply
    // button lights up and waits.
    setPending(true);
    if (m_autoApply && m_rgb.isOpen() && !m_detecting)
        m_flushTimer.start();

    setStatus(tr("Switched to profile “%1”.").arg(name));
}

void Controller::saveProfileAs(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        setStatus(tr("Enter a profile name."), true);
        return;
    }

    const bool existed = m_profiles.contains(trimmed);
    Config::saveProfile(trimmed, m_zones);
    Config::setActiveProfile(trimmed);

    m_activeProfile = trimmed;
    m_profiles      = Config::profileNames();
    emit profilesChanged();

    setStatus(existed ? tr("Profile “%1” was overwritten.").arg(trimmed)
                      : tr("Saved a new profile named “%1”.").arg(trimmed));
}

void Controller::updateActiveProfile()
{
    if (m_activeProfile.isEmpty()) {
        setStatus(tr("No profile is selected. Use Save As to create one."), true);
        return;
    }
    Config::saveProfile(m_activeProfile, m_zones);
    setStatus(tr("Profile “%1” was updated with the current settings.").arg(m_activeProfile));
}

void Controller::deleteProfile(const QString &name)
{
    Config::removeProfile(name);

    // Deleting the active profile leaves the live zones exactly as they are -
    // only the name they were saved under goes away.
    if (m_activeProfile == name)
        m_activeProfile.clear();

    m_profiles = Config::profileNames();
    emit profilesChanged();
    setStatus(tr("Profile “%1” was deleted.").arg(name));
}

// ---- custom swatches -------------------------------------------------------

QVariantList Controller::customColours() const
{
    QVariantList out;
    for (const QColor &c : m_customColours)
        out << (c.isValid() ? QVariant(c) : QVariant());
    return out;
}

QVariantList Controller::presetColours() const
{
    QVariantList out;
    for (const QColor &c : kPresets)
        out << c;
    return out;
}

void Controller::saveCustomColour(int slot, const QColor &c)
{
    if (slot < 0 || slot >= m_customColours.size() || !c.isValid())
        return;
    m_customColours[slot] = c;
    Config::saveCustomColours(m_customColours);
    emit customColoursChanged();
}

void Controller::clearCustomColour(int slot)
{
    if (slot < 0 || slot >= m_customColours.size())
        return;
    m_customColours[slot] = QColor();
    Config::saveCustomColours(m_customColours);
    emit customColoursChanged();
}

// ---- zone detection wizard -------------------------------------------------

bool Controller::lightOnlyZone(int zone, QString *error)
{
    for (int j = 0; j < RgbFusion2::kZoneCount; ++j) {
        const bool on = (j == zone);
        if (!m_rgb.setZone(j, on ? RgbFusion2::Mode::Static : RgbFusion2::Mode::Off,
                           Qt::white, on ? 90 : 0,
                           RgbFusion2::Speed::Normal, 0, error))
            return false;
    }
    return m_rgb.apply(error);
}

void Controller::beginDetection()
{
    if (!m_rgb.isOpen()) {
        setStatus(tr("The device is disconnected."), true);
        return;
    }

    m_flushTimer.stop();
    m_detecting  = true;
    m_detectZone = 0;

    QString error;
    if (!lightOnlyZone(0, &error)) {
        m_detecting = false;
        setStatus(tr("Detection stopped: %1").arg(error), true);
    }
    emit detectionChanged();
}

void Controller::answerDetection(bool hasLeds)
{
    if (!m_detecting)
        return;

    m_zones[m_detectZone].connected = hasLeds;
    m_zones[m_detectZone].probed    = true;
    emit zonesChanged();

    if (++m_detectZone >= RgbFusion2::kZoneCount) {
        finishDetection();
        return;
    }

    QString error;
    if (!lightOnlyZone(m_detectZone, &error)) {
        setStatus(tr("Detection stopped: %1").arg(error), true);
        finishDetection();
        return;
    }
    emit detectionChanged();
}

void Controller::cancelDetection()
{
    if (m_detecting)
        finishDetection();
}

void Controller::finishDetection()
{
    m_detecting = false;
    scheduleSave();

    // Put the user's own settings back - the probe overwrote every zone.
    QString error;
    if (Config::apply(m_rgb, m_zones, &error))
        setPending(false);
    else
        log(tr("Detection ended, but lighting could not be restored: %1").arg(error));

    QStringList names;
    for (int i = 0; i < RgbFusion2::kZoneCount; ++i) {
        if (m_zones[i].connected)
            names << QString::number(i + 1);
    }

    emit detectionChanged();
    emit zonesChanged();
    emit settingsChanged();
    setStatus(names.isEmpty()
                  ? tr("Detection complete. No lit zones were found.")
                  : tr("Detection complete. Lit zones (%1): %2.")
                        .arg(names.size()).arg(names.join(tr(", "))));
}

// ---- LampArray -------------------------------------------------------------

void Controller::connectLampArray()
{
    if (m_startup == Startup::Screenshot)
        return;

    m_lamp.close();

    QString error;
    if (!m_lamp.openFirstDevice(&error)) {
        m_lampInfo = tr("Disconnected: %1").arg(error);
        emit lampChanged();
        return;
    }
    m_lampInfo = tr("Opened %1. Select Read Attributes to list the lamps.")
                     .arg(m_lamp.devicePath());
    emit lampChanged();
}

void Controller::lampRescan()
{
    if (!m_lamp.isOpen())
        connectLampArray();
    if (!m_lamp.isOpen())
        return;

    QString error;
    if (!m_lamp.queryAttributes(&error)) {
        setStatus(tr("Could not read LampArray attributes: %1").arg(error), true);
        return;
    }

    const LampArray::Attributes &a = m_lamp.attributes();
    m_lampInfo = tr("%1  ·  Lamps: %2  ·  Bounds: %3×%4×%5 µm  ·  Kind: %6  ·  Min. update interval: %7 µs")
                     .arg(m_lamp.devicePath())
                     .arg(a.lampCount)
                     .arg(a.boundingBoxWidthUm)
                     .arg(a.boundingBoxHeightUm)
                     .arg(a.boundingBoxDepthUm)
                     .arg(LampArray::kindName(a.kind))
                     .arg(a.minUpdateIntervalUs);

    emit lampChanged();
    setStatus(tr("Lamps enumerated: %1.").arg(m_lamp.lamps().size()));
}

QVariantList Controller::lamps() const
{
    QVariantList out;
    for (const LampArray::LampInfo &l : m_lamp.lamps()) {
        QVariantMap m;
        m[QStringLiteral("id")]           = l.id;
        m[QStringLiteral("x")]            = l.positionXUm;
        m[QStringLiteral("y")]            = l.positionYUm;
        m[QStringLiteral("z")]            = l.positionZUm;
        m[QStringLiteral("purposes")]     = LampArray::purposeNames(l.purposes);
        m[QStringLiteral("programmable")] = l.isProgrammable;
        out << m;
    }
    return out;
}

void Controller::setLampColour(const QColor &c)
{
    if (!c.isValid() || c == m_lampColour)
        return;
    m_lampColour = c;
    emit lampColourChanged();
}

void Controller::setAutonomousMode(bool on)
{
    if (!m_lamp.isOpen())
        return;

    QString error;
    if (!m_lamp.setAutonomousMode(on, &error)) {
        setStatus(tr("Could not change autonomous mode: %1").arg(error), true);
        emit lampChanged();   // let the switch snap back
        return;
    }
    m_autonomous = on;
    emit lampChanged();
    setStatus(on ? tr("The board controls lighting (autonomous mode on).")
                 : tr("The host controls lighting (autonomous mode off)."));
}

void Controller::lampApplyAll()
{
    if (m_lamp.attributes().lampCount == 0) {
        setStatus(tr("Select Read Attributes first."), true);
        return;
    }

    // Host updates only take effect with autonomous mode off.
    if (m_autonomous)
        setAutonomousMode(false);

    QString error;
    if (!m_lamp.setAll(m_lampColour, 255, &error)) {
        setStatus(tr("Could not apply the setting: %1").arg(error), true);
        return;
    }
    setStatus(tr("Lamps set to %2: %1.")
                  .arg(m_lamp.attributes().lampCount)
                  .arg(m_lampColour.name().toUpper()));
}

// ---- window geometry -------------------------------------------------------

void Controller::saveWindow(const QRect &geometry, bool maximized)
{
    if (m_startup == Startup::Screenshot)
        return;
    m_window.geometry  = geometry;
    m_window.maximized = maximized;
    Config::saveWindow(m_window);
}

// ---- status and log --------------------------------------------------------

void Controller::onTraffic(bool outgoing, const QString &label, const QByteArray &data)
{
    QString text = QStringLiteral("%1 %2")
                       .arg(outgoing ? tr("→ Sent") : tr("← Received"),
                            label);
    if (!data.isEmpty()) {
        // These reports are 64 bytes and mostly zero padding; showing all of it
        // buries the handful of bytes that carry meaning.
        int used = data.size();
        while (used > 0 && data.at(used - 1) == char(0))
            --used;

        text += tr("  (bytes: %1)\n%2")
                    .arg(data.size())
                    .arg(RgbFusion2::hexDump(data.left(used)));
        if (used < data.size())
            text += tr("\n… Remaining bytes are zero (%1)").arg(data.size() - used);
    }
    log(text);
}

void Controller::setStatus(const QString &text, bool isError)
{
    m_status        = text;
    m_statusIsError = isError;
    emit statusChanged();
    if (!text.isEmpty())
        log(text, isError);
}

void Controller::log(const QString &text, bool isError)
{
    const QString ts =
        QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));

    QVariantMap entry;
    entry[QStringLiteral("timestamp")] = ts;
    entry[QStringLiteral("body")]      = text;
    entry[QStringLiteral("isError")]   = isError;
    m_logBacklog.append(entry);

    // The traffic is verbose; keeping a whole session would grow without bound
    // for no benefit.
    while (m_logBacklog.size() > 800)
        m_logBacklog.removeFirst();

    emit logLine(ts, text, isError);
}

bool Controller::logLineMatches(const QString &text, bool isError,
                                bool errorsOnly, const QString &needle) const
{
    if (errorsOnly && !isError)
        return false;
    return needle.isEmpty()
           || text.contains(needle, Qt::CaseInsensitive);
}

QVariantList Controller::filteredLog(bool errorsOnly, const QString &needle) const
{
    if (!errorsOnly && needle.isEmpty())
        return m_logBacklog;

    QVariantList out;
    for (const QVariant &v : m_logBacklog) {
        const QVariantMap m = v.toMap();
        if (logLineMatches(m[QStringLiteral("body")].toString(),
                           m[QStringLiteral("isError")].toBool(),
                           errorsOnly, needle))
            out << v;
    }
    return out;
}

// Flattens the filtered view the way it reads on screen, timestamps included -
// what gets pasted into a bug report should be what was being looked at.
static QString flattenLog(const QVariantList &lines)
{
    QStringList out;
    out.reserve(lines.size());
    for (const QVariant &v : lines) {
        const QVariantMap m = v.toMap();
        out << QStringLiteral("[%1] %2")
                   .arg(m[QStringLiteral("timestamp")].toString(),
                        m[QStringLiteral("body")].toString());
    }
    return out.join(QLatin1Char('\n'));
}

void Controller::copyLogToClipboard(bool errorsOnly, const QString &needle)
{
    const QVariantList lines = filteredLog(errorsOnly, needle);
    QGuiApplication::clipboard()->setText(flattenLog(lines));
    setStatus(tr("Log lines copied to the clipboard: %1.").arg(lines.size()));
}

void Controller::exportLog(const QUrl &file, bool errorsOnly, const QString &needle)
{
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        setStatus(tr("Export failed: %1").arg(f.errorString()), true);
        return;
    }

    const QVariantList lines = filteredLog(errorsOnly, needle);
    QTextStream(&f) << flattenLog(lines) << "\n";
    setStatus(tr("Exported log lines to %2: %1").arg(lines.size()).arg(path));
}

void Controller::clearLog()
{
    m_logBacklog.clear();
    // The QML model is cleared alongside this; logging the fact gives the
    // emptied view a visible starting point.
    log(tr("The log was cleared."));
}
