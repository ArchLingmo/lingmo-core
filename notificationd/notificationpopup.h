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

#ifndef NOTIFICATIONPOPUP_H
#define NOTIFICATIONPOPUP_H

#include <QQuickView>

class NotificationPopup : public QQuickView
{
    Q_OBJECT

public:
    explicit NotificationPopup(QQuickView *parent = nullptr);

    bool eventFilter(QObject *object, QEvent *event) override;

    // Popups never take focus, except to type an inline reply
    Q_INVOKABLE void takeFocus();

    // Where main.qml stacks this popup (top left corner, global coordinates)
    Q_INVOKABLE void place(int x, int y);

private:
    void updateLayerPlacement();

    bool m_layerShell = false;
    QPoint m_target;
};

#endif // NOTIFICATIONPOPUP_H
