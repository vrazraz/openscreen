#include "capture_region.h"
#include <climits>

int main() {
    const RECT monitor{-1920, -120, 0, 960};
    const auto a = regionFromDrag({-800, 600}, {-1301, 199}, monitor);
    if (a.x != -1301 || a.y != 199 || a.width != 500 || a.height != 400) return 1;
    if (!validRegion(a, monitor)) return 2;
    const auto b = regionFromDrag({-320, 400}, {500, 1200}, monitor);
    if (b.width != 320 || b.height != 560 || !validRegion(b, monitor)) return 3;
    if (validRegion({-120, 100, 122, 180}, monitor)) return 4;
    if (validRegion({-1920, -120, 0, 0}, monitor)) return 5;
    if (validRegion({-1920, -120, 33, 32}, monitor)) return 6;
    if (validRegion({INT_MAX, 0, 100, 100}, monitor)) return 7;
    if (validRegion({-1920, -121, 64, 64}, monitor)) return 8;
    if (!validRegion({-1920, -120, 1920, 1080}, monitor)) return 9;
    return 0;
}
