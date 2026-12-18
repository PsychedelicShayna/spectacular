/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

// Starts the real spectacular binary on an image, the way `spectacular --edit-existing` does,
// and fails if it cannot open the image in the editor, prints a QML warning or error, or does not
// exit cleanly. Built twice from this file:
//  - the test, which launches the binary with QT_QPA_PLATFORM=offscreen and reads its output;
//  - with STARTUP_SMOKE_PLUGIN, a Qt generic plugin that the test loads into the binary. It waits
//    until the editor shows the image, then closes the window as a user would.

#include <QRgb>

// The fixture is filled with this colour, so the probe can find it in the rendered window.
static constexpr QRgb fixtureColour = 0xff2a6f97;

#ifdef STARTUP_SMOKE_PLUGIN

#include <QElapsedTimer>
#include <QImage>
#include <QFileInfo>
#include <QGenericPlugin>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickView>
#include <QTimer>
#include <QUrl>

#include <cstdio>
#include <cstdlib>

using namespace Qt::StringLiterals;

class StartupProbe : public QObject
{
    Q_OBJECT
public:
    explicit StartupProbe(const QString &fixture)
        : m_fixture(QFileInfo(fixture).canonicalFilePath())
    {
        // Plugins load while QGuiApplication is still being constructed; start once the event loop runs.
        QMetaObject::invokeMethod(this, &StartupProbe::start, Qt::QueuedConnection);
    }

private:
    void start()
    {
        m_clock.start();
        connect(&m_poll, &QTimer::timeout, this, &StartupProbe::poll);
        m_poll.start(100);
    }

    // The editor's active tab must be the session opened from the fixture.
    bool showsFixture(QQuickView *view) const
    {
        if (m_fixture.isEmpty()) {
            return false;
        }
        auto core = view->engine()->singletonInstance<QObject *>("io.github.psychedelicshayna.spectacular", "SpectacleCore");
        auto session = core ? core->property("currentSession").value<QObject *>() : nullptr;
        return session && QFileInfo(session->property("sourceUrl").toUrl().toLocalFile()).canonicalFilePath() == m_fixture;
    }

    QQuickView *readyViewer() const
    {
        const auto windows = QGuiApplication::topLevelWindows();
        for (auto window : windows) {
            auto view = qobject_cast<QQuickView *>(window);
            if (!view || !view->isExposed() || view->status() != QQuickView::Ready) {
                continue;
            }
            auto root = view->rootObject();
            if (root && root->property("editorActive").toBool() && showsFixture(view)) {
                return view;
            }
        }
        return nullptr;
    }

    // Pixels of the rendered window that show the fixture's colour. The fixture fills well over
    // this many pixels at any zoom the editor opens with; chrome never uses its colour.
    static bool rendersFixture(QQuickView *view)
    {
        const QImage frame = view->grabWindow().convertToFormat(QImage::Format_ARGB32);
        const auto near = [](int a, int b) {
            return std::abs(a - b) <= 6;
        };
        qsizetype matches = 0;
        for (int y = 0; y < frame.height(); ++y) {
            const auto line = reinterpret_cast<const QRgb *>(frame.constScanLine(y));
            for (int x = 0; x < frame.width(); ++x) {
                if (near(qRed(line[x]), qRed(fixtureColour)) && near(qGreen(line[x]), qGreen(fixtureColour))
                    && near(qBlue(line[x]), qBlue(fixtureColour))) {
                    ++matches;
                }
            }
        }
        return matches >= 5000;
    }

    void poll()
    {
        if (m_clock.elapsed() > 45000) {
            m_poll.stop();
            std::fprintf(stderr, "STARTUP_SMOKE_TIMEOUT: no exposed editor showed the fixture\n");
            QCoreApplication::exit(3);
            return;
        }
        // grabWindow() renders a frame of the editor as it is now.
        auto view = readyViewer();
        if (!view || !rendersFixture(view)) {
            return;
        }
        m_poll.stop();
        std::fprintf(stderr, "STARTUP_SMOKE_READY\n");
        std::fflush(stderr);
        // One more event-loop turn first, so work the first frames deferred (Qt.callLater and
        // the like) runs before the window closes and its warnings reach the log.
        QTimer::singleShot(0, view, &QWindow::close);
    }

    const QString m_fixture;
    QElapsedTimer m_clock;
    QTimer m_poll;
};

class StartupSmokePlugin : public QGenericPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID QGenericPluginFactoryInterface_iid FILE "StartupSmokePlugin.json")
public:
    QObject *create(const QString &name, const QString &) override
    {
        if (name.compare(u"startupsmoke"_s, Qt::CaseInsensitive) != 0) {
            return nullptr;
        }
        return new StartupProbe(qEnvironmentVariable("STARTUP_SMOKE_FIXTURE"));
    }
};

#else

#include <QColor>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>

#include <csignal>
#include <unistd.h>

using namespace Qt::StringLiterals;

// The lines of the app's output that are QML warnings or errors. Messages carry the pattern
// `type|category|message` set below. A warning, critical or fatal message counts when its
// category is a QML or Qt Quick one, when it has no category at all (where the QML engine and
// Qt Quick report most problems, located or not, e.g. "There are still N items in the process
// of being created at engine destruction."), when it names a QML engine or Qt Quick class in
// any category, or when any line names a .qml/.js/.mjs location, which also catches the
// continuation lines of multi-line messages. Uncategorized notices that are not about QML are
// listed by exact text; anything else uncategorized fails the test. Debug and info output
// (console.log and the like) is never a diagnostic.
static QStringList qmlDiagnostics(const QString &output)
{
    static const QRegularExpression quiet(u"^(debug|info)\\|"_s);
    static const QRegularExpression qmlCategory(u"^(warning|critical|fatal)\\|(qml|js|qt\\.qml[^|]*|qt\\.quick[^|]*|default)\\|"_s);
    static const QRegularExpression engineClass(u"^(warning|critical|fatal)\\|[^|]*\\|.*\\b(QQml\\w*|QQuick\\w*|QML)\\b"_s);
    static const QRegularExpression location(u"\\.(qml|m?js):\\d+"_s);
    // Seen on every run of the offscreen platform without a desktop menu, and on the private
    // bus of a host without kglobalaccel; none of them involves QML. The menu notice lists the
    // host's XDG config directories, so only that list may vary.
    static const QStringList platformNotices = {
        u"warning|default|This plugin does not support propagateSizeHints()"_s,
        u"critical|default|Couldn't start kglobalaccel from org.kde.kglobalaccel.service: "
        u"QDBusError(\"org.freedesktop.DBus.Error.ServiceUnknown\", \"The name org.kde.kglobalaccel was not provided by any .service files\")"_s,
    };
    static const QRegularExpression menuNotice(u"^critical\\|default\\|\"applications\\.menu\"  not found in  QList\\((\"[^\"]*\"(, \"[^\"]*\")*)?\\)$"_s);
    QStringList diagnostics;
    const auto lines = output.split(u'\n');
    for (const auto &line : lines) {
        if (quiet.match(line).hasMatch() || platformNotices.contains(line) || menuNotice.match(line).hasMatch()) {
            continue;
        }
        if (qmlCategory.match(line).hasMatch() || engineClass.match(line).hasMatch() || location.match(line).hasMatch()) {
            diagnostics.append(line);
        }
    }
    return diagnostics;
}

class StartupSmokeTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void recognisesQmlDiagnostics_data();
    void recognisesQmlDiagnostics();
    void editsAnExistingImage();
};

void StartupSmokeTest::recognisesQmlDiagnostics_data()
{
    QTest::addColumn<QString>("line");
    QTest::addColumn<bool>("diagnostic");
    QTest::newRow("engine teardown, no location")
        << u"warning|default|There are still \"1\" items in the process of being created at engine destruction."_s << true;
    QTest::newRow("engine class, no location")
        << u"warning|default|QQmlVMEMetaObject: Internal error - attempted to evaluate a function in an invalid context"_s << true;
    QTest::newRow("engine class, other category") << u"warning|kf.kirigami|QQuickItem: cannot reparent to a window"_s << true;
    QTest::newRow("located TypeError")
        << u"warning|default|qrc:/qt/qml/x/ScreenshotView.qml:138: TypeError: Property 'showCentre' is not a function"_s << true;
    QTest::newRow("continuation line") << u"qrc:/qt-project.org/imports/QtQuick/Controls/Fusion/Dialog.qml:14:5"_s << true;
    QTest::newRow("qml category") << u"warning|qml|Binding loop detected"_s << true;
    QTest::newRow("property cache") << u"warning|qt.qml.propertyCache.append|Member focusPolicy overrides a member"_s << true;
    QTest::newRow("qt quick category") << u"warning|qt.quick.dirty|unexpected state"_s << true;
    QTest::newRow("js location") << u"warning|default|qrc:/x/utils.mjs:3: ReferenceError: y is not defined"_s << true;
    QTest::newRow("critical") << u"critical|qml|module \"org.kollage\" is not installed"_s << true;
    QTest::newRow("console.log") << u"debug|qml|qrc:/x/A.qml:5: hello"_s << false;
    QTest::newRow("info") << u"info|default|started"_s << false;
    QTest::newRow("other category") << u"warning|kf.globalaccel|could not register"_s << false;
    QTest::newRow("platform notice") << u"warning|default|This plugin does not support propagateSizeHints()"_s << false;
    QTest::newRow("menu notice") << u"critical|default|\"applications.menu\"  not found in  QList(\"/etc/xdg/menus\")"_s << false;
    QTest::newRow("menu notice, no config dirs") << u"critical|default|\"applications.menu\"  not found in  QList()"_s << false;
    QTest::newRow("menu notice, two config dirs")
        << u"critical|default|\"applications.menu\"  not found in  QList(\"/a/menus\", \"/etc/xdg/menus\")"_s << false;
    QTest::newRow("menu notice with more text") << u"critical|default|\"applications.menu\"  not found in  QList() at qrc:/A.qml"_s << true;
    QTest::newRow("no kglobalaccel on the private bus")
        << u"critical|default|Couldn't start kglobalaccel from org.kde.kglobalaccel.service: "
           u"QDBusError(\"org.freedesktop.DBus.Error.ServiceUnknown\", \"The name org.kde.kglobalaccel was not provided by any .service files\")"_s
        << false;
    QTest::newRow("kglobalaccel failing otherwise")
        << u"critical|default|Couldn't start kglobalaccel from org.kde.kglobalaccel.service: QDBusError(\"org.freedesktop.DBus.Error.Spawn.ChildExited\", \"exited\")"_s
        << true;
    QTest::newRow("probe marker") << u"STARTUP_SMOKE_READY"_s << false;
}

void StartupSmokeTest::recognisesQmlDiagnostics()
{
    QFETCH(QString, line);
    QFETCH(bool, diagnostic);
    // Surrounded by a ready marker and a clean line, as in a run that otherwise passes.
    const QString output = u"STARTUP_SMOKE_READY\n"_s + line + u"\ninfo|default|done\n"_s;
    QCOMPARE(qmlDiagnostics(output), diagnostic ? QStringList{line} : QStringList{});
}

void StartupSmokeTest::editsAnExistingImage()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    for (const auto dir : {"home", "config", "data", "cache", "state", "runtime", "tmp", "pictures"}) {
        QVERIFY(QDir(root.path()).mkpath(QString::fromLatin1(dir)));
    }
    QFile::setPermissions(root.filePath(u"runtime"_s), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    const QString fixture = root.filePath(u"pictures/startup-fixture.png"_s);
    QImage image(320, 200, QImage::Format_ARGB32);
    image.fill(QColor::fromRgba(fixtureColour));
    QVERIFY(image.save(fixture));

    auto env = QProcessEnvironment::systemEnvironment();
    // Nothing the run writes may reach the user's real home, settings or history. The private
    // session bus is started inside this environment too, so services it activates (for
    // example kglobalaccel registering the app's shortcuts) also see only these directories.
    env.insert(u"HOME"_s, root.filePath(u"home"_s));
    env.insert(u"XDG_CONFIG_HOME"_s, root.filePath(u"config"_s));
    env.insert(u"XDG_DATA_HOME"_s, root.filePath(u"data"_s));
    env.insert(u"XDG_CACHE_HOME"_s, root.filePath(u"cache"_s));
    env.insert(u"XDG_STATE_HOME"_s, root.filePath(u"state"_s));
    env.insert(u"XDG_RUNTIME_DIR"_s, root.filePath(u"runtime"_s));
    env.insert(u"TMPDIR"_s, root.filePath(u"tmp"_s));
    env.insert(u"QT_QPA_PLATFORM"_s, u"offscreen"_s);
    env.insert(u"QT_QUICK_BACKEND"_s, u"software"_s);
    // Desktop, style and scaling settings of the caller would change what the app renders and warns about.
    for (const auto name : {"QT_QPA_PLATFORMTHEME", "QT_QUICK_CONTROLS_STYLE", "QT_STYLE_OVERRIDE", "QT_SCALE_FACTOR",
                            "XDG_CURRENT_DESKTOP", "DISPLAY", "WAYLAND_DISPLAY", "XDG_SESSION_TYPE", "DBUS_SESSION_BUS_ADDRESS"}) {
        env.remove(QString::fromLatin1(name));
    }
    // Every message starts with its type and category so QML diagnostics cannot pass unnoticed.
    env.insert(u"QT_MESSAGE_PATTERN"_s, u"%{type}|%{category}|%{message}"_s);
    env.insert(u"QT_LOGGING_TO_CONSOLE"_s, u"1"_s);
    env.insert(u"QT_FORCE_STDERR_LOGGING"_s, u"1"_s);
    // Logging configuration must not hide the warnings this test looks for. Rules in the
    // environment are applied after every qtlogging.ini, including system ones under /etc/xdg.
    env.remove(u"QT_LOGGING_CONF"_s);
    env.insert(u"QT_LOGGING_RULES"_s, u"*.warning=true;*.critical=true"_s);
    env.insert(u"KDE_DEBUG"_s, u"1"_s); // No crash dialog: a crash must end the process.
    const QString plugins = QStringLiteral(STARTUP_SMOKE_PLUGIN_DIR);
    const QString pluginPath = env.value(u"QT_PLUGIN_PATH"_s);
    env.insert(u"QT_PLUGIN_PATH"_s, pluginPath.isEmpty() ? plugins : plugins + u':' + pluginPath);
    env.insert(u"QT_QPA_GENERIC_PLUGINS"_s, u"startupsmoke"_s);
    env.insert(u"STARTUP_SMOKE_FIXTURE"_s, fixture);

    // dbus-run-session gives the app its own session bus, so the single-instance service never
    // reaches a running spectacular. It starts a new session, so its process group holds the
    // app, the bus and everything the bus started, and a hang can end them together. Qt
    // aborts the launch if the new session cannot be created.
    QProcess app;
    app.setProcessEnvironment(env);
    app.setWorkingDirectory(root.path());
    app.setUnixProcessParameters(QProcess::UnixProcessFlag::CreateNewSession);
    app.start(QStringLiteral(DBUS_RUN_SESSION), {u"--"_s, QStringLiteral(SPECTACULAR_BINARY), u"--edit-existing"_s, fixture});
    QVERIFY2(app.waitForStarted(), qPrintable(app.errorString()));
    if (!app.waitForFinished(60000)) {
        // Signal the group only while dbus-run-session is still unreaped and leads it; then the
        // group id is this run's and nobody else's. After an exit nothing is signalled, because
        // the id may already belong to another process.
        const auto leader = static_cast<pid_t>(app.processId());
        if (app.state() == QProcess::Running && leader > 1 && ::getpgid(leader) == leader) {
            ::kill(-leader, SIGKILL);
        }
        app.waitForFinished();
        QFAIL(qPrintable(u"spectacular did not exit within 60 s. Output:\n"_s + QString::fromLocal8Bit(app.readAllStandardError())));
    }

    const QString output = QString::fromLocal8Bit(app.readAllStandardError()) + QString::fromLocal8Bit(app.readAllStandardOutput());
    qInfo().noquote() << output;

    // dbus-run-session exits with the app's exit status, or 128 + n when signal n killed it.
    QVERIFY2(app.exitStatus() == QProcess::NormalExit, "dbus-run-session crashed");
    QCOMPARE(app.exitCode(), 0);
    QVERIFY2(output.contains(u"STARTUP_SMOKE_READY"_s), "the editor never showed the image");

    const QStringList diagnostics = qmlDiagnostics(output);
    QVERIFY2(diagnostics.isEmpty(), qPrintable(u"QML errors or warnings:\n"_s + diagnostics.join(u'\n')));
}

QTEST_GUILESS_MAIN(StartupSmokeTest)

#endif

#include "StartupSmokeTest.moc"
