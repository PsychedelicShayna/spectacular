/*
    SPDX-FileCopyrightText: 2021 Vlad Zahorodnii <vlad.zahorodnii@kde.org>

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "ImagePlatformKWin.h"
#include "Config.h"
#include "ExportManager.h"
#include "Geometry.h"
#include "DebugUtils.h"
#include "ImageMetaData.h"

#if WITH_X11
#include "ImagePlatformXcb.h"
#endif

#include <KWindowSystem>

#include <QDataStream>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCall>
#include <QDBusPendingCallWatcher>
#include <QDBusReply>
#include <QDBusUnixFileDescriptor>
#include <QFile>
#include <QFileDevice>
#include <QFuture>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QPainter>
#include <QPixmap>
#include <QScreen>
#include <QTimer>
#include <QtConcurrentRun>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <utility>

#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

static const QString s_screenShotService = u"org.kde.KWin.ScreenShot2"_s;
static const QString s_screenShotObjectPath = u"/org/kde/KWin/ScreenShot2"_s;
static const QString s_screenShotInterface = u"org.kde.KWin.ScreenShot2"_s;

static QVariantMap screenShotFlagsToVardict(ImagePlatformKWin::ScreenShotFlags flags)
{
    QVariantMap options;

    if (flags & ImagePlatformKWin::ScreenShotFlag::IncludeCursor) {
        options.insert(u"include-cursor"_s, true);
    }
    if (flags & ImagePlatformKWin::ScreenShotFlag::IncludeDecoration) {
        options.insert(u"include-decoration"_s, true);
    }

    bool includeShadow = flags & ImagePlatformKWin::ScreenShotFlag::IncludeShadow;
    options.insert(u"include-shadow"_s, includeShadow);

    if (flags & ImagePlatformKWin::ScreenShotFlag::NativeSize) {
        options.insert(u"native-resolution"_s, true);
    }

    return options;
}

static QRectF imageGeometry(const QImage &image)
{
    return {ImageMetaData::logicalXY(image), image.deviceIndependentSize()};
}

QImage combinedImage(const QList<QImage> &images)
{
    if (images.empty()) {
        return {};
    }
    if (images.size() == 1) {
        return images.constFirst();
    }
    QRectF imageRect;
    qreal maxDpr = 0;
    ImageMetaData::SubGeometryList geometryList;
    geometryList.reserve(images.size());
    for (const auto &image : images) {
        const auto dpr = image.devicePixelRatio();
        const auto rect = imageGeometry(image);
        maxDpr = std::max(maxDpr, dpr);
        imageRect |= rect;
        geometryList << ImageMetaData::subGeometryPropertyMap(rect, dpr);
    }
    static const auto finalFormat = QImage::Format_RGBA8888_Premultiplied;
    const bool allSameDpr = std::all_of(images.cbegin(), images.cend(), [maxDpr](const QImage &i){
        return i.devicePixelRatio() == maxDpr;
    });
    // With mixed scaling, use an integer DPR so integer-DPR sources remain crisp.
    const auto finalDpr = allSameDpr ? maxDpr : std::ceil(maxDpr);
    const auto pixelSize = imageRect.size() * finalDpr;
    constexpr auto maxDimension = std::numeric_limits<int>::max();
    if (!(pixelSize.width() <= maxDimension && pixelSize.height() <= maxDimension)) {
        return {};
    }
    QImage finalImage{pixelSize.toSize(), finalFormat};
    if (finalImage.isNull()) {
        return {};
    }
    finalImage.fill(Qt::transparent);
    QPainter painter(&finalImage);
    const auto origin = imageRect.topLeft();
    for (const auto &image : images) {
        const auto rect = imageGeometry(image);
        const auto target = QRectF{(rect.topLeft() - origin) * finalDpr, rect.size() * finalDpr}.toRect();
        if (target.size() == image.size()) {
            painter.drawImage(target, image);
        } else {
            const auto dpr = image.devicePixelRatio();
            const auto interpolation = std::floor(dpr) == dpr ? Qt::FastTransformation : Qt::SmoothTransformation;
            const auto scaled = image.scaled(target.size(), Qt::IgnoreAspectRatio, interpolation);
            if (scaled.isNull()) {
                return {};
            }
            painter.drawImage(target, scaled);
        }
    }
    painter.end();
    // Paint in physical pixels, then record the global logical coordinate space.
    finalImage.setDevicePixelRatio(finalDpr);
    ImageMetaData::setLogicalXY(finalImage, origin.x(), origin.y());
    ImageMetaData::setSubGeometryList(finalImage, geometryList);
    return finalImage;
}

static ResultVariant allocateImage(const QVariantMap &metadata)
{
    QString errors;

    bool ok;
    // We use int because QImage takes ints for its size
    const int width = metadata.value(u"width"_s).toInt(&ok);
    if (!ok || width <= 0) {
        errors = i18nc("@info, %1 is the width", "Bad width for KWin screenshot: %1", QDebug::toString(metadata.value(u"width"_s)));
    }

    const int height = metadata.value(u"height"_s).toInt(&ok);
    if (!ok || height <= 0) {
        const auto string = i18nc("@info, %1 is the height", "Bad height for KWin screenshot: %1", QDebug::toString(metadata.value(u"height"_s)));
        if (!errors.isEmpty()) {
            errors = errors % u"\n"_s % string;
        } else {
            errors = string;
        }
    }

    // We use uint because QImage::Format values are all above 0.
    const uint format = metadata.value(u"format"_s).toUInt(&ok);
    if (!ok || format <= QImage::Format_Invalid || format >= QImage::NImageFormats) {
        const auto string = i18nc("@info, %1 is a file format like 'png', 'jpg'", "Bad format for KWin screenshot: %1", QDebug::toString(metadata.value(u"format"_s)));
        if (!errors.isEmpty()) {
            errors = errors % u"\n"_s % string;
        } else {
            errors = string;
        }
    }

    if (!errors.isEmpty()) {
        return {errors};
    }
    QImage image{width, height, static_cast<QImage::Format>(format)};
    if (image.isNull()) {
        return {i18nc("@info", "Could not allocate the KWin screenshot image.")};
    }
    return {std::move(image)};
}

static bool readImagePixels(QFile &file, QImage &image, const QVariantMap &metadata)
{
    const qint64 imageStride = image.bytesPerLine();
    bool ok;
    const qint64 sourceStride = metadata.value(u"stride"_s, imageStride).toLongLong(&ok);
    const qint64 pixelBytesPerRow = (qint64(image.width()) * image.depth() + 7) / 8;
    if (!ok || sourceStride < pixelBytesPerRow) {
        return false;
    }

    const auto imageBytes = image.sizeInBytes();
    auto *bits = reinterpret_cast<char *>(image.bits());
    std::memset(bits, 0, imageBytes);
    QDataStream stream(&file);
    if (sourceStride == imageStride) {
        return stream.readRawData(bits, imageBytes) == imageBytes && stream.status() == QDataStream::Ok;
    }

    // The compositor's row alignment can differ from QImage's. Consume the
    // entire source row without copying excess padding into the next row.
    const auto bytesToRead = std::min(sourceStride, imageStride);
    const auto padding = sourceStride - bytesToRead;
    for (int row = 0; row < image.height(); ++row) {
        if (stream.readRawData(bits + row * imageStride, bytesToRead) != bytesToRead
            || (padding > 0 && stream.skipRawData(padding) != padding)) {
            return false;
        }
    }
    return stream.status() == QDataStream::Ok;
}

static ResultVariant readImage(int fileDescriptor, const QVariantMap &metadata, qreal scale, std::optional<QPointF> logicalOrigin)
{
    QFile file;
    if (!file.open(fileDescriptor, QFileDevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        close(fileDescriptor);
        return {i18nc("@info", "Could not open file descriptor for reading KWin screenshot.")};
    }

    ResultVariant result = allocateImage(metadata);
    if (result.index() != ResultVariant::Image) {
        return result;
    }
    QImage &resultImage = std::get<ResultVariant::Image>(result);

    if (!readImagePixels(file, resultImage, metadata)) {
        return {i18nc("@info", "Could not read the complete KWin screenshot image.")};
    }
    resultImage.setDevicePixelRatio(scale);

    const auto windowId = metadata.value(u"windowId"_s).toString();
    // No point in storing the windowId in the image since it means nothing to users
    // and can't be used if the window is closed.
    if (!windowId.isEmpty()) {
        QDBusMessage message = QDBusMessage::createMethodCall(u"org.kde.KWin"_s,
                                                              u"/KWin"_s,
                                                              u"org.kde.KWin"_s,
                                                              u"getWindowInfo"_s);
        message.setArguments({windowId});
        const QDBusReply<QVariantMap> reply = QDBusConnection::sessionBus().call(message);
        if (reply.isValid()) {
            const auto windowInfo = reply.value();
            ImageMetaData::setWindowTitle(resultImage, windowInfo.value(u"caption"_s).toString());
            bool xOk, yOk;
            const auto x = windowInfo.value(u"x"_s).toReal(&xOk);
            const auto y = windowInfo.value(u"y"_s).toReal(&yOk);
            if (xOk && yOk) {
                logicalOrigin = Geometry::mapFromPlatformPoint({x, y}, scale);
            }
        }
    }

    const auto screenId = metadata.value(u"screen"_s).toString();
    if (!screenId.isEmpty()) {
        ImageMetaData::setScreen(resultImage, screenId);
    }

    if (logicalOrigin) {
        ImageMetaData::setLogicalXY(resultImage, logicalOrigin->x(), logicalOrigin->y());
    }

    return result;
}

template<typename... ArgType>
ScreenShotSource2::ScreenShotSource2(const QString &methodName, std::optional<QPoint> requestedOrigin, ArgType... arguments)
{
    // Do not set the O_NONBLOCK flag. Code that reads data from the pipe assumes
    // that read() will block if there is no any data yet.
    int pipeFds[2]{-1, -1};
    if (pipe2(pipeFds, O_CLOEXEC) == -1) {
        const auto errnum = errno;
        QTimer::singleShot(0, this, [this, errnum]{
            Q_EMIT finished({i18nc("@info", "pipe2() failed for KWin screenshot: %1", QString::fromLocal8Bit(std::strerror(errnum)))});
        });
        return;
    }

    QDBusMessage message = QDBusMessage::createMethodCall(s_screenShotService, s_screenShotObjectPath, s_screenShotInterface, methodName);

    QVariantList dbusArguments{arguments...};
    dbusArguments.append(QVariant::fromValue(QDBusUnixFileDescriptor(pipeFds[1])));
    message.setArguments(dbusArguments);
    // For arguments that aren't common to other methods.
    // These can help differentiate between different method calls.
    QString specificArguments;
    int argIndex = 0;
    auto joinArgs = [&specificArguments, &argIndex](const auto &arg) {
        specificArguments = specificArguments % QString{(argIndex == 0 ? u"%"_s : u", %"_s) % QString::number(argIndex + 1)}.arg(QDebug::toString(arg));
        return ++argIndex;
    };
    (joinArgs(arguments) || ...);
    const auto relevantInfo = u"- Method: %1\n- Method specific arguments: %2"_s.arg(methodName, specificArguments);

    // We don't know how long the user will take with CaptureInteractive.
    // -1 generally gives a 25s timeout. Let's pick 60s for CaptureInteractive
    // and hope it's enough. We also need to avoid a potential situation where
    // Spectacle might wait indefinitely for a reply that never comes.
    const int timeout = methodName != u"CaptureInteractive" ? 4000 : 60000;
    QDBusPendingCall pendingCall = QDBusConnection::sessionBus().asyncCall(message, timeout);
    close(pipeFds[1]);
    m_pipeFileDescriptor.giveFileDescriptor(pipeFds[0]);

    QTimer *timeoutTimer = nullptr;
    if (SPECTACLE_LOG().isDebugEnabled()) {
        Log::debug() << message;
        timeoutTimer = new QTimer(this);
        timeoutTimer->setInterval(timeout / 3.0);
        timeoutTimer->setSingleShot(true);
        timeoutTimer->callOnTimeout([] {
            Log::debug() << "It's taking an unusually long amount of time to get a screenshot...";
        });
        timeoutTimer->start();
    }

    auto watcher = new QDBusPendingCallWatcher(pendingCall, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, relevantInfo, timeoutTimer, requestedOrigin]() {
        watcher->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *watcher;
        if (timeoutTimer) {
            timeoutTimer->stop();
            timeoutTimer->deleteLater();
        }

        if (reply.isError()) {
            if (reply.error().name() == u"org.kde.KWin.ScreenShot2.Error.Cancelled"_s) {
                // don't show error on user cancellation
                Q_EMIT finished(ResultVariant::canceled());
            } else {
                auto error = i18nc("@info, %1 is an error message", "KWin screenshot request failed:\n%1", reply.error().message());
                if (!relevantInfo.isEmpty()) {
                    error = error % u"\n"_s % i18nc("@info", "Potentially relevant information:\n%1", relevantInfo);
                }
                Q_EMIT finished({error});
            }
        } else {
            const QVariantMap &metadata = reply;
            const QString type = metadata.value(u"type"_s).toString();
            if (type != "raw"_L1) {
                const QString errorString = i18nc("@info", "Unsupported KWin screenshot type metadata: %1", type);
                Q_EMIT finished({errorString});
                return;
            }

            bool scaleOk;
            auto scale = metadata.value(u"scale"_s).toReal(&scaleOk);
            if (!scaleOk || !std::isfinite(scale) || scale <= 0) {
                scale = 1;
            }
#if WITH_X11
            // KWin's X11 output DPR is intentionally 1 (KDE bug 474778).
            if (KWindowSystem::isPlatformX11() && scale == 1) {
                scale = qGuiApp->devicePixelRatio();
            }
#endif

            auto origin = requestedOrigin;
            if (!origin) {
                const auto screenId = metadata.value(u"screen"_s).toString();
                if (!screenId.isEmpty()) {
                    for (const auto *screen : qGuiApp->screens()) {
                        if (screen->name() == screenId) {
                            origin = screen->geometry().topLeft();
                            break;
                        }
                    }
                }
            }
            std::optional<QPointF> logicalOrigin;
            if (origin) {
                logicalOrigin = Geometry::mapFromPlatformPoint(*origin, scale);
            }
            auto future = QtConcurrent::run(readImage, m_pipeFileDescriptor.takeFileDescriptor(), metadata, scale, logicalOrigin);
            future.then(this, [this](const ResultVariant &result) {
                Q_EMIT finished(result);
            });
        }
    });
}

ScreenShotSourceArea2::ScreenShotSourceArea2(const QRect &area, ImagePlatformKWin::ScreenShotFlags flags)
    : ScreenShotSource2(u"CaptureArea"_s,
                        area.topLeft(),
                        qint32(area.x()),
                        qint32(area.y()),
                        quint32(area.width()),
                        quint32(area.height()),
                        screenShotFlagsToVardict(flags))
{
}

ScreenShotSourceInteractive2::ScreenShotSourceInteractive2(ImagePlatformKWin::InteractiveKind kind, ImagePlatformKWin::ScreenShotFlags flags)
    : ScreenShotSource2(u"CaptureInteractive"_s, std::nullopt, quint32(kind), screenShotFlagsToVardict(flags))
{
}

ScreenShotSourceScreen2::ScreenShotSourceScreen2(const QScreen *screen, ImagePlatformKWin::ScreenShotFlags flags)
// NOTE: As of Qt 6.4, QScreen::name() is not guaranteed to match the result of any native APIs.
// It should not be used to uniquely identify a screen, but it happens to work on X11 and Wayland.
// KWin's ScreenShot2 DBus API uses QScreen::name() as identifiers for screens.
    : ScreenShotSource2(u"CaptureScreen"_s, screen->geometry().topLeft(), screen->name(), screenShotFlagsToVardict(flags))
{
}

ScreenShotSourceActiveWindow2::ScreenShotSourceActiveWindow2(ImagePlatformKWin::ScreenShotFlags flags)
    : ScreenShotSource2(u"CaptureActiveWindow"_s, std::nullopt, screenShotFlagsToVardict(flags))
{
}

ScreenShotSourceActiveScreen2::ScreenShotSourceActiveScreen2(ImagePlatformKWin::ScreenShotFlags flags)
    : ScreenShotSource2(u"CaptureActiveScreen"_s, std::nullopt, screenShotFlagsToVardict(flags))
{
}

ScreenShotSourceWorkspace2::ScreenShotSourceWorkspace2(ImagePlatformKWin::ScreenShotFlags flags)
    : ScreenShotSource2(u"CaptureWorkspace"_s, std::nullopt, screenShotFlagsToVardict(flags))
{
}

ScreenShotSourceMeta2::ScreenShotSourceMeta2(const QVector<ScreenShotSource2 *> &sources)
{
    const auto size = sources.size();
    m_results.reserve(size); // reserves memory but does not change size
    for (ScreenShotSource2 *source : sources) {
        source->setParent(this);
        connect(source, &ScreenShotSource2::finished, this, [this, size](const ResultVariant &result) {
            m_results.emplaceBack(result);
            if (m_results.size() == size) {
                Q_EMIT finished(m_results);
            }
        });
    }
}

ImagePlatformKWin::ImagePlatformKWin(QObject *parent)
    : ImagePlatform(parent)
{
    auto message = QDBusMessage::createMethodCall(u"org.kde.KWin.ScreenShot2"_s,
                                                  u"/org/kde/KWin/ScreenShot2"_s,
                                                  u"org.freedesktop.DBus.Properties"_s,
                                                  u"Get"_s);
    message.setArguments({u"org.kde.KWin.ScreenShot2"_s, u"Version"_s});

    const QDBusMessage reply = QDBusConnection::sessionBus().call(message);
    if (reply.type() == QDBusMessage::ReplyMessage) {
        m_apiVersion = reply.arguments().constFirst().value<QDBusVariant>().variant().toUInt();
    }

    updateSupportedGrabModes();
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &ImagePlatformKWin::updateSupportedGrabModes);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &ImagePlatformKWin::updateSupportedGrabModes);
}

ImagePlatform::GrabModes ImagePlatformKWin::supportedGrabModes() const
{
    return m_grabModes;
}

void ImagePlatformKWin::updateSupportedGrabModes()
{
    ImagePlatform::GrabModes grabModes = GrabMode::AllScreens | GrabMode::WindowUnderCursor | GrabMode::PerScreenImageNative;

    if (m_apiVersion >= 2) {
        grabModes |= GrabMode::ActiveWindow;
    }

    if (QGuiApplication::screens().count() > 1) {
        grabModes |= GrabMode::CurrentScreen | GrabMode::AllScreensScaled;
    }

    if (m_grabModes != grabModes) {
        m_grabModes = grabModes;
        Q_EMIT supportedGrabModesChanged();
    }
}

ImagePlatform::ShutterModes ImagePlatformKWin::supportedShutterModes() const
{
    return ShutterMode::Immediate;
}

FrozenCaptureState ImagePlatformKWin::frozenCaptureState() const
{
    return m_frozenCaptureState;
}

bool ImagePlatformKWin::cancelGrab()
{
    // The read can still finish, but both completion paths discard superseded results.
    ++m_grabGeneration;
    return true;
}

void ImagePlatformKWin::doGrab(ShutterMode, GrabMode grabMode, bool includePointer, bool includeDecorations, bool includeShadow)
{
    cancelGrab();
    ScreenShotFlags flags = ScreenShotFlag::NativeSize;

    flags.setFlag(ScreenShotFlag::IncludeShadow, includeShadow);

    if (includeDecorations) {
        flags |= ScreenShotFlag::IncludeDecoration;
    }
    if (includePointer) {
        flags |= ScreenShotFlag::IncludeCursor;
    }

    switch (grabMode) {
    case GrabMode::AllScreens:
        takeScreenShotWorkspace(flags);
        break;
    case GrabMode::CurrentScreen:
        if (m_apiVersion >= 2) {
            takeScreenShotActiveScreen(flags);
        } else {
            takeScreenShotInteractive(InteractiveKind::Screen, flags);
        }
        break;
    case GrabMode::ActiveWindow:
        takeScreenShotActiveWindow(flags);
        break;
    case GrabMode::TransientWithParent:
    case GrabMode::WindowUnderCursor:
        takeScreenShotInteractive(InteractiveKind::Window, flags);
        break;
    case GrabMode::AllScreensScaled:
        takeScreenShotWorkspace(flags & ~ScreenShotFlags(ScreenShotFlag::NativeSize));
        break;
    case GrabMode::PerScreenImageNative:
        takeScreenShotCroppable(flags);
        break;
    case GrabMode::NoGrabModes:
        Q_EMIT newScreenshotFailed();
        break;
    }
}

void ImagePlatformKWin::trackSource(ScreenShotSource2 *source)
{
    source->setParent(this);
    connect(source, &ScreenShotSource2::finished, this, [this, source, generation = m_grabGeneration](const ResultVariant &result) {
        source->deleteLater();
        if (generation != m_grabGeneration) {
            return;
        }
        const auto index = result.index();
        if (index == ResultVariant::Image) {
            Q_EMIT newScreenshotTaken(std::get<ResultVariant::Image>(result));
        } else if (index == ResultVariant::ErrorString) {
            Q_EMIT newScreenshotFailed(std::get<ResultVariant::ErrorString>(result));
        } else if (index == ResultVariant::CanceledState) {
            Q_EMIT newScreenshotCanceled();
        }
    });
}

void ImagePlatformKWin::trackSource(ScreenShotSourceMeta2 *source, std::optional<FrozenCaptureState> captureState)
{
    source->setParent(this);
    const auto generation = m_grabGeneration;
    connect(source, &ScreenShotSourceMeta2::finished, this, [this, source, generation, captureState = std::move(captureState)](const QList<ResultVariant> &results) mutable {
        source->deleteLater();
        if (generation != m_grabGeneration) {
            return;
        }
        QList<QImage> images;
        images.reserve(results.size());
        QString errorString;
        for (const auto &result : results) {
            const auto index = result.index();
            if (index == ResultVariant::Image) {
                images.push_back(std::get<ResultVariant::Image>(result));
            } else if (index == ResultVariant::ErrorString) {
                errorString.append(std::get<ResultVariant::ErrorString>(result) + u"\n"_s);
            }
        }

        // A multi-output capture is usable only if every requested screen arrived.
        if (!errorString.isEmpty()) {
            Q_EMIT newScreenshotFailed(errorString);
            return;
        }
        if (images.size() != results.size()) {
            Q_EMIT newScreenshotCanceled();
            return;
        }
        const auto image = combinedImage(images);
        if (image.isNull()) {
            Q_EMIT newScreenshotFailed(i18nc("@info", "Could not compose the KWin screenshot image."));
            return;
        }
        if (!captureState) {
            Q_EMIT newScreenshotTaken(image);
            return;
        }
        captureState->monitors.reserve(images.size());
        for (const auto &screenImage : std::as_const(images)) {
            captureState->monitors.append(imageGeometry(screenImage));
        }
        m_frozenCaptureState = std::move(*captureState);
        Q_EMIT newCroppableScreenshotTaken(image);
    });
}

void ImagePlatformKWin::takeScreenShotArea(const QRect &area, ScreenShotFlags flags)
{
    trackSource(new ScreenShotSourceArea2(area, flags));
}

void ImagePlatformKWin::takeScreenShotInteractive(InteractiveKind kind, ScreenShotFlags flags)
{
    trackSource(new ScreenShotSourceInteractive2(kind, flags));
}

void ImagePlatformKWin::takeScreenShotActiveWindow(ScreenShotFlags flags)
{
    trackSource(new ScreenShotSourceActiveWindow2(flags));
}

void ImagePlatformKWin::takeScreenShotActiveScreen(ScreenShotFlags flags)
{
    trackSource(new ScreenShotSourceActiveScreen2(flags));
}

void ImagePlatformKWin::takeScreenShotWorkspace(ScreenShotFlags flags, std::optional<FrozenCaptureState> captureState)
{
    const auto &screens = qGuiApp->screens();
    QList<ScreenShotSource2 *> sources;
    sources.reserve(screens.count());
    for (auto screen : screens) {
        sources.emplaceBack(new ScreenShotSourceScreen2(screen, flags));
    }
    trackSource(new ScreenShotSourceMeta2(sources), std::move(captureState));
}

void ImagePlatformKWin::takeScreenShotCroppable(ScreenShotFlags flags)
{
    FrozenCaptureState captureState;
#if WITH_X11
    // XWayland's stacking list omits native Wayland windows; do not use it.
    if (KWindowSystem::isPlatformX11() && qstrcmp(qgetenv("XDG_SESSION_TYPE").constData(), "wayland") != 0) {
        captureState.windows = ImagePlatformXcb::snapshotWindows(flags.testFlag(ScreenShotFlag::IncludeDecoration));
    }
#endif
    // ScreenShot2 has no window enumeration API on Wayland.
    takeScreenShotWorkspace(flags, std::move(captureState));
}

#include "moc_ImagePlatformKWin.cpp"
