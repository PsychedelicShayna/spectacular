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

using namespace Qt::StringLiterals;

class StartupSmokeTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void editsAnExistingImage();
};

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
    // Nothing the run writes may reach the user's real home, settings or history.
    env.insert(u"HOME"_s, root.filePath(u"home"_s));
    env.insert(u"XDG_CONFIG_HOME"_s, root.filePath(u"config"_s));
    env.insert(u"XDG_DATA_HOME"_s, root.filePath(u"data"_s));
    env.insert(u"XDG_CACHE_HOME"_s, root.filePath(u"cache"_s));
    env.insert(u"XDG_STATE_HOME"_s, root.filePath(u"state"_s));
    env.insert(u"XDG_RUNTIME_DIR"_s, root.filePath(u"runtime"_s));
    env.insert(u"TMPDIR"_s, root.filePath(u"tmp"_s));
    env.insert(u"QT_QPA_PLATFORM"_s, u"offscreen"_s);
    env.insert(u"QT_QUICK_BACKEND"_s, u"software"_s);
    env.remove(u"QT_QPA_PLATFORMTHEME"_s);
    env.remove(u"DISPLAY"_s);
    env.remove(u"WAYLAND_DISPLAY"_s);
    env.remove(u"XDG_SESSION_TYPE"_s);
    // Every message starts with its type and category so QML diagnostics cannot pass unnoticed.
    env.insert(u"QT_MESSAGE_PATTERN"_s, u"%{type}|%{category}|%{message}"_s);
    env.insert(u"QT_LOGGING_TO_CONSOLE"_s, u"1"_s);
    env.insert(u"QT_FORCE_STDERR_LOGGING"_s, u"1"_s);
    // A developer's logging configuration must not hide the warnings this test looks for.
    env.remove(u"QT_LOGGING_RULES"_s);
    env.remove(u"QT_LOGGING_CONF"_s);
    env.insert(u"KDE_DEBUG"_s, u"1"_s); // No crash dialog: a crash must end the process.
    const QString plugins = QStringLiteral(STARTUP_SMOKE_PLUGIN_DIR);
    const QString pluginPath = env.value(u"QT_PLUGIN_PATH"_s);
    env.insert(u"QT_PLUGIN_PATH"_s, pluginPath.isEmpty() ? plugins : plugins + u':' + pluginPath);
    env.insert(u"QT_QPA_GENERIC_PLUGINS"_s, u"startupsmoke"_s);
    env.insert(u"STARTUP_SMOKE_FIXTURE"_s, fixture);

    QProcess app;
    app.setProcessEnvironment(env);
    app.setWorkingDirectory(root.path());
    app.start(QStringLiteral(SPECTACULAR_BINARY), {u"--edit-existing"_s, fixture});
    QVERIFY2(app.waitForStarted(), qPrintable(app.errorString()));
    if (!app.waitForFinished(60000)) {
        app.kill();
        app.waitForFinished();
        QFAIL(qPrintable(u"spectacular did not exit within 60 s. Output:\n"_s + QString::fromLocal8Bit(app.readAllStandardError())));
    }

    const QString output = QString::fromLocal8Bit(app.readAllStandardError()) + QString::fromLocal8Bit(app.readAllStandardOutput());
    qInfo().noquote() << output;

    QVERIFY2(app.exitStatus() == QProcess::NormalExit, "spectacular crashed");
    QCOMPARE(app.exitCode(), 0);
    QVERIFY2(output.contains(u"STARTUP_SMOKE_READY"_s), "the editor never showed the image");

    // QML engine warnings and errors arrive in the qml/js/qt.qml categories, uncategorized with
    // a file.qml:line location (also on the continuation lines of a multi-line message), or
    // uncategorized and without a location from the engine's own classes (QQmlVMEMetaObject,
    // "QML Component" and the like). Only console.log-style debug and info output is not a
    // diagnostic.
    static const QRegularExpression quiet(u"^(debug|info)\\|"_s);
    static const QRegularExpression qmlCategory(u"^(warning|critical|fatal)\\|(qml|js|qt\\.qml[^|]*)\\|"_s);
    static const QRegularExpression qmlEngine(u"^(warning|critical|fatal)\\|[^|]*\\|.*\\b(QQml\\w*|QML)\\b"_s);
    static const QRegularExpression qmlLocation(u"\\.qml:\\d+"_s);
    QStringList diagnostics;
    const auto lines = output.split(u'\n');
    for (const auto &line : lines) {
        if (quiet.match(line).hasMatch()) {
            continue;
        }
        if (qmlCategory.match(line).hasMatch() || qmlEngine.match(line).hasMatch() || qmlLocation.match(line).hasMatch()) {
            diagnostics.append(line);
        }
    }
    QVERIFY2(diagnostics.isEmpty(), qPrintable(u"QML errors or warnings:\n"_s + diagnostics.join(u'\n')));
}

QTEST_GUILESS_MAIN(StartupSmokeTest)

#endif

#include "StartupSmokeTest.moc"
