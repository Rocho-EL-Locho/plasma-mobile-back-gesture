// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "kwin/input.h"
#include "kwin/input_event.h"
#include "kwin/plugin.h"

#include <QPointF>
#include <QRectF>
#include <QSet>
#include <QVariantList>

namespace KWin
{

/**
 * Back gesture like Android's EdgeBackGestureHandler: A touch at the left or right edge first goes to the app. Only
 * when it turns out to be a horizontal swipe does KWin cancel it there (Android's pilferPointers) and report the rest
 * to the plasma-mobile-back-gesture service, which does the arrow, haptics and KEY_BACK.
 */
class Edge : public Plugin, public InputEventFilter
{
    Q_OBJECT

public:
    Edge();

    bool touchDown(TouchDownEvent *event) override;
    bool touchMotion(TouchMotionEvent *event) override;
    bool touchUp(TouchUpEvent *event) override;
    bool touchCancel() override;
    bool touchFrame() override;

private:
    enum class State {
        Off, // no gesture, everything goes to the app
        Candidate, // touched down at the edge, the app still sees the touch
        Captured, // swipe recognised, the app sees nothing until all fingers are gone
    };

    void capture();
    void finish(const QString &message);
    QPointF panel(const QPointF &pos) const;
    void report(const QString &name, const QVariantList &values = {});

    State m_state = State::Off;
    bool m_service = false; // plasma-mobile-back-gesture is running
    bool m_ownCancel = false;
    bool m_left = false;
    std::optional<qint32> m_finger; // finger of the gesture
    QSet<qint32> m_swallowed; // fingers the app does not see
    QPointF m_start; // panel pixels
    std::chrono::microseconds m_begin{0};
    QRectF m_screen; // screen in logical pixels
    qreal m_scale = 1;
};

} // namespace KWin
