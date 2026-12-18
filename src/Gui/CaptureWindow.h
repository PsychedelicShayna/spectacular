/* This file is part of Spectacle, the KDE screenshot utility
 * SPDX-FileCopyrightText: 2015 Boudhayan Gupta <bgupta@kde.org>
 * SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include "Gui/SpectacleWindow.h"

class CaptureWindowPrivate;
class QDialog;

/**
 * The window class used for fullscreen capture UIs.
 */
class CaptureWindow : public SpectacleWindow
{
    Q_OBJECT
    Q_PROPERTY(QScreen *screenToFollow READ screenToFollow NOTIFY screenToFollowChanged FINAL)
    Q_PROPERTY(QPointF documentOrigin READ documentOrigin CONSTANT FINAL)
    Q_PROPERTY(qreal maxDevicePixelRatio READ maxDevicePixelRatio NOTIFY maxDevicePixelRatioChanged FINAL)
    Q_PROPERTY(QList<CaptureWindow *> captureWindows READ instances CONSTANT FINAL)
    /// Whether this overlay carries the editor, toolbars and keyboard focus. Exactly one
    /// overlay does: the one the pointer last entered with no button held.
    Q_PROPERTY(bool interactive READ isInteractive NOTIFY interactiveChanged FINAL)
    /// True while another window of this application, such as a dialog or a menu, has the
    /// keyboard. Overlay shortcuts must not act on keys typed there.
    Q_PROPERTY(bool keyboardElsewhere READ isKeyboardElsewhere NOTIFY keyboardElsewhereChanged FINAL)

public:
    enum Mode {
        Image,
        Video,
    };

    using UniquePointer = std::unique_ptr<CaptureWindow, void (*)(CaptureWindow *)>;

    static UniquePointer makeUnique(Mode mode, QScreen *screen, QQmlEngine *engine, const QPointF &documentOrigin);

    static QList<CaptureWindow *> instances();

    QScreen *screenToFollow() const;
    QPointF documentOrigin() const { return m_documentOrigin; }
    static void focusInteractive();

    static qreal maxDevicePixelRatio();

    bool isInteractive() const;
    // Makes this overlay the one carrying the editor, e.g. when it is clicked while another has it.
    void claimInteraction();

    /// While held, the interactive overlay keeps the editor and the other overlays ignore
    /// pointer input. Used while a decision is pending on the interactive overlay.
    Q_INVOKABLE void holdInteraction(bool held);
    static bool isInteractionHeld();

    static bool isKeyboardElsewhere();

    /// On X11 the overlays bypass the window manager, so a dialog opened from them would
    /// appear underneath. Hides the overlays until @p dialog finishes, then shows them again
    /// with the selection and annotations as they were.
    static void suspendForDialog(QDialog *dialog);
    /// While suspended, the overlays stay hidden until the dialog closes.
    static bool isSuspendedForDialog();

public Q_SLOTS:
    bool accept();
    void cancel();
    void save() override;
    void saveAs() override;
    void copyImage() override;
    void copyLocation() override;

Q_SIGNALS:
    void screenToFollowChanged();
    void maxDevicePixelRatioChanged();
    void allExposed();
    void interactiveChanged();
    void keyboardElsewhereChanged();

protected:
    void exposeEvent(QExposeEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void showEvent(QShowEvent *event) override;
    bool event(QEvent *event) override;

private:
    explicit CaptureWindow(Mode mode, QScreen *screen, QQmlEngine *engine, const QPointF &documentOrigin);
    ~CaptureWindow();

    void setMode(CaptureWindow::Mode mode);
    void syncGeometryWithScreen();
    void focusIfInteractive();
    static void setInteractiveWindow(CaptureWindow *window);
    static bool isEditingText();
    static void handOverToPointerScreen();
    static void onFocusWindowChanged(QWindow *focusWindow);
    static void recoverKeyboardFocus();

    QPointer<QScreen> m_screenToFollow;
    const QPointF m_documentOrigin;
    static QList<CaptureWindow *> s_captureWindowInstances;
    static qreal s_maxDevicePixelRatio;
    static CaptureWindow *s_interactiveWindow;
    static bool s_interactionHeld;
    static int s_focusRecoveries;
};
