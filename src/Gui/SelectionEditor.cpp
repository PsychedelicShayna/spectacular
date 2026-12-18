/*
 *  SPDX-FileCopyrightText: 2018 Ambareesh "Amby" Balaji <ambareeshbalaji@gmail.com>
 *  SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "SelectionEditor.h"

#include "CaptureWindow.h"
#include "DebugUtils.h"
#include "Geometry.h"
#include "Selection.h"
#include "SpectacleCore.h"
#include "settings.h"

#include <KLocalizedString>
#include <KWindowSystem>

#include <QGuiApplication>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPixmapCache>
#include <QQuickItem>
#include <QPointer>
#include <QQuickWindow>
#include <QScreen>
#include <QTimer>
#include <QtMath>
#include <qnamespace.h>

using namespace Qt::StringLiterals;
using G = Geometry;
using Location = SelectionEditor::Location;

class SelectionEditorSingleton
{
public:
    SelectionEditor self;
};

Q_GLOBAL_STATIC(SelectionEditorSingleton, privateSelectionEditorSelf)

static constexpr qreal s_handleRadiusMouse = 9;
static constexpr qreal s_handleRadiusTouch = 12;
static constexpr qreal s_minSpacingBetweenHandles = 20;
static constexpr qreal s_magnifierLargeStep = 15;

// Map the global position of the scene to a logical global position (if necessary),
// then translate the scene position of the event to a logical global position using
// the logical global position of the scene. If you try to get the global event position
// and then convert it to a logical global position, you will get the wrong mouse position
// since the event position in the scene is already scaled by the scene's device pixel ratio.
QPointF mapSceneToLogicalGlobalPoint(const QPointF &point, QQuickItem *item)
{
    auto window = item ? item->window() : nullptr;
    Q_ASSERT(window != nullptr);
    return point + G::mapFromPlatformPoint(window->position(), window->devicePixelRatio());
}

// Crop is the overlay's NoTool. Only then does the overlay itself own left-button gestures
// and plain right-clicks; with any other tool a press that reaches the overlay was refused by
// the annotation editor and must not move the selection or change its scope.
static bool cropOwnsPointer()
{
    const auto core = SpectacleCore::instance();
    if (core->videoMode()) {
        return true;
    }
    const auto document = core->annotationDocument();
    if (!document) {
        return true;
    }
    const auto type = document->tool()->type();
    return type == AnnotationTool::NoTool || type == AnnotationTool::CropTool;
}

// SelectionEditorPrivate =====================
class SelectionEditorPrivate
{
public:
    SelectionEditorPrivate(SelectionEditor *q);

    SelectionEditor *const q;

    void updateHandlePositions();
    void setScope(SelectionEditor::Scope scope, const QRectF &rect);
    void cycleScope();

    qreal dprRound(qreal value) const;

    // Pointer motion arrives faster than frames are presented. Only the latest sample is
    // applied, at most once per display refresh; presses, releases and keys flush it first.
    void queueMotion(QQuickItem *item, const QPointF &scenePosition);
    void flushMotion();
    void applyMotion(QQuickItem *item, const QPointF &position);
    void clearInteraction();

    void handleArrowKey(QKeyEvent *event);

    QPointF determineInitialMouseOffset() const;

    void setMouseCursor(QQuickItem *item, const QPointF &pos);
    Location mouseLocation(const QPointF &pos) const;

    void setDragLocation(Location location)
    {
        if (dragLocation == location) {
            return;
        }
        lastDragLocation = dragLocation;
        dragLocation = location;
        Q_EMIT q->dragLocationChanged();
    }

    bool validMagnifierLocation(Location location) const
    {
        return location != Location::None && location != Location::Inside;
    }

    void setShowMagnifier(bool show)
    {
        show = (show || Settings::showMagnifier() == Settings::ShowMagnifierAlways) //
            && Settings::showMagnifier() != Settings::ShowMagnifierNever //
            && validMagnifierLocation(magnifierLocation);
        if (showMagnifier == show) {
            return;
        }
        showMagnifier = show;
        Q_EMIT q->showMagnifierChanged();
    }

    void updateShowMagnifier()
    {
        setShowMagnifier(showMagnifier);
    }

    void setMagnifierLocation(Location location)
    {
        if (magnifierLocation == location) {
            return;
        }
        magnifierLocation = location;
        // if valid, move then show, else hide then move
        if (validMagnifierLocation(magnifierLocation)) {
            Q_EMIT q->magnifierLocationChanged();
            updateShowMagnifier();
        } else {
            setShowMagnifier(false);
            Q_EMIT q->magnifierLocationChanged();
        }
    }

    const std::unique_ptr<Selection> selection;

    QPointF startPos;
    QPointF initialTopLeft;
    QPointF initialMouseOffset;
    Location dragLocation = Location::None;
    Location lastDragLocation = Location::None;
    qreal devicePixelRatio = 1;
    qreal devicePixel = 1;
    QPointF mousePos;
    bool showMagnifier = Settings::showMagnifier() == Settings::ShowMagnifierAlways;
    Location magnifierLocation = Location::FollowMouse;
    bool disableArrowKeys = false;
    QSet<Qt::Key> pressedKeys;
    QRectF screensRect;
    // Midpoints of handles
    QList<QPointF> handlePositions = QList<QPointF>{8};
    QRectF handlesRect;
    // Radius of handles is either handleRadiusMouse or handleRadiusTouch
    qreal handleRadius = s_handleRadiusMouse;
    bool forceReleaseCapture = false;
    SelectionEditor::Scope scope = SelectionEditor::Region;
    FrozenCaptureState frozenCaptureState;
    QTimer motionTimer;
    QPointer<QQuickItem> motionItem;
    QPointF pendingMousePos;
    bool motionPending = false;
    // Whether the current left-button gesture belongs to the crop tool.
    bool pointerOwned = false;
    // Whether the owned gesture has moved since its press. Scope changes and release-to-capture
    // wait for actual movement, so clicks and double-clicks keep a Window or Monitor selection.
    bool dragStarted = false;
    QPointF pressPos;
    // True until a sample has been applied for the frame being prepared. Reopened when that
    // frame is presented, or after one refresh interval when the sample changed nothing visible.
    bool frameOpen = true;
};

SelectionEditorPrivate::SelectionEditorPrivate(SelectionEditor *q)
    : q(q)
    , selection(new Selection(q))
{
    motionTimer.setSingleShot(true);
    motionTimer.setTimerType(Qt::PreciseTimer);
    QObject::connect(&motionTimer, &QTimer::timeout, q, [this] {
        frameOpen = true;
        flushMotion();
    });
}

void SelectionEditorPrivate::queueMotion(QQuickItem *item, const QPointF &scenePosition)
{
    pendingMousePos = mapSceneToLogicalGlobalPoint(G::dprRound(scenePosition, item->window()->devicePixelRatio()), item);
    motionItem = item;
    motionPending = true;
    if (frameOpen) {
        flushMotion();
    }
}

void SelectionEditorPrivate::flushMotion()
{
    if (!motionPending) {
        return;
    }
    motionPending = false;
    if (!motionItem || !motionItem->window()) {
        return;
    }
    frameOpen = false;
    const auto screen = motionItem->window()->screen();
    const qreal rate = screen && screen->refreshRate() > 0 ? screen->refreshRate() : 60;
    motionTimer.start(qMax(1, qRound(1000 / rate)));
    applyMotion(motionItem, pendingMousePos);
}

void SelectionEditorPrivate::clearInteraction()
{
    motionTimer.stop();
    motionPending = false;
    frameOpen = true;
    motionItem.clear();
    pressedKeys.clear();
    disableArrowKeys = false;
    pointerOwned = false;
    dragStarted = false;
    initialMouseOffset = {};
    setDragLocation(Location::None);
    setMagnifierLocation(Location::FollowMouse);
    setShowMagnifier(false);
}

void SelectionEditorPrivate::setScope(SelectionEditor::Scope newScope, const QRectF &rect)
{
    const bool scopeChanged = scope != newScope;
    scope = newScope;
    selection->setRect(rect);
    if (scopeChanged) {
        Q_EMIT q->scopeChanged();
    }
}

void SelectionEditorPrivate::cycleScope()
{
    const auto result = resolveCaptureScope(static_cast<CaptureScopeKind>(scope), mousePos, selection->rectF(), screensRect, frozenCaptureState);
    if (result.available) {
        setScope(static_cast<SelectionEditor::Scope>(result.scope), result.rect);
    }
}

void SelectionEditorPrivate::updateHandlePositions()
{
    // Rectangular region
    const qreal left = selection->left();
    const qreal centerX = selection->horizontalCenter();
    const qreal right = selection->right();
    const qreal top = selection->top();
    const qreal centerY = selection->verticalCenter();
    const qreal bottom = selection->bottom();

    // rectangle too small: make handles free-floating
    qreal offset = 0;
    // rectangle too close to screen edges: move handles on that edge inside the rectangle, so they're still visible
    qreal offsetTop = 0;
    qreal offsetRight = 0;
    qreal offsetBottom = 0;
    qreal offsetLeft = 0;

    const qreal minDragHandleSpace = 4 * handleRadius + 2 * s_minSpacingBetweenHandles;
    const qreal minEdgeLength = qMin(selection->width(), selection->height());
    if (minEdgeLength < minDragHandleSpace) {
        offset = (minDragHandleSpace - minEdgeLength) / 2.0;
    } else {
        // Selection and handles are in global logical coordinates, including negative origins.
        offsetTop = top - screensRect.top() - handleRadius;
        offsetTop = (offsetTop >= 0) ? 0 : offsetTop;

        offsetRight = screensRect.right() - right - handleRadius + devicePixel;
        offsetRight = (offsetRight >= 0) ? 0 : offsetRight;

        offsetBottom = screensRect.bottom() - bottom - handleRadius + devicePixel;
        offsetBottom = (offsetBottom >= 0) ? 0 : offsetBottom;

        offsetLeft = left - screensRect.left() - handleRadius;
        offsetLeft = (offsetLeft >= 0) ? 0 : offsetLeft;
    }

    // top-left handle
    handlePositions[0] = QPointF{left - offset - offsetLeft, top - offset - offsetTop};
    // top-right handle
    handlePositions[1] = QPointF{right + offset + offsetRight, top - offset - offsetTop};
    // bottom-right handle
    handlePositions[2] = QPointF{right + offset + offsetRight, bottom + offset + offsetBottom};
    // bottom-left
    handlePositions[3] = QPointF{left - offset - offsetLeft, bottom + offset + offsetBottom};
    // top-center handle
    handlePositions[4] = QPointF{centerX, top - offset - offsetTop};
    // right-center handle
    handlePositions[5] = QPointF{right + offset + offsetRight, centerY};
    // bottom-center handle
    handlePositions[6] = QPointF{centerX, bottom + offset + offsetBottom};
    // left-center handle
    handlePositions[7] = QPointF{left - offset - offsetLeft, centerY};

    QPointF radiusOffset = {handleRadius, handleRadius};
    QRectF newHandlesRect = {handlePositions[0] - radiusOffset, // top left
                             handlePositions[2] + radiusOffset}; // bottom right
    if (handlesRect == newHandlesRect) {
        return;
    }
    handlesRect = newHandlesRect;
    Q_EMIT q->handlesRectChanged();
}

qreal SelectionEditorPrivate::dprRound(qreal value) const
{
    return G::dprRound(value, devicePixelRatio);
}

void SelectionEditorPrivate::handleArrowKey(QKeyEvent *event)
{
    if (disableArrowKeys) {
        return;
    }

    const auto key = static_cast<Qt::Key>(event->key());
    const auto modifiers = event->modifiers();
    const bool modifySize = modifiers & Qt::AltModifier;
    const qreal step = modifiers & Qt::ShiftModifier ? devicePixel : dprRound(s_magnifierLargeStep);
    QRectF selectionRect = selection->rectF();

    // The current event should override any previously pressed keys
    bool leftArrow = key == Qt::Key_Left || (pressedKeys.contains(Qt::Key_Left) && !pressedKeys.contains(Qt::Key_Right));
    bool rightArrow = key == Qt::Key_Right || (pressedKeys.contains(Qt::Key_Right) && !pressedKeys.contains(Qt::Key_Left));
    bool upArrow = key == Qt::Key_Up || (pressedKeys.contains(Qt::Key_Up) && !pressedKeys.contains(Qt::Key_Down));
    bool downArrow = key == Qt::Key_Down || (pressedKeys.contains(Qt::Key_Down) && !pressedKeys.contains(Qt::Key_Up));

    const bool brMag = modifySize || selection->width() == 0.0 || selection->height() == 0.0;
    auto magLocation = Location::None;

    if (leftArrow) {
        magLocation = Location::Left;
        if (modifySize) {
            selectionRect = G::rectAdjustedVisually(selectionRect, 0, 0, -step, 0);
        } else {
            selectionRect.translate(-step, 0);
        }
    }
    if (rightArrow) {
        magLocation = Location::Right;
        if (modifySize) {
            selectionRect = G::rectAdjustedVisually(selectionRect, 0, 0, step, 0);
        } else {
            selectionRect.translate(step, 0);
        }
    }
    if (upArrow) {
        if (magLocation == Location::Left) {
            magLocation = Location::TopLeft;
        } else if (magLocation == Location::Right) {
            magLocation = Location::TopRight;
        } else {
            magLocation = Location::Top;
        }
        if (modifySize) {
            selectionRect = G::rectAdjustedVisually(selectionRect, 0, 0, 0, -step);
        } else {
            selectionRect.translate(0, -step);
        }
    }
    if (downArrow) {
        if (magLocation == Location::Left) {
            magLocation = Location::BottomLeft;
        } else if (magLocation == Location::Right) {
            magLocation = Location::BottomRight;
        } else {
            magLocation = Location::Bottom;
        }
        if (modifySize) {
            selectionRect = G::rectAdjustedVisually(selectionRect, 0, 0, 0, step);
        } else {
            selectionRect.translate(0, step);
        }
    }
    setMagnifierLocation(brMag ? Location::BottomRight : magLocation);
    selection->setRect(modifySize ? selectionRect : G::rectBounded(selectionRect, screensRect));
}

// TODO: change cursor with pointerhandlers in qml?
void SelectionEditorPrivate::setMouseCursor(QQuickItem *item, const QPointF &pos)
{
    // Only a Region selection can be resized or moved; pressing a scoped selection draws anew.
    const auto mouseState = scope == SelectionEditor::Region ? mouseLocation(pos) : Location::Outside;
    if (mouseState == Location::Outside) {
        item->setCursor(Qt::CrossCursor);
    } else if (mouseState == Location::TopLeft || mouseState == Location::BottomRight) {
        item->setCursor(Qt::SizeFDiagCursor);
    } else if (mouseState == Location::TopRight || mouseState == Location::BottomLeft) {
        item->setCursor(Qt::SizeBDiagCursor);
    } else if (mouseState == Location::Top || mouseState == Location::Bottom) {
        item->setCursor(Qt::SizeVerCursor);
    } else if (mouseState == Location::Left || mouseState == Location::Right) {
        item->setCursor(Qt::SizeHorCursor);
    } else {
        item->setCursor(Qt::OpenHandCursor);
    }
}

SelectionEditor::Location SelectionEditorPrivate::mouseLocation(const QPointF &pos) const
{
    if (selection->isEmpty()) {
        return Location::Outside;
    }

    QRectF handleRect(-handleRadius, -handleRadius, handleRadius * 2, handleRadius * 2);
    if (G::ellipseContains(handleRect.translated(handlePositions[0]), pos)) {
        return Location::TopLeft;
    }
    if (G::ellipseContains(handleRect.translated(handlePositions[1]), pos)) {
        return Location::TopRight;
    }
    if (G::ellipseContains(handleRect.translated(handlePositions[2]), pos)) {
        return Location::BottomRight;
    }
    if (G::ellipseContains(handleRect.translated(handlePositions[3]), pos)) {
        return Location::BottomLeft;
    }
    if (G::ellipseContains(handleRect.translated(handlePositions[4]), pos)) {
        return Location::Top;
    }
    if (G::ellipseContains(handleRect.translated(handlePositions[5]), pos)) {
        return Location::Right;
    }
    if (G::ellipseContains(handleRect.translated(handlePositions[6]), pos)) {
        return Location::Bottom;
    }
    if (G::ellipseContains(handleRect.translated(handlePositions[7]), pos)) {
        return Location::Left;
    }

    const auto rect = selection->normalized();
    // Rectangle can be resized when border is dragged, if it's big enough
    if (rect.width() >= 100 && rect.height() >= 100) {
        if (rect.adjusted(0, -handleRadius, 0, -rect.height() + handleRadius).contains(pos)) {
            return Location::Top;
        }
        if (rect.adjusted(0, rect.height() - handleRadius, 0, handleRadius).contains(pos)) {
            return Location::Bottom;
        }
        if (rect.adjusted(-handleRadius, 0, -rect.width() + handleRadius, 0).contains(pos)) {
            return Location::Left;
        }
        if (rect.adjusted(rect.width() - handleRadius, 0, handleRadius, 0).contains(pos)) {
            return Location::Right;
        }
    }
    if (rect.contains(pos)) {
        return Location::Inside;
    }
    return Location::Outside;
}

QPointF SelectionEditorPrivate::determineInitialMouseOffset() const
{
    switch (dragLocation) {
    case Location::TopLeft:
        return mousePos - selection->rectF().topLeft();
    case Location::TopRight:
        return mousePos - selection->rectF().topRight();
    case Location::BottomRight:
        return mousePos - selection->rectF().bottomRight();
    case Location::BottomLeft:
        return mousePos - selection->rectF().bottomLeft();
    case Location::Top:
        return mousePos - QPointF(0, selection->rectF().top());
    case Location::Bottom:
        return mousePos - QPointF(0, selection->rectF().bottom());
    case Location::Left:
        return mousePos - QPointF(selection->rectF().left(), 0);
    case Location::Right:
        return mousePos - QPointF(selection->rectF().right(), 0);
    default:
        return {};
    }
}

// SelectionEditor =================================

SelectionEditor::SelectionEditor(QObject *parent)
    : QObject(parent)
    , d(new SelectionEditorPrivate(this))
{
    setObjectName(u"selectionEditor"_s);

    connect(d->selection.get(), &Selection::rectChanged, this, [this]() {
        d->updateHandlePositions();
    });
}

SelectionEditor *SelectionEditor::instance()
{
    return &privateSelectionEditorSelf()->self;
}

Selection *SelectionEditor::selection() const
{
    return d->selection.get();
}

qreal SelectionEditor::devicePixelRatio() const
{
    return d->devicePixelRatio;
}

QRectF SelectionEditor::screensRect() const
{
    return d->screensRect;
}

qreal SelectionEditor::screensWidth() const
{
    return d->screensRect.width();
}

qreal SelectionEditor::screensHeight() const
{
    return d->screensRect.height();
}

Location SelectionEditor::dragLocation() const
{
    return d->dragLocation;
}

QRectF SelectionEditor::handlesRect() const
{
    return d->handlesRect;
}

QPointF SelectionEditor::mousePosition() const
{
    return d->mousePos;
}

bool SelectionEditor::showMagnifier() const
{
    return d->showMagnifier;
}

Location SelectionEditor::magnifierLocation() const
{
    return d->magnifierLocation;
}

SelectionEditor::Scope SelectionEditor::scope() const
{
    return d->scope;
}

QString SelectionEditor::scopeLabel() const
{
    switch (d->scope) {
    case Region:
        return i18nc("@item capture scope", "Region");
    case Window:
        return i18nc("@item capture scope", "Window");
    case Monitor:
        return i18nc("@item capture scope", "Monitor");
    case AllScreens:
        return i18nc("@item capture scope", "All Screens");
    }
    return {};
}

void SelectionEditor::setFrozenCaptureState(const FrozenCaptureState &state)
{
    d->frozenCaptureState = state;
}

void SelectionEditor::forceReleaseCapture(const bool enabled) const
{
    d->forceReleaseCapture = enabled;
}

void SelectionEditor::framePresented()
{
    d->frameOpen = true;
    d->flushMotion();
}

bool SelectionEditor::acceptSelection(ExportManager::Actions actions)
{
    d->flushMotion();
    if (d->screensRect.isEmpty()) {
        return false;
    }

    QRectF selectionRect;
    if (d->scope == AllScreens) {
        selectionRect = d->screensRect;
    } else {
        selectionRect = d->selection->normalized();
    }
    if (selectionRect.isEmpty()) {
        return false;
    }
    if (d->scope == Region && Settings::rememberSelectionRect() == Settings::Always) {
        Settings::setSelectionRect(selectionRect.toAlignedRect());
    }

    Q_EMIT accepted(selectionRect, actions);
    return true;
}

void SelectionEditor::reset()
{
    const auto windows = CaptureWindow::instances();
    if (windows.empty()) [[unlikely]] {
        Log::warning() << "CaptureWindows were not created before calling SelectionEditor::reset(). This should not happen.";
        return;
    }
    qreal dpr = CaptureWindow::maxDevicePixelRatio();
    if (d->devicePixelRatio != dpr) {
        d->devicePixelRatio = dpr;
        d->devicePixel = 1 / dpr;
        Q_EMIT devicePixelRatioChanged();
    }

    QRectF rect;
    for (auto window : windows) {
        rect |= Geometry::mapFromPlatformRect(window->geometry(), dpr);
    }
    if (d->screensRect != rect) {
        d->screensRect = rect;
        Q_EMIT screensRectChanged();
    }
    d->clearInteraction();
    auto remember = Settings::rememberSelectionRect();
    if (remember == Settings::Never) {
        d->selection->setRect({});
    } else if (remember == Settings::Always) {
        auto selectionRect = Settings::selectionRect();
        if (selectionRect.width() < 0 || selectionRect.height() < 0) {
            selectionRect = {0, 0, 0, 0};
        }
        d->selection->setRect(selectionRect);
    }
    d->setScope(Region, d->selection->rectF());
}

bool SelectionEditor::eventFilter(QObject *watched, QEvent *event)
{
    if (const auto window = qobject_cast<CaptureWindow *>(watched)) {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseMove:
        case QEvent::Wheel:
            // While a decision is pending on the interactive overlay, the others stay inert.
            if (CaptureWindow::isInteractionHeld() && !window->isInteractive()) {
                event->accept();
                return true;
            }
            if (event->type() == QEvent::MouseButtonPress) {
                // A press on an overlay that is not interactive (entered mid-drag or while typing
                // elsewhere) moves the editor here before the press is delivered.
                window->claimInteraction();
            }
            break;
        default:
            break;
        }
        return false;
    }

    auto *item = qobject_cast<QQuickItem *>(watched);

    if (!item) {
        return false;
    }

    switch (event->type()) {
    case QEvent::KeyPress:
        keyPressEvent(item, static_cast<QKeyEvent *>(event));
        break;
    case QEvent::KeyRelease:
        keyReleaseEvent(item, static_cast<QKeyEvent *>(event));
        break;
    case QEvent::HoverMove:
        hoverMoveEvent(item, static_cast<QHoverEvent *>(event));
        break;
    case QEvent::MouseButtonPress:
        mousePressEvent(item, static_cast<QMouseEvent *>(event));
        break;
    case QEvent::MouseMove:
        mouseMoveEvent(item, static_cast<QMouseEvent *>(event));
        break;
    case QEvent::MouseButtonRelease:
        mouseReleaseEvent(item, static_cast<QMouseEvent *>(event));
        break;
    case QEvent::MouseButtonDblClick:
        mouseDoubleClickEvent(item, static_cast<QMouseEvent *>(event));
        break;
    default:
        break;
    }
    return false;
}

void SelectionEditor::keyPressEvent(QQuickItem *item, QKeyEvent *event)
{
    Q_UNUSED(item);
    // A pending decision owns the keyboard; the overlay must not accept or nudge behind it.
    if (CaptureWindow::isInteractionHeld()) {
        return;
    }
    d->flushMotion();
    d->pressedKeys.insert(event->keyCombination().key());
    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        // Enter finishes a transform or placement before it can accept the capture.
        if (const auto document = SpectacleCore::instance()->annotationDocument(); document && document->transformActive()) {
            document->commitSelectionTransform();
        } else if ((event->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier) {
            acceptSelection();
        }
        event->accept();
        break;
    case Qt::Key_Up:
    case Qt::Key_Right:
    case Qt::Key_Down:
    case Qt::Key_Left:
        d->handleArrowKey(event);
        d->setShowMagnifier(event->modifiers().testFlag(Qt::ShiftModifier));
        event->accept();
        break;
    case Qt::Key_Shift:
        d->setShowMagnifier(true);
        break;
    default:
        break;
    }
}

void SelectionEditor::keyReleaseEvent(QQuickItem *item, QKeyEvent *event)
{
    d->pressedKeys.remove(event->keyCombination().key());
    Q_UNUSED(item);
    switch (event->key()) {
    case Qt::Key_Return:
    case Qt::Key_Enter:
        event->accept();
        break;
    case Qt::Key_Up:
    case Qt::Key_Right:
    case Qt::Key_Down:
    case Qt::Key_Left:
        event->accept();
        break;
    case Qt::Key_Shift:
        d->setShowMagnifier(false);
        break;
    default:
        break;
    }
}

void SelectionEditor::hoverMoveEvent(QQuickItem *item, QHoverEvent *event)
{
    if (!item->window() || !item->window()->screen()) {
        return;
    }
    d->queueMotion(item, event->scenePosition());
}

void SelectionEditor::mousePressEvent(QQuickItem *item, QMouseEvent *event)
{
    if (!item->window() || !item->window()->screen()) {
        return;
    }

    if (event->source() == Qt::MouseEventNotSynthesized) {
        d->handleRadius = s_handleRadiusMouse;
    } else {
        d->handleRadius = s_handleRadiusTouch;
    }

    if (event->button() & (Qt::LeftButton | Qt::RightButton)) {
        if (!cropOwnsPointer()) {
            return;
        }
        d->flushMotion();
        auto scenePosition = G::dprRound(event->scenePosition(), item->window()->devicePixelRatio());
        d->mousePos = mapSceneToLogicalGlobalPoint(scenePosition, item);
        Q_EMIT mousePositionChanged();
        if (event->button() & Qt::RightButton) {
            // Shift+right belongs to the editor's layer move, even when it misses every layer.
            // A right-click during a crop drag must not change the scope under it.
            if (event->modifiers() == Qt::NoModifier && !d->pointerOwned) {
                d->cycleScope();
            }
            event->accept();
            return;
        }
        item->setFocus(true);
        d->pointerOwned = true;
        d->dragStarted = false;
        d->pressPos = d->mousePos;
        // A Window, Monitor or All Screens selection stays until the pointer actually moves, so a
        // click or double-click acts on it. A drag from it draws a new region.
        d->setDragLocation(d->scope == Region ? d->mouseLocation(d->mousePos) : Location::Outside);
        d->setMagnifierLocation(d->dragLocation);
        d->initialMouseOffset = d->determineInitialMouseOffset();
        d->disableArrowKeys = true;

        switch (d->dragLocation) {
        case Location::Outside:
            d->startPos = d->mousePos;
            break;
        case Location::Inside:
            d->startPos = d->mousePos;
            d->initialTopLeft = d->selection->rectF().topLeft();
            item->setCursor(Qt::ClosedHandCursor);
            break;
        case Location::Top:
        case Location::Left:
        case Location::TopLeft:
            d->startPos = d->selection->rectF().bottomRight();
            break;
        case Location::Bottom:
        case Location::Right:
        case Location::BottomRight:
            d->startPos = d->selection->rectF().topLeft();
            break;
        case Location::TopRight:
            d->startPos = d->selection->rectF().bottomLeft();
            break;
        case Location::BottomLeft:
            d->startPos = d->selection->rectF().topRight();
            break;
        default:
            break;
        }
    }
    event->accept();
}

void SelectionEditor::mouseMoveEvent(QQuickItem *item, QMouseEvent *event)
{
    if (!item->window() || !item->window()->screen()) {
        return;
    }
    d->queueMotion(item, event->scenePosition());
    event->accept();
}

void SelectionEditorPrivate::applyMotion(QQuickItem *item, const QPointF &position)
{
    // A stationary hover refresh must not steal the lens back from a keyboard nudge.
    const bool moved = position != mousePos;
    mousePos = position;
    Q_EMIT q->mousePositionChanged();
    if (dragLocation != Location::None) {
        if (!dragStarted) {
            if (position == pressPos) {
                return;
            }
            dragStarted = true;
            if (scope != SelectionEditor::Region) {
                setScope(SelectionEditor::Region, {});
            }
        }
        setMagnifierLocation(dragLocation);
    } else if (moved) {
        setMagnifierLocation(Location::FollowMouse);
    }
    switch (dragLocation) {
    case Location::None: {
        setMouseCursor(item, mousePos);
        break;
    }
    case Location::TopLeft:
    case Location::TopRight:
    case Location::BottomRight:
    case Location::BottomLeft: {
        const auto adjustedMousePos = mousePos - initialMouseOffset;
        const bool afterX = adjustedMousePos.x() >= startPos.x();
        const bool afterY = adjustedMousePos.y() >= startPos.y();
        selection->setRect(afterX ? startPos.x() : adjustedMousePos.x(),
                           afterY ? startPos.y() : adjustedMousePos.y(),
                           qAbs(adjustedMousePos.x() - startPos.x()) + (afterX ? devicePixel : 0),
                           qAbs(adjustedMousePos.y() - startPos.y()) + (afterY ? devicePixel : 0));
        break;
    }
    case Location::Outside: {
        selection->setRect(qMin(mousePos.x(), startPos.x()),
                           qMin(mousePos.y(), startPos.y()),
                           qAbs(mousePos.x() - startPos.x()) + devicePixel,
                           qAbs(mousePos.y() - startPos.y()) + devicePixel);
        break;
    }
    case Location::Top:
    case Location::Bottom: {
        const auto adjustedMousePos = mousePos - initialMouseOffset;
        const bool afterY = adjustedMousePos.y() >= startPos.y();
        selection->setRect(selection->x(),
                           afterY ? startPos.y() : adjustedMousePos.y(),
                           selection->width(),
                           qAbs(adjustedMousePos.y() - startPos.y()) + (afterY ? devicePixel : 0));
        break;
    }
    case Location::Right:
    case Location::Left: {
        const auto adjustedMousePos = mousePos - initialMouseOffset;
        const bool afterX = adjustedMousePos.x() >= startPos.x();
        selection->setRect(afterX ? startPos.x() : adjustedMousePos.x(),
                           selection->y(),
                           qAbs(adjustedMousePos.x() - startPos.x()) + (afterX ? devicePixel : 0),
                           selection->height());
        break;
    }
    case Location::Inside: {
        QRectF newRect(mousePos - startPos + initialTopLeft, selection->sizeF());
        selection->setRect(G::rectBounded(newRect, screensRect));
        break;
    }
    default:
        break;
    }
}

void SelectionEditor::mouseReleaseEvent(QQuickItem *item, QMouseEvent *event)
{
    d->flushMotion();
    if (!d->pointerOwned || event->button() != Qt::LeftButton) {
        return;
    }
    if (d->dragLocation != Location::None && item->window()) {
        // The release carries the true end of the drag; a click without motion stays a click.
        const auto scenePosition = G::dprRound(event->scenePosition(), item->window()->devicePixelRatio());
        const auto position = mapSceneToLogicalGlobalPoint(scenePosition, item);
        if (position != d->mousePos) {
            d->applyMotion(item, position);
        }
    }
    const auto releasedLocation = d->dragLocation;
    const bool dragged = d->dragStarted;
    d->pointerOwned = false;
    d->dragStarted = false;
    d->disableArrowKeys = false;
    d->setDragLocation(Location::None);
    d->setMagnifierLocation(Location::FollowMouse);
    d->initialMouseOffset = {};
    if (releasedLocation == Location::Outside && dragged && (Settings::useReleaseToCapture() || d->forceReleaseCapture)) {
        acceptSelection();
    } else if (releasedLocation == Location::Inside) {
        item->setCursor(Qt::OpenHandCursor);
    }
    event->accept();
}

void SelectionEditor::mouseDoubleClickEvent(QQuickItem *item, QMouseEvent *event)
{
    d->flushMotion();
    if (event->button() != Qt::LeftButton || !item->window() || !cropOwnsPointer()) {
        return;
    }
    const auto scenePosition = G::dprRound(event->scenePosition(), item->window()->devicePixelRatio());
    const auto position = mapSceneToLogicalGlobalPoint(scenePosition, item);
    if (d->selection->contains(position)) {
        acceptSelection();
    }
    d->setMagnifierLocation(Location::FollowMouse);
    event->accept();
}

#include <moc_SelectionEditor.cpp>
