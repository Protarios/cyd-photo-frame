#ifndef TOUCH_HANDLER_H
#define TOUCH_HANDLER_H
#include "config/config.h"

namespace MenuHold {
constexpr unsigned durations[] = {1500, 3000, 5000, 10000};
constexpr const char *labels[] = {"1.5s", "3s", "5s", "10s"};
constexpr unsigned count = sizeof(durations) / sizeof(durations[0]);
inline int index(unsigned ms) {
    for (unsigned i = 0; i < count; ++i) if (durations[i] == ms) return i;
    return -1;
}
}

enum class TouchZone {
    NONE,
    TOP_LEFT,
    TOP_CENTER,
    TOP_RIGHT,
    MID_LEFT,
    MID_CENTER_DOWN,
    MID_CENTER,
    MID_RIGHT,
    BOTTOM_LEFT,
    BOTTOM_CENTER,
    BOTTOM_RIGHT,
    LONG_PRESS_TOP_LEFT,
    LONG_PRESS_BOTTOM_LEFT,
    LONG_PRESS_MID_LEFT,
    LONG_PRESS_MID_RIGHT,
    LONG_PRESS_MID_CENTER
};

class TouchHandler {
public:
    unsigned menuHoldMs() const { return m_menuHoldMs; }
    void setMenuHoldMs(unsigned ms) {
        m_menuHoldMs = MenuHold::index(ms) >= 0 ? ms : DEFAULT_MENU_HOLD_MS;
    }
    TouchHandler(int displayWidth, int displayHeight, unsigned long debounceMs = 300);
    
    TouchZone processTouch(bool isTouched, int rawX, int rawY, unsigned long currentTimeMs);
    void mapCoordinates(int rawX, int rawY, int& pixelX, int& pixelY, bool isCapacitive);
    void setOrientation(int orientation) {
        m_orientation = orientation;
        int maxDim = m_displayWidth > m_displayHeight ? m_displayWidth : m_displayHeight;
        int minDim = m_displayWidth < m_displayHeight ? m_displayWidth : m_displayHeight;
        if (orientation == 0 || orientation == 2) {
            m_displayWidth = minDim;
            m_displayHeight = maxDim;
        } else {
            m_displayWidth = maxDim;
            m_displayHeight = minDim;
        }
    }

private:
    unsigned m_menuHoldMs = DEFAULT_MENU_HOLD_MS;
    int m_displayWidth;
    int m_displayHeight;
    unsigned long m_debounceMs;
    unsigned long m_lastTapTimeMs;
    int m_orientation = 1;
    
    bool m_wasTouched = false;
    unsigned long m_touchStartTimeMs = 0;
    TouchZone m_touchStartZone = TouchZone::NONE;
    bool m_longPressTriggered = false;
};

#endif // TOUCH_HANDLER_H
