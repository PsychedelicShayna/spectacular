/* This file is part of Spectacle, the KDE screenshot utility
 * SPDX-FileCopyrightText: 2019 Boudhayan Gupta <bgupta@kde.org>

 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "ImagePlatformXcb.h"
#include "ImageMetaData.h"

#include <xcb/randr.h>
#include <xcb/xcb_cursor.h>
#include <xcb/xcb_util.h>
#include <xcb/xfixes.h>

#include <X11/Xatom.h>
#include <X11/Xdefs.h>

#include <QAbstractNativeEventFilter>
#include <QApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QPainter>
#include <QScreen>
#include <QSet>
#include <QStack>
#include <QTimer>
#include <QtMath>
#include <private/qtx11extras_p.h>

#include <X11/XKBlib.h>
#include <X11/keysym.h>

#include <KKeyServer>
#include <KWindowInfo>
#include <KWindowSystem>
#include <KX11Extras>

using namespace Qt::StringLiterals;

#include <algorithm>
#include <memory>
#include <utility>

/* -- XCB Image Smart Pointer ------------------------------------------------------------------ */

struct XcbImagePtrDeleter {
    void operator()(xcb_image_t *xcbImage) const
    {
        if (xcbImage) {
            xcb_image_destroy(xcbImage);
        }
    }
};
using XcbImagePtr = std::unique_ptr<xcb_image_t, XcbImagePtrDeleter>;

struct CFreeDeleter {
    void operator()(void *ptr) const
    {
        free(ptr);
    }
};
template<typename Reply>
using XcbReplyPtr = std::unique_ptr<Reply, CFreeDeleter>;

/* -- On Click Native Event Filter ------------------------------------------------------------- */

class ImagePlatformXcb::OnClickEventFilter : public QAbstractNativeEventFilter
{
public:
    explicit OnClickEventFilter(ImagePlatformXcb *platformPtr)
        : m_platformPtr(platformPtr)
    {
    }

    void setCaptureOptions(ImagePlatform::GrabMode grabMode, bool includePointer, bool includeDecorations, bool includeShadow)
    {
        m_grabMode = grabMode;
        m_includePointer = includePointer;
        m_includeDecorations = includeDecorations;
        m_includeShadow = includeShadow;
    }

    bool grabEscapeKeys(xcb_connection_t *connection, xcb_window_t root);
    void releaseEscapeKeys(xcb_connection_t *connection);

    bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr * /*result*/) override
    {
        if (eventType != "xcb_generic_event_t") {
            return false;
        }
        auto firstEvent = static_cast<xcb_generic_event_t *>(message);
        switch (firstEvent->response_type & ~0x80) {
        case XCB_KEY_PRESS: {
            const auto key = static_cast<xcb_key_press_event_t *>(message);
            if (key->event != QX11Info::appRootWindow() || !m_escapeKeycodes.contains(key->detail)) {
                return false;
            }
            // A key can be remapped after arming. Use the map at activation and the
            // event's lookup state: a one-shot group latch may already have cleared.
            const auto map = readKeymap();
            KeySym symbol;
            unsigned int consumed;
            if (!map || !XkbTranslateKeyCode(map.get(), key->detail, key->state, &consumed, &symbol) || symbol != XK_Escape) {
                auto connection = QX11Info::connection();
                xcb_allow_events(connection, XCB_ALLOW_REPLAY_KEYBOARD, key->time);
                xcb_flush(connection);
                return true;
            }
            // End the synchronous grab now, before dispatching any queued non-Escape keys.
            xcb_ungrab_keyboard(QX11Info::connection(), key->time);
            m_platformPtr->cancelGrab();
            Q_EMIT m_platformPtr->newScreenshotCanceled();
            return true;
        }
        case XCB_BUTTON_RELEASE: {
            const auto release = static_cast<xcb_button_release_event_t *>(message);
            if (release->event != QX11Info::appRootWindow()) {
                return false;
            }
            auto platform = m_platformPtr;
            if (release->detail == XCB_BUTTON_INDEX_2 || release->detail == XCB_BUTTON_INDEX_3) {
                platform->cancelGrab();
                Q_EMIT platform->newScreenshotCanceled();
                return true;
            }
            if (release->detail != XCB_BUTTON_INDEX_1) {
                // Wheel and extra buttons only thaw the pointer. Keep listening for Escape
                // even when the next key press is already in this batch of native events.
                auto connection = QX11Info::connection();
                xcb_allow_events(connection, XCB_ALLOW_SYNC_POINTER, XCB_TIME_CURRENT_TIME);
                xcb_flush(connection);
                return true;
            }
            const auto generation = platform->m_onClickGeneration;
            const auto grabMode = m_grabMode;
            const bool includePointer = m_includePointer;
            const bool includeDecorations = m_includeDecorations;
            const bool includeShadow = m_includeShadow;
            platform->releaseOnClickGrab();
            QTimer::singleShot(0, platform, [=] {
                if (platform->m_onClickGeneration == generation) {
                    platform->doGrabNow(grabMode, includePointer, includeDecorations, includeShadow);
                }
            });
            return true;
        }
        default:
            return false;
        }
    }

private:
    struct KeymapDeleter {
        void operator()(XkbDescPtr keymap) const
        {
            XkbFreeKeyboard(keymap, XkbAllComponentsMask, true);
        }
    };
    using Keymap = std::unique_ptr<XkbDescRec, KeymapDeleter>;
    static Keymap readKeymap()
    {
        // Qt owns the XCB event queue, so Xlib's cached map can miss mapping changes.
        auto display = QX11Info::display();
        return Keymap(display ? XkbGetMap(display, XkbKeyTypesMask | XkbKeySymsMask, XkbUseCoreKbd) : nullptr);
    }

    static constexpr unsigned int lookupControls = XkbPCF_GrabsUseXKBStateMask | XkbPCF_LookupStateWhenGrabbed;
    unsigned int m_previousControls = 0;
    QList<xcb_keycode_t> m_escapeKeycodes;
    ImagePlatformXcb *m_platformPtr;
    ImagePlatform::GrabMode m_grabMode{GrabMode::AllScreens};
    bool m_includePointer{true};
    bool m_includeDecorations{true};
    bool m_includeShadow{true};
};

/* -- General Plumbing ------------------------------------------------------------------------- */

ImagePlatformXcb::ImagePlatformXcb(QObject *parent)
    : ImagePlatform(parent)
    , m_nativeEventFilter(new OnClickEventFilter(this))
{
    updateSupportedGrabModes();
    connect(qGuiApp, &QGuiApplication::screenAdded, this, &ImagePlatformXcb::updateSupportedGrabModes);
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &ImagePlatformXcb::updateSupportedGrabModes);
    // Release an armed shutter while the X connection still exists.
    connect(qGuiApp, &QCoreApplication::aboutToQuit, this, &ImagePlatformXcb::cancelGrab);
}

ImagePlatformXcb::~ImagePlatformXcb()
{
    cancelGrab();
}

ImagePlatform::GrabModes ImagePlatformXcb::supportedGrabModes() const
{
    return m_grabModes;
}

void ImagePlatformXcb::updateSupportedGrabModes()
{
    ImagePlatform::GrabModes grabModes = {GrabMode::AllScreens,
                                          GrabMode::ActiveWindow,
                                          GrabMode::WindowUnderCursor,
                                          GrabMode::TransientWithParent,
                                          GrabMode::PerScreenImageNative};

    if (QApplication::screens().count() > 1) {
        grabModes |= ImagePlatform::GrabMode::CurrentScreen;
    }

    if (m_grabModes != grabModes) {
        m_grabModes = grabModes;
        Q_EMIT supportedGrabModesChanged();
    }
}

ImagePlatform::ShutterModes ImagePlatformXcb::supportedShutterModes() const
{
    return {ShutterMode::Immediate | ShutterMode::OnClick};
}

void ImagePlatformXcb::doGrab(ShutterMode shutterMode, GrabMode grabMode, bool includePointer, bool includeDecorations, bool includeShadow)
{
    // A new request supersedes any armed shutter and anything its release already queued.
    cancelGrab();
    switch (shutterMode) {
    case ShutterMode::Immediate: {
        doGrabNow(grabMode, includePointer, includeDecorations, includeShadow);
        return;
    }
    case ShutterMode::OnClick: {
        doGrabOnClick(grabMode, includePointer, includeDecorations, includeShadow);
        return;
    }
    }
}

/* -- XCB Utilities ---------------------------------------------------------------------------- */

std::optional<QPoint> ImagePlatformXcb::getCursorPosition()
{
    // QCursor::pos() is not used because it requires additional calculations.
    // Its value is the offset to the origin of the current screen is in
    // device-independent pixels while the origin itself uses native pixels.

    auto xcbConn = QX11Info::connection();
    auto pointerCookie = xcb_query_pointer_unchecked(xcbConn, QX11Info::appRootWindow());
    XcbReplyPtr<xcb_query_pointer_reply_t> pointerReply(xcb_query_pointer_reply(xcbConn, pointerCookie, nullptr));
    if (!pointerReply) {
        return std::nullopt;
    }
    return QPoint(pointerReply->root_x, pointerReply->root_y);
}

QRect ImagePlatformXcb::getDrawableGeometry(xcb_drawable_t drawable)
{
    auto xcbConn = QX11Info::connection();
    auto geoCookie = xcb_get_geometry_unchecked(xcbConn, drawable);
    XcbReplyPtr<xcb_get_geometry_reply_t> geoReply(xcb_get_geometry_reply(xcbConn, geoCookie, nullptr));
    if (!geoReply) {
        return QRect();
    }
    return QRect(geoReply->x, geoReply->y, geoReply->width, geoReply->height);
}

xcb_window_t ImagePlatformXcb::getWindowUnderCursor()
{
    auto xcbConn = QX11Info::connection();
    auto appWin = QX11Info::appRootWindow();

    const QByteArray atomName("WM_STATE");
    auto atomCookie = xcb_intern_atom_unchecked(xcbConn, 1, atomName.length(), atomName.constData());
    auto pointerCookie = xcb_query_pointer_unchecked(xcbConn, appWin);
    XcbReplyPtr<xcb_intern_atom_reply_t> atomReply(xcb_intern_atom_reply(xcbConn, atomCookie, nullptr));
    XcbReplyPtr<xcb_query_pointer_reply_t> pointerReply(xcb_query_pointer_reply(xcbConn, pointerCookie, nullptr));

    if (!pointerReply || !pointerReply->same_screen || !atomReply) {
        return XCB_WINDOW_NONE;
    }
    if (pointerReply->child == XCB_WINDOW_NONE) {
        return appWin;
    }
    // Without a window manager there may be no WM_STATE atom or frame to walk.
    if (atomReply->atom == XCB_ATOM_NONE) {
        return pointerReply->child;
    }

    // now start testing
    QStack<xcb_window_t> windowStack;
    windowStack.push(pointerReply->child);

    while (!windowStack.isEmpty()) {
        appWin = windowStack.pop();

        // next, check if our window has the WM_STATE property set on
        // the window. if yes, return the window - we have found it
        auto propCookie = xcb_get_property_unchecked(xcbConn, 0, appWin, atomReply->atom, XCB_ATOM_ANY, 0, 0);
        XcbReplyPtr<xcb_get_property_reply_t> propReply(xcb_get_property_reply(xcbConn, propCookie, nullptr));
        // Losing a descendant need not end the search, but never return a vanished target.
        if (!propReply) {
            if (appWin == pointerReply->child) {
                return XCB_WINDOW_NONE;
            }
            continue;
        }
        if (propReply->type != XCB_ATOM_NONE) {
            return appWin;
        }

        // if we're here, this means the window is not the real window
        // we should start looking at its children
        auto treeCookie = xcb_query_tree_unchecked(xcbConn, appWin);
        XcbReplyPtr<xcb_query_tree_reply_t> treeReply(xcb_query_tree_reply(xcbConn, treeCookie, nullptr));
        if (!treeReply) {
            if (appWin == pointerReply->child) {
                return XCB_WINDOW_NONE;
            }
            continue;
        }
        auto windowChildren = xcb_query_tree_children(treeReply.get());
        auto windowChildrenLength = xcb_query_tree_children_length(treeReply.get());

        for (int iIdx = windowChildrenLength - 1; iIdx >= 0; iIdx--) {
            windowStack.push(windowChildren[iIdx]);
        }
    }

    // return the window. it has geometry information for a crop
    return pointerReply->child;
}

xcb_window_t ImagePlatformXcb::getTransientWindowParent(xcb_window_t childWindow, QRect &windowRectOut, bool includeDecorations)
{
    NET::Properties netProp = includeDecorations ? NET::WMFrameExtents : NET::WMGeometry;
    KWindowInfo windowInfo(childWindow, netProp, NET::WM2TransientFor);
    // A popup can be unmanaged, but it must still exist to contribute a rectangle.
    if (!windowInfo.valid(true)) {
        windowRectOut = {};
        return XCB_WINDOW_NONE;
    }

    // add the current window to the image
    if (includeDecorations) {
        windowRectOut = windowInfo.frameGeometry();
    } else {
        windowRectOut = windowInfo.geometry();
    }
    return windowInfo.transientFor();
}

QList<QRect> ImagePlatformXcb::getScreenRects()
{
    QList<QRect> screenRects;
    auto xcbConn = QX11Info::connection();
    auto appWin = QX11Info::appRootWindow();
    auto monitorsCookie = xcb_randr_get_monitors(xcbConn, appWin, 1);
    XcbReplyPtr<xcb_randr_get_monitors_reply_t> monitorsReply(xcb_randr_get_monitors_reply(xcbConn, monitorsCookie, nullptr));
    if (!monitorsReply) {
        return screenRects;
    }
    auto it = xcb_randr_get_monitors_monitors_iterator(monitorsReply.get());
    while (it.rem) {
        auto monitorInfo = it.data;
        screenRects += {monitorInfo->x, monitorInfo->y, monitorInfo->width, monitorInfo->height};
        xcb_randr_monitor_info_next(&it);
    }
    return screenRects;
}

FrozenCaptureState ImagePlatformXcb::frozenCaptureState() const
{
    return m_frozenCaptureState;
}

FrozenCaptureState ImagePlatformXcb::snapshotCaptureState(bool includeDecorations)
{
    FrozenCaptureState state;
    const auto dpr = qGuiApp->devicePixelRatio();
    for (const auto &monitor : getScreenRects()) {
        state.monitors.append(QRectF(QPointF(monitor.topLeft()) / dpr, QSizeF(monitor.size()) / dpr));
    }
    state.windows = snapshotWindows(includeDecorations);
    return state;
}

QList<FrozenWindow> ImagePlatformXcb::snapshotWindows(bool includeDecorations)
{
    QList<FrozenWindow> windows;
    const auto dpr = qGuiApp->devicePixelRatio();
    const auto fromNativeRect = [dpr](const QRect &rect) {
        return QRectF(QPointF(rect.topLeft()) / dpr, QSizeF(rect.size()) / dpr);
    };
    const auto root = QX11Info::appRootWindow();
    const auto stackingOrder = KX11Extras::stackingOrder();
    windows.reserve(stackingOrder.size());
    for (auto it = stackingOrder.crbegin(); it != stackingOrder.crend(); ++it) {
        const auto windowId = static_cast<xcb_window_t>(*it);
        if (windowId == XCB_WINDOW_NONE || windowId == root) {
            continue;
        }
        KWindowInfo windowInfo(windowId, NET::WMState);
        if (!windowInfo.valid() || windowInfo.state().testFlag(NET::Hidden)) {
            continue;
        }
        QRect frameRect;
        const auto transientFor = getTransientWindowParent(windowId, frameRect, includeDecorations);
        QRect clientRect;
        getTransientWindowParent(windowId, clientRect, false);
        FrozenWindow window;
        window.id = windowId;
        window.transientFor = transientFor;
        window.frameRect = fromNativeRect(frameRect);
        window.clientRect = fromNativeRect(clientRect);
        window.available = !window.frameRect.isEmpty() || !window.clientRect.isEmpty();
        if (window.available) {
            windows.append(window);
        }
    }
    return windows;
}

/* -- Image Processing Utilities --------------------------------------------------------------- */

QImage ImagePlatformXcb::addDropShadow(QImage &image)
{
    // Create a new image that is 20px wider and 20px taller than the original image
    QImage shadowImage(image.size() + QSize(40, 40), QImage::Format_ARGB32);
    if (shadowImage.isNull()) {
        return {};
    }
    shadowImage.fill(Qt::transparent);

    // Create a painter for the shadow image
    QPainter shadowPainter(&shadowImage);

    const auto pixmap = QPixmap::fromImage(image);
    if (pixmap.isNull()) {
        return {};
    }
    auto pixmapItem = new QGraphicsPixmapItem(pixmap);

    // Create a drop shadow effect for the pixmap item
    auto shadowEffect = new QGraphicsDropShadowEffect;
    shadowEffect->setOffset(0);
    shadowEffect->setBlurRadius(20);
    pixmapItem->setGraphicsEffect(shadowEffect);

    // Create a graphics scene and add the pixmap item to it
    QGraphicsScene graphicsScene;
    graphicsScene.addItem(pixmapItem);

    // Render the graphics scene to the shadow image
    graphicsScene.render(&shadowPainter, QRectF(), QRectF(-20, -20, image.width() + 40, image.height() + 40));
    shadowPainter.end();

    // Return the shadow image
    return shadowImage;
}

QImage ImagePlatformXcb::convertFromNative(xcb_image_t *xcbImage)
{
    auto imageFormat = QImage::Format_Invalid;
    switch (xcbImage->depth) {
    case 1:
        imageFormat = QImage::Format_MonoLSB;
        break;
    case 16:
        imageFormat = QImage::Format_RGB16;
        break;
    case 24:
        imageFormat = QImage::Format_RGB32;
        break;
    case 30:
        imageFormat = QImage::Format_RGB30;
        break;
    case 32:
        imageFormat = QImage::Format_ARGB32_Premultiplied;
        break;
    default:
        return {}; // we don't know
    }

    // the RGB32 format requires data format 0xffRRGGBB, ensure that this fourth byte really is 0xff
    if (imageFormat == QImage::Format_RGB32) {
        auto data = reinterpret_cast<quint32 *>(xcbImage->data);
        for (size_t iIter = 0; iIter < xcbImage->width * xcbImage->height; iIter++) {
            data[iIter] |= 0xff000000;
        }
    }

    QImage image(xcbImage->data, xcbImage->width, xcbImage->height, imageFormat);
    if (image.isNull()) {
        return {};
    }

    // work around an abort in QImage::color
    if (image.format() == QImage::Format_MonoLSB) {
        image.setColorCount(2);
        image.setColor(0, QColor(Qt::white).rgb());
        image.setColor(1, QColor(Qt::black).rgb());
    }

    // the image is ready. Since the backing data from xcbImage could be freed
    // before the image goes away, a deep copy is necessary.
    return image.copy();
}

QImage ImagePlatformXcb::blendCursorImage(QImage &image, const QRect rect)
{
    // If the cursor position lies outside the area, do not bother drawing a cursor.

    const auto pointer = getCursorPosition();
    if (!pointer || !rect.contains(*pointer)) {
        return image;
    }
    auto cursorPos = *pointer;

    // now we can get the image and start processing
    auto xcbConn = QX11Info::connection();

    auto cursorCookie = xcb_xfixes_get_cursor_image_unchecked(xcbConn);
    XcbReplyPtr<xcb_xfixes_get_cursor_image_reply_t> cursorReply(xcb_xfixes_get_cursor_image_reply(xcbConn, cursorCookie, nullptr));
    if (!cursorReply) {
        return image;
    }

    // get the image and process it into a qimage
    auto pixelData = xcb_xfixes_get_cursor_image_cursor_image(cursorReply.get());
    if (!pixelData) {
        return image;
    }
    QImage cursorImage(reinterpret_cast<quint8 *>(pixelData), cursorReply->width, cursorReply->height, QImage::Format_ARGB32_Premultiplied);

    // a small fix for the cursor position for fancier cursors
    cursorPos -= QPoint(cursorReply->xhot, cursorReply->yhot);

    // now we translate the cursor point to our screen rectangle and do the painting
    cursorPos -= QPoint(rect.x(), rect.y());
    QPainter painter(&image);
    painter.drawImage(cursorPos, cursorImage);
    return image;
}

QImage ImagePlatformXcb::postProcessImage(QImage &image, QRect rect, bool blendPointer)
{
    if (!blendPointer || image.isNull()) {
        return image;
    }
    return blendCursorImage(image, rect);
}

/* -- Capture Helpers -------------------------------------------------------------------------- */

QImage ImagePlatformXcb::getImageFromDrawable(xcb_drawable_t xcbDrawable, const QRect &rect)
{
    auto xcbConn = QX11Info::connection();

    // proceed to get an image based on the geometry (in device pixels)
    XcbImagePtr xcbImage(xcb_image_get(xcbConn, xcbDrawable, rect.x(), rect.y(), rect.width(), rect.height(), ~0, XCB_IMAGE_FORMAT_Z_PIXMAP));

    // too bad, the capture failed.
    if (!xcbImage) {
        return {};
    }

    // now process the image
    return convertFromNative(xcbImage.get());
}

QImage ImagePlatformXcb::getToplevelImage(QRect rect, bool blendPointer)
{
    auto rootWindow = QX11Info::appRootWindow();

    // treat a null rect as an alias for capturing fullscreen
    if (!rect.isValid()) {
        rect = getDrawableGeometry(rootWindow);
    } else {
        QRegion screenRegion;
        const auto screenRects = getScreenRects();
        for (auto &screenRect : screenRects) {
            screenRegion += screenRect;
        }
        rect = (screenRegion & rect).boundingRect();
    }
    if (rect.isEmpty()) {
        return {};
    }

    auto image = getImageFromDrawable(rootWindow, rect);
    return postProcessImage(image, rect, blendPointer);
}

void setWindowTitle(QImage &image, xcb_window_t window)
{
    ImageMetaData::setWindowTitle(image, KX11Extras::readNameProperty(window, XA_WM_NAME));
}

QImage ImagePlatformXcb::getWindowImage(xcb_window_t window, bool blendPointer)
{
    auto xcbConn = QX11Info::connection();

    // The window may be destroyed at any point before or during the grab; every reply is checked.
    auto geoCookie = xcb_get_geometry_unchecked(xcbConn, window);
    XcbReplyPtr<xcb_get_geometry_reply_t> geoReply(xcb_get_geometry_reply(xcbConn, geoCookie, nullptr));
    if (!geoReply) {
        return {};
    }
    // Drawable coordinates are relative to the window itself, not its parent.
    auto image = getImageFromDrawable(window, QRect(0, 0, geoReply->width, geoReply->height));

    auto translateCookie = xcb_translate_coordinates_unchecked(xcbConn, window, geoReply->root, 0, 0);
    XcbReplyPtr<xcb_translate_coordinates_reply_t> translateReply(xcb_translate_coordinates_reply(xcbConn, translateCookie, nullptr));
    if (!translateReply) {
        return {};
    }
    const QRect windowRect(translateReply->dst_x, translateReply->dst_y, geoReply->width, geoReply->height);

    // if the window capture failed, try to obtain one from the full screen.
    if (image.isNull()) {
        image = getToplevelImage(windowRect, blendPointer);
    } else {
        image = postProcessImage(image, windowRect, blendPointer);
    }
    if (!image.isNull()) {
        setWindowTitle(image, window);
    }
    return image;
}

/* -- Grabber Methods -------------------------------------------------------------------------- */

void ImagePlatformXcb::grabAllScreens(bool includePointer, bool crop, bool includeDecorations)
{
    if (crop) {
        m_frozenCaptureState = snapshotCaptureState(includeDecorations);
    } else {
        m_frozenCaptureState = {};
    }
    auto image = getToplevelImage(QRect(), includePointer);
    if (image.isNull()) {
        m_frozenCaptureState = {};
        Q_EMIT newScreenshotFailed();
        return;
    }
    image.setDevicePixelRatio(qGuiApp->devicePixelRatio());
    if (crop) {
        Q_EMIT newCroppableScreenshotTaken(image);
        return;
    }
    Q_EMIT newScreenshotTaken(image);
}

void ImagePlatformXcb::grabCurrentScreen(bool includePointer)
{
    // RandR monitors and the root pointer position are both in native pixels.
    const auto cursorPosition = getCursorPosition();
    const auto screenRects = getScreenRects();
    // Without the pointer or the monitor list we cannot tell which screen was meant; never
    // widen a single-screen request to every monitor because X failed to answer.
    if (!cursorPosition || screenRects.isEmpty()) {
        Q_EMIT newScreenshotFailed();
        return;
    }
    for (auto &screenRect : screenRects) {
        if (!screenRect.contains(*cursorPosition)) {
            continue;
        }
        auto image = getToplevelImage(screenRect, includePointer);
        if (image.isNull()) {
            Q_EMIT newScreenshotFailed();
            return;
        }
        image.setDevicePixelRatio(qGuiApp->devicePixelRatio());
        Q_EMIT newScreenshotTaken(image);
        return;
    }

    // The pointer is in a gap between monitors: fall back to capturing all screens.
    grabAllScreens(includePointer);
}

void ImagePlatformXcb::grabApplicationWindow(xcb_window_t window, bool includePointer, bool includeDecorations)
{
    // if the user doesn't want decorations captured, we're in luck. This is
    // the easiest bit

    if (window == XCB_WINDOW_NONE) {
        Q_EMIT newScreenshotFailed();
        return;
    }
    auto image = getWindowImage(window, includePointer);
    if (image.isNull()) {
        Q_EMIT newScreenshotFailed();
        return;
    }
    image.setDevicePixelRatio(qGuiApp->devicePixelRatio());
    if (!includeDecorations || window == QX11Info::appRootWindow()) {
        Q_EMIT newScreenshotTaken(image);
        return;
    }

    // if the user wants the window decorations, things get a little tricky.
    // we can't simply get a handle to the window manager frame window and
    // just grab it, because some compositing window managers (yes, kwin
    // included) do not render the window onto the frame but keep it in a
    // separate opengl buffer, so grabbing this window is going to simply
    // give us a transparent image with the frame and titlebar.

    // all is not lost. what we need to do is grab the image of the entire
    // desktop, find the geometry of the window including its frame, and
    // crop the root image accordingly.

    KWindowInfo windowInfo(window, NET::WMFrameExtents);
    if (windowInfo.valid() && windowInfo.frameGeometry().isValid()) {
        auto frameImage = getToplevelImage(windowInfo.frameGeometry(), includePointer);
        if (!frameImage.isNull()) {
            image = frameImage;
            image.setDevicePixelRatio(qGuiApp->devicePixelRatio());
            setWindowTitle(image, window);
        }
    }

    // fallback is window without the frame
    Q_EMIT newScreenshotTaken(image);
}

void ImagePlatformXcb::grabActiveWindow(bool includePointer, bool includeDecorations, bool includeShadow)
{
    grabApplicationWindow(KX11Extras::activeWindow(), includePointer, includeDecorations);
}

void ImagePlatformXcb::grabWindowUnderCursor(bool includePointer, bool includeDecorations, bool includeShadow)
{
    grabApplicationWindow(getWindowUnderCursor(), includePointer, includeDecorations);
}

void ImagePlatformXcb::grabTransientWithParent(bool includePointer, bool includeDecorations, bool includeShadow)
{
    auto window = getWindowUnderCursor();
    if (window == XCB_WINDOW_NONE) {
        Q_EMIT newScreenshotFailed();
        return;
    }

    // Window geometries, the clip and the cursor all use native root pixels. Apply the
    // device pixel ratio only after painting the finished image.
    const auto desktop = getToplevelImage(QRect(), false);
    if (desktop.isNull()) {
        Q_EMIT newScreenshotFailed();
        return;
    }

    // A withdrawn popup may still have geometry even after its pixels have disappeared.
    auto connection = QX11Info::connection();
    const auto cookie = xcb_get_window_attributes(connection, window);
    XcbReplyPtr<xcb_get_window_attributes_reply_t> attributes(xcb_get_window_attributes_reply(connection, cookie, nullptr));
    if (!attributes || attributes->map_state != XCB_MAP_STATE_VIEWABLE) {
        Q_EMIT newScreenshotFailed();
        return;
    }

    // now that we know we have a transient window, let's
    // find other possible transient windows and the app window itself.
    QRegion clipRegion;
    QSet<xcb_window_t> transientWindows;
    auto parentWindow = window;
    const QRect desktopRect(0, 0, 1, 1);
    do {
        // find parent window and add the window to the visible region
        auto winId = parentWindow;
        QRect winRect;
        parentWindow = getTransientWindowParent(winId, winRect, includeDecorations);
        if (winId == window && (winRect == desktopRect || !winRect.intersects(desktop.rect()))) {
            Q_EMIT newScreenshotFailed();
            return;
        }
        if (winRect.isEmpty()) {
            break;
        }
        transientWindows << winId;

        // Don't include the 1x1 pixel sized desktop window in the top left corner that is present
        // if the window is a QDialog without a parent.
        // BUG: 376350
        if (winRect != desktopRect) {
            clipRegion += winRect;
        }

        // WM_TRANSIENT_FOR can name the root for a group modal, not a fullscreen parent.
    } while (parentWindow != XCB_WINDOW_NONE && parentWindow != QX11Info::appRootWindow() && !transientWindows.contains(parentWindow));

    // All parents are known now, find other transient children.
    // Assume that the lowest window is behind everything else, then if a new
    // transient window is discovered, its children can then also be found.
    const auto winList = KX11Extras::stackingOrder();
    for (auto winId : winList) {
        QRect winRect;
        auto parentWindow = getTransientWindowParent(winId, winRect, includeDecorations);

        // if the parent should be displayed, then show the child too
        if (transientWindows.contains(parentWindow)) {
            if (!transientWindows.contains(winId)) {
                transientWindows << winId;
                clipRegion += winRect;
            }
        }
    }

    clipRegion &= desktop.rect();
    if (clipRegion.isEmpty()) {
        Q_EMIT newScreenshotFailed();
        return;
    }
    const auto bounds = clipRegion.boundingRect();
    QImage image(bounds.size(), QImage::Format_ARGB32);
    if (image.isNull()) {
        Q_EMIT newScreenshotFailed();
        return;
    }
    image.fill(Qt::transparent);
    QPainter painter(&image);
    painter.translate(-bounds.topLeft());
    painter.setClipRegion(clipRegion);
    painter.drawImage(0, 0, desktop);
    painter.end();

    // add a drop shadow if requested
    if (includeShadow) {
        image = addDropShadow(image);
        if (image.isNull()) {
            Q_EMIT newScreenshotFailed();
            return;
        }
    }

    if (includePointer) {
        const auto inset = (image.width() - bounds.width()) / 2;
        image = blendCursorImage(image, QRect(bounds.topLeft() - QPoint(inset, inset), image.size()));
    }

    image.setDevicePixelRatio(qGuiApp->devicePixelRatio());
    Q_EMIT newScreenshotTaken(image);
}

void ImagePlatformXcb::doGrabNow(GrabMode grabMode, bool includePointer, bool includeDecorations, bool includeShadow)
{
    switch (grabMode) {
    case GrabMode::AllScreens:
    case GrabMode::AllScreensScaled:
        grabAllScreens(includePointer);
        break;
    case GrabMode::PerScreenImageNative: {
        grabAllScreens(includePointer, true, includeDecorations);
        break;
    }
    case GrabMode::CurrentScreen:
        grabCurrentScreen(includePointer);
        break;
    case GrabMode::ActiveWindow:
        grabActiveWindow(includePointer, includeDecorations, includeShadow);
        break;
    case GrabMode::WindowUnderCursor:
        grabWindowUnderCursor(includePointer, includeDecorations, includeShadow);
        break;
    case GrabMode::TransientWithParent:
        grabTransientWithParent(includePointer, includeDecorations, includeShadow);
        break;
    case GrabMode::NoGrabModes:
        Q_EMIT newScreenshotFailed();
    }
}

void ImagePlatformXcb::doGrabOnClick(GrabMode grabMode, bool includePointer, bool includeDecorations, bool includeShadow)
{
    auto connection = QX11Info::connection();
    const auto root = QX11Info::appRootWindow();

    // get the cursor image
    xcb_cursor_t xcbCursor = XCB_CURSOR_NONE;
    xcb_cursor_context_t *xcbCursorCtx = nullptr;
    xcb_screen_t *xcbAppScreen = xcb_aux_get_screen(connection, QX11Info::appScreen());

    if (xcb_cursor_context_new(connection, xcbAppScreen, &xcbCursorCtx) >= 0) {
        QList<QByteArray> cursorNames = {"cross"_ba, "crosshair"_ba, "diamond-cross"_ba, "cross-reverse"_ba};

        for (const auto &cursorName : cursorNames) {
            xcb_cursor_t cursor = xcb_cursor_load_cursor(xcbCursorCtx, cursorName.constData());
            if (cursor != XCB_CURSOR_NONE) {
                xcbCursor = cursor;
                break;
            }
        }
    }

    auto grabPointerCookie = xcb_grab_pointer_unchecked(connection,
                                                        0, // do not deliver events to the owner
                                                        root,
                                                        XCB_EVENT_MASK_BUTTON_RELEASE,
                                                        XCB_GRAB_MODE_SYNC,
                                                        XCB_GRAB_MODE_ASYNC,
                                                        XCB_NONE,
                                                        xcbCursor,
                                                        XCB_TIME_CURRENT_TIME);
    XcbReplyPtr<xcb_grab_pointer_reply_t> grabPointerReply(xcb_grab_pointer_reply(connection, grabPointerCookie, nullptr));
    if (xcbCursorCtx) {
        xcb_cursor_context_free(xcbCursorCtx);
    }
    if (xcbCursor != XCB_CURSOR_NONE) {
        xcb_free_cursor(connection, xcbCursor);
    }

    // if the grab failed, take the screenshot right away
    if (!grabPointerReply || grabPointerReply->status != XCB_GRAB_STATUS_SUCCESS) {
        doGrabNow(grabMode, includePointer, includeDecorations, includeShadow);
        return;
    }
    m_onClickGrabbed = true;

    if (!m_nativeEventFilter->grabEscapeKeys(connection, root)) {
        qWarning() << "X11 click capture: Escape cancellation is unavailable; middle-click or right-click to cancel.";
    }
    m_nativeEventFilter->setCaptureOptions(grabMode, includePointer, includeDecorations, includeShadow);
    xcb_allow_events(connection, XCB_ALLOW_SYNC_POINTER, XCB_TIME_CURRENT_TIME);
    qApp->installNativeEventFilter(m_nativeEventFilter.get());
    xcb_flush(connection);
}

bool ImagePlatformXcb::OnClickEventFilter::grabEscapeKeys(xcb_connection_t *connection, xcb_window_t root)
{
    const auto keymap = readKeymap();
    const auto map = keymap.get();
    auto display = QX11Info::display();
    if (!map || !map->map || !XkbGetPerClientControls(display, &m_previousControls)) {
        return false;
    }

    // A passive root grab works regardless of focus, without taking keys from the target
    // application. Only a matching press freezes the keyboard, until we ungrab or replay it.
    const auto grabKey = [connection, root](xcb_keycode_t keycode, uint16_t modifiers) {
        const auto cookie = xcb_grab_key_checked(connection, 0, root, modifiers, keycode, XCB_GRAB_MODE_ASYNC, XCB_GRAB_MODE_SYNC);
        XcbReplyPtr<xcb_generic_error_t> error(xcb_request_check(connection, cookie));
        return !error;
    };
    for (int code = map->min_key_code; code <= map->max_key_code; ++code) {
        const auto symbols = XkbKeySymsPtr(map, code);
        const auto end = symbols + XkbKeyNumSyms(map, code);
        if (std::find(symbols, end, XK_Escape) == end) {
            continue;
        }
        const auto keycode = static_cast<xcb_keycode_t>(code);
        if (!grabKey(keycode, XCB_MOD_MASK_ANY)) {
            // One WM binding (e.g. Ctrl+Escape) defeats AnyModifier. Try plain Escape
            // independently, including combinations of the keyboard's lock modifiers.
            if (!grabKey(keycode, 0)) {
                continue;
            }
            const auto locks = KKeyServer::modXLock() | KKeyServer::modXNumLock() | KKeyServer::modXScrollLock();
            for (unsigned int mask = 1; mask <= locks; ++mask) {
                if ((mask & ~locks) == 0) {
                    grabKey(keycode, mask);
                }
            }
        }
        m_escapeKeycodes.append(keycode);
    }
    if (m_escapeKeycodes.isEmpty()) {
        return false;
    }
    // Request the pre-press lookup state, including the effective group, rather than
    // the modifier state used for matching passive grabs. Keep Qt's other flags intact.
    unsigned int controls = lookupControls;
    if (!XkbSetPerClientControls(display, lookupControls, &controls) || (controls & lookupControls) != lookupControls) {
        releaseEscapeKeys(connection);
        return false;
    }
    return true;
}

void ImagePlatformXcb::OnClickEventFilter::releaseEscapeKeys(xcb_connection_t *connection)
{
    if (m_escapeKeycodes.isEmpty()) {
        return;
    }
    const auto root = QX11Info::appRootWindow();
    for (const auto keycode : std::as_const(m_escapeKeycodes)) {
        xcb_ungrab_key(connection, keycode, root, XCB_MOD_MASK_ANY);
    }
    m_escapeKeycodes.clear();
    // A pointer release or external cancel may precede delivery of a matching key.
    // Replay such a pending press, without dropping an unrelated application grab.
    xcb_allow_events(connection, XCB_ALLOW_REPLAY_KEYBOARD, XCB_TIME_CURRENT_TIME);
    unsigned int controls = m_previousControls & lookupControls;
    XkbSetPerClientControls(QX11Info::display(), lookupControls, &controls);
}

void ImagePlatformXcb::releaseOnClickGrab()
{
    if (!m_onClickGrabbed) {
        return;
    }
    m_onClickGrabbed = false;
    // Past aboutToQuit the X connection may already be gone; the server drops grabs with it.
    if (!qApp || QCoreApplication::closingDown()) {
        return;
    }
    auto connection = QX11Info::connection();
    qApp->removeNativeEventFilter(m_nativeEventFilter.get());
    xcb_ungrab_pointer(connection, XCB_TIME_CURRENT_TIME);
    m_nativeEventFilter->releaseEscapeKeys(connection);
    xcb_flush(connection);
}

bool ImagePlatformXcb::cancelGrab()
{
    // Any capture queued by a left release checks this generation before running.
    ++m_onClickGeneration;
    releaseOnClickGrab();
    return true;
}

#include "moc_ImagePlatformXcb.cpp"
