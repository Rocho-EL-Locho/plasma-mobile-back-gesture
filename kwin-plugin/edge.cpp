// SPDX-License-Identifier: GPL-2.0-or-later
//
// Rules and values from AOSP main, SystemUI EdgeBackGestureHandler.onMotionEvent():
//   - start in the outer 30 dp (config_backGestureInset), not in the bottom 48 dp
//   - recognised as soon as dx > dy and dx > 6 dp (touch slop 8 dp x BACK_GESTURE_SLOP_MULTIPLIER 0.75)
//   - given up when dy > dx and dy > 6 dp, after 250 ms (gestures.back_timeout) or with a second finger
// Deviation: Android's per-app exclusion zones (systemGestureExclusionRects) do not exist under Wayland.
#include "edge.h"

#include "kwin/core/output.h"
#include "kwin/touch_input.h"
#include "kwin/workspace.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>

#include <cmath>

using namespace std::chrono_literals;

namespace KWin
{

// Pixel 6 defaults (keep in sync with src/back-gesture)
static constexpr qreal DENSITY = 2.625; // Android density of the Pixel 6 (420 dpi): panel pixels per dp
static constexpr qreal EDGE = 30 * DENSITY;
static constexpr qreal BOTTOM_FREE = 48 * DENSITY;
static constexpr qreal SLOP = 21 * 0.75; // getScaledTouchSlop() = 8 dp rounded
static constexpr auto LONG_PRESS = 250ms;

static const QString SERVICE = QStringLiteral("org.oriole.BackGesture");

// Same place as KWin's own edges: behind the lock screen, before everything else
Edge::Edge()
    : InputEventFilter(InputFilterOrder::ScreenEdge)
{
    // Without the service a captured swipe would have no effect, so the edge belongs entirely to the app.
    auto watcher = new QDBusServiceWatcher(SERVICE, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this](const QString &, const QString &, const QString &newOwner) {
        m_service = !newOwner.isEmpty();
    });
    const auto query = QDBusConnection::sessionBus().interface()->asyncCall(QStringLiteral("NameHasOwner"), SERVICE);
    connect(new QDBusPendingCallWatcher(query, this), &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
        const QDBusPendingReply<bool> reply = *w;
        m_service = m_service || (reply.isValid() && reply.value());
        w->deleteLater();
    });
    input()->installInputEventFilter(this);
}

bool Edge::touchDown(TouchDownEvent *event)
{
    if (input()->touch()->touchPointCount() == 1) {
        // First finger. Discard remains of a gesture whose end an earlier filter swallowed (lock in the middle of a swipe).
        finish(QStringLiteral("Cancel"));
    } else if (m_state == State::Captured) {
        m_swallowed.insert(event->id);
        return true;
    } else {
        finish({}); // second finger before recognition: no back
        return false;
    }

    const LogicalOutput *output = workspace()->outputAt(event->pos);
    if (!m_service || !output) {
        return false;
    }
    m_screen = output->geometryF();
    m_scale = output->scale();
    const QPointF p = panel(event->pos);
    const qreal width = m_screen.width() * m_scale, height = m_screen.height() * m_scale;
    m_left = p.x() < EDGE;
    if ((m_left || p.x() >= width - EDGE) && p.y() < height - BOTTOM_FREE) {
        m_state = State::Candidate;
        m_finger = event->id;
        m_start = p;
        m_begin = event->time;
    }
    return false;
}

bool Edge::touchMotion(TouchMotionEvent *event)
{
    if (m_state == State::Off) {
        return false;
    }
    const QPointF p = panel(event->pos);
    if (m_state == State::Candidate) {
        if (event->id != m_finger) {
            return false;
        }
        const qreal dx = std::abs(p.x() - m_start.x()), dy = std::abs(p.y() - m_start.y());
        if (event->time - m_begin > LONG_PRESS || (dy > dx && dy > SLOP)) {
            finish({});
            return false;
        }
        if (dx <= dy || dx <= SLOP) {
            return false;
        }
        capture();
    }
    if (event->id == m_finger) {
        report(QStringLiteral("Moved"), {p.x(), p.y()});
    }
    return true;
}

bool Edge::touchUp(TouchUpEvent *event)
{
    if (m_state != State::Captured) {
        finish({});
        return false;
    }
    m_swallowed.remove(event->id);
    if (event->id == m_finger) {
        m_finger.reset();
        report(QStringLiteral("Up"));
    }
    if (m_swallowed.isEmpty()) {
        finish({});
    }
    return true;
}

bool Edge::touchCancel()
{
    if (!m_ownCancel) {
        finish(QStringLiteral("Cancel"));
    }
    return false;
}

bool Edge::touchFrame()
{
    return m_state == State::Captured;
}

// Android's pilferPointers(): The app gets a cancel (wl_touch.cancel), everything else stays here. KWin does the same
// for the three-finger gestures (GlobalShortcutFilter::touchDown).
void Edge::capture()
{
    m_ownCancel = true;
    input()->processFilters(&InputEventFilter::touchCancel);
    m_ownCancel = false;
    // KWin's filter for window decorations knows no cancel and would otherwise hold the finger forever
    input()->touch()->setDecorationPressId(-1);

    m_state = State::Captured;
    m_swallowed = {*m_finger};
    report(QStringLiteral("Begin"), {m_left, m_start.x(), m_start.y(), m_screen.width() * m_scale, m_screen.height() * m_scale});
}

void Edge::finish(const QString &message)
{
    if (m_state == State::Captured && m_finger && !message.isEmpty()) {
        report(message);
    }
    m_state = State::Off;
    m_finger.reset();
    m_swallowed.clear();
}

QPointF Edge::panel(const QPointF &pos) const
{
    return (pos - m_screen.topLeft()) * m_scale;
}

// Addressed only to the service, without waiting for a reply: KWin must never block here
void Edge::report(const QString &name, const QVariantList &values)
{
    QDBusMessage message = QDBusMessage::createTargetedSignal(SERVICE, QStringLiteral("/org/oriole/BackGestureEdge"),
                                                              QStringLiteral("org.oriole.BackGestureEdge"), name);
    message.setArguments(values);
    QDBusConnection::sessionBus().send(message);
}

} // namespace KWin

#include "moc_edge.cpp"
