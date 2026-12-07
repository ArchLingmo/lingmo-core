/*
 * Copyright (C) 2023-2024 LingmoOS Team.
 *
 * Author:     Kate Leet <kate@lingmoos.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "notificationwindow.h"
#include "notificationsmodel.h"
#include "historymodel.h"

#include <QQmlContext>

#include <KWindowSystem>
#include <KX11Extras>
#include <KWindowEffects>
#include <NETWM>

#ifdef HAVE_LAYERSHELLQT
#include <LayerShellQt/Window>
#endif

NotificationWindow::NotificationWindow(QQuickView *parent)
    : QQuickView(parent)
{
    installEventFilter(this);

#ifdef HAVE_LAYERSHELLQT
    if (KWindowSystem::isPlatformWayland()) {
        // Wayland: a Qt::Popup is an xdg_popup, which needs a parent surface that
        // just got input; this process has none (the bell is in the status bar),
        // so it never showed. A layer surface on the right edge instead, below
        // the bar (which keeps its exclusive zone); closed by Escape or when it
        // loses focus.
        m_layerShell = true;
        setFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
        auto *layer = LayerShellQt::Window::get(this);
        layer->setScope(QStringLiteral("lingmo-notification-center"));
        layer->setLayer(LayerShellQt::Window::LayerOverlay);
        layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
        layer->setActivateOnShow(true);
        layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop
                                                        | LayerShellQt::Window::AnchorBottom
                                                        | LayerShellQt::Window::AnchorRight));
        layer->setMargins(QMargins(0, 6, 6, 6));
        layer->setExclusiveZone(0);
        connect(this, &QWindow::activeChanged, this, &NotificationWindow::activeChanged);
    } else
#endif
    setFlags(Qt::Popup);
    setResizeMode(QQuickView::SizeRootObjectToView);
    setColor(Qt::transparent);

    rootContext()->setContextProperty("NotificationDialog", this);
    rootContext()->setContextProperty("notificationsModel", NotificationsModel::self());
    rootContext()->setContextProperty("historyModel", HistoryModel::self());

    // KWindowEffects::slideWindow(winId(), KWindowEffects::RightEdge);
    setSource(QUrl("qrc:/qml/NotificationWindow.qml"));
    setVisible(false);
}

void NotificationWindow::open()
{
    if (m_layerShell) {
        // The bell toggles it: the bar takes no focus, so a click there doesn't
        // close it by itself. A click that did take focus away already hid it;
        // that click also means close, not reopen
        if (isVisible()) {
            m_wasActive = false;
            QQuickView::setVisible(false);
            return;
        }
        if (m_hiddenByFocus.isValid() && m_hiddenByFocus.elapsed() < 400) {
            m_hiddenByFocus.invalidate();
            return;
        }
        m_wasActive = false;
        setVisible(true);
        requestActivate();
        return;
    }

    setVisible(true);
    setMouseGrabEnabled(true);
    setKeyboardGrabEnabled(true);
}

void NotificationWindow::activeChanged()
{
    if (isActive()) {
        m_wasActive = true;
        return;
    }
    if (m_wasActive && isVisible()) {
        m_wasActive = false;
        m_hiddenByFocus.start();
        QQuickView::setVisible(false);
    }
}

bool NotificationWindow::eventFilter(QObject *object, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        if (QWindow *w = qobject_cast<QWindow*>(object)) {
            if (!w->geometry().contains(static_cast<QMouseEvent*>(event)->globalPos())) {
                QQuickView::setVisible(false);
            }
        }
    } else if (event->type() == QEvent::KeyPress) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent*>(event);
        if (keyEvent->key() == Qt::Key_Escape) {
            QQuickView::setVisible(false);
        }
    } else if (event->type() == QEvent::Show) {
        if (KWindowSystem::isPlatformX11())
            KX11Extras::setState(winId(), NET::SkipTaskbar | NET::SkipPager | NET::SkipSwitcher);
        HistoryModel::self()->updateTime();
    } else if (event->type() == QEvent::Hide && !m_layerShell) {
        setMouseGrabEnabled(false);
        setKeyboardGrabEnabled(false);
    }

    return QObject::eventFilter(object, event);
}
