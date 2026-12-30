#pragma once

#include "monitor_utils.h"
#include <algorithm>
#include <cstdlib>

// Absolute, physical desktop pixels. The right and bottom edges are exclusive.
// Shrink odd dimensions inwards: never encode pixels outside the selection.
inline MonitorBounds regionFromDrag(POINT anchor, POINT tip, const RECT& monitor) {
    const LONG x = std::clamp(tip.x, monitor.left, monitor.right);
    const LONG y = std::clamp(tip.y, monitor.top, monitor.bottom);
    return {static_cast<int>(std::min(anchor.x, x)), static_cast<int>(std::min(anchor.y, y)),
            static_cast<int>(std::abs(anchor.x - x) & ~1L),
            static_cast<int>(std::abs(anchor.y - y) & ~1L)};
}

inline bool validRegion(const MonitorBounds& area, const RECT& monitor) {
    return area.width >= 32 && area.height >= 32 && !(area.width & 1) && !(area.height & 1)
        && area.x >= monitor.left && area.y >= monitor.top
        && int64_t(area.x) + area.width <= monitor.right
        && int64_t(area.y) + area.height <= monitor.bottom;
}

int selectCaptureRegion(const wchar_t* hint);
