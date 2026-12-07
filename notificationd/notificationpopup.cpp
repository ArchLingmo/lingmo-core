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

#include "notificationpopup.h"

#include <QQmlContext>

#include <KWindowSystem>
#include <KX11Extras>
#include <KWindowEffects>
#include <NETWM>

#include <QScreen>

#ifdef HAVE_LAYERSHELLQT
#include <LayerShellQt/Window>
#endif

NotificationPopup::NotificationPopup(QQuickView *parent)
    : QQuickView(parent)
{
    installEventFilter(this);

    setResizeMode(QQuickView::SizeRootObjectToView);
    setColor(Qt::transparent);

#ifdef HAVE_LAYERSHELLQT
    if (KWindowSystem::isPlatformWayland()) {
        // Wayland ignores where a normal window asks to be (KWin centred the
        // popups): a layer surface in the top right corner, placed by margins
        // from where main.qml stacks the popups (place(); x/y can't be used,
        // QtWayland resets them to 0,0 once the surface is configured)
        m_layerShell = true;
        auto *layer = LayerShellQt::Window::get(this);
        layer->setScope(QStringLiteral("lingmo-notification"));
        layer->setLayer(LayerShellQt::Window::LayerOverlay);
        layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
        layer->setAnchors(LayerShellQt::Window::Anchors(LayerShellQt::Window::AnchorTop
                                                        | LayerShellQt::Window::AnchorRight));
        layer->setExclusiveZone(0);
        connect(this, &QWindow::widthChanged, this, &NotificationPopup::updateLayerPlacement);
        connect(this, &QWindow::screenChanged, this, &NotificationPopup::updateLayerPlacement);
    }
#endif
}

void NotificationPopup::place(int x, int y)
{
    m_target = QPoint(x, y);
    if (m_layerShell)
        updateLayerPlacement();
    else
        setPosition(x, y);
}

void NotificationPopup::updateLayerPlacement()
{
#ifdef HAVE_LAYERSHELLQT
    auto *layer = LayerShellQt::Window::get(this);
    if (!layer || !screen())
        return;
    // The compositor already keeps the surface out of the bar's exclusive zone,
    // and main.qml measures from the available area: from the top of that area
    const QRect s = screen()->availableGeometry();
    layer->setMargins(QMargins(0, qMax(0, m_target.y() - s.top()),
                               qMax(0, s.right() + 1 - m_target.x() - width()), 0));
#endif
}

void NotificationPopup::takeFocus()
{
    setFlag(Qt::WindowDoesNotAcceptFocus, false);
#ifdef HAVE_LAYERSHELLQT
    if (m_layerShell) {
        LayerShellQt::Window::get(this)->setKeyboardInteractivity(
            LayerShellQt::Window::KeyboardInteractivityOnDemand);
        requestActivate();
        return;
    }
#endif
    // As a pager would: KWin gives focus to the popup even though the user's
    // window is active
    KX11Extras::forceActiveWindow(winId());
    requestActivate();
}

bool NotificationPopup::eventFilter(QObject *object, QEvent *event)
{
    if (event->type() == QEvent::Show && KWindowSystem::isPlatformX11()) {
        KX11Extras::setState(winId(), NET::SkipTaskbar | NET::SkipPager | NET::SkipSwitcher);
    }

    return QObject::eventFilter(object, event);
}
