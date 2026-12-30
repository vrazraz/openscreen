#include "capture_region.h"

#include <iostream>
#include <string>

namespace {
constexpr COLORREF key = RGB(1, 2, 3);
struct Picker {
    const wchar_t* hint;
    HMONITOR monitor = nullptr;
    MONITORINFO info{sizeof(MONITORINFO)};
    POINT anchor{};
    MonitorBounds area{};
    bool accepted = false;
};

void draw(HWND hwnd, Picker& p) {
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(hwnd, &paint);
    // Repaint only the invalid rectangle. Colour-keyed pixels reveal the live desktop.
    const int w = paint.rcPaint.right - paint.rcPaint.left;
    const int h = paint.rcPaint.bottom - paint.rcPaint.top;
    if (w <= 0 || h <= 0) { EndPaint(hwnd, &paint); return; }
    HDC back = CreateCompatibleDC(dc);
    HBITMAP bits = CreateCompatibleBitmap(dc, w, h);
    HGDIOBJ old = SelectObject(back, bits);
    SetViewportOrgEx(back, -paint.rcPaint.left, -paint.rcPaint.top, nullptr);
    FillRect(back, &paint.rcPaint, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    POINT origin{};
    ClientToScreen(hwnd, &origin);
    RECT work = p.info.rcWork;
    OffsetRect(&work, -origin.x, -origin.y);
    std::wstring text = p.hint;
    const auto& a = p.area;
    const int unit = std::max(1, MulDiv(1, GetDpiForWindow(hwnd), 96));
    int cx = (work.left + work.right) / 2;
    int cy = work.top + 54 * unit;
    if (p.monitor && a.width > 0 && a.height > 0) {
        RECT box{a.x - origin.x, a.y - origin.y, a.x + a.width - origin.x, a.y + a.height - origin.y};
        const auto brush = static_cast<HBRUSH>(GetStockObject(DC_BRUSH));
        SetDCBrushColor(back, key);
        FillRect(back, &box, brush);
        SetDCBrushColor(back, validRegion(a, p.info.rcMonitor) ? RGB(50, 238, 192) : RGB(255, 127, 94));
        for (int i = 0; i < 3 * unit; ++i) {
            InflateRect(&box, 1, 1);
            FrameRect(back, &box, brush);
        }
        text = std::to_wstring(a.width) + L" × " + std::to_wstring(a.height);
        if (!validRegion(a, p.info.rcMonitor)) text += L"  (min 32 × 32)";
        cx = (box.left + box.right) / 2;
        cy = box.top - 26 * unit;
        if (cy < work.top + 20 * unit) cy = box.bottom + 26 * unit;
    }
    HFONT font = CreateFontW(-MulDiv(18, GetDpiForWindow(hwnd), 96), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
        DEFAULT_PITCH, L"Segoe UI");
    HGDIOBJ originalFont = SelectObject(back, font);
    SIZE size{};
    GetTextExtentPoint32W(back, text.c_str(), static_cast<int>(text.size()), &size);
    int pad = size.cx / 2 + 18 * unit;
    cx = std::max<int>(work.left + pad, std::min<int>(cx, work.right - pad));
    cy = std::max<int>(work.top + 20 * unit, std::min<int>(cy, work.bottom - 20 * unit));
    RECT label{cx - pad, cy - 20 * unit, cx + pad, cy + 20 * unit};
    SelectObject(back, GetStockObject(DC_BRUSH));
    SetDCBrushColor(back, RGB(19, 29, 48));
    SelectObject(back, GetStockObject(NULL_PEN));
    RoundRect(back, label.left, label.top, label.right, label.bottom, 14 * unit, 14 * unit);
    SetBkMode(back, TRANSPARENT);
    SetTextColor(back, RGB(255, 255, 255));
    DrawTextW(back, text.c_str(), -1, &label, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    BitBlt(dc, paint.rcPaint.left, paint.rcPaint.top, w, h, back,
           paint.rcPaint.left, paint.rcPaint.top, SRCCOPY);
    SelectObject(back, originalFont);
    DeleteObject(font);
    SelectObject(back, old);
    DeleteObject(bits);
    DeleteDC(back);
    EndPaint(hwnd, &paint);
}

LRESULT CALLBACK pickerProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto create = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    auto p = reinterpret_cast<Picker*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!p) return DefWindowProcW(hwnd, msg, wp, lp);
    POINT pt{};
    switch (msg) {
    case WM_PAINT: draw(hwnd, *p); return 0;
    case WM_LBUTTONDOWN:
        GetCursorPos(&pt);
        p->monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONULL);
        if (!p->monitor || !GetMonitorInfoW(p->monitor, &p->info)) { PostQuitMessage(1); return 0; }
        p->anchor = pt;
        SetCapture(hwnd);
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONUP:
        if (!p->monitor) return 0;
        GetCursorPos(&pt);
        // Include the last pixel when the pointer reaches the desktop edge.
        if (pt.x == p->info.rcMonitor.right - 1) ++pt.x;
        if (pt.y == p->info.rcMonitor.bottom - 1) ++pt.y;
        p->area = regionFromDrag(p->anchor, pt, p->info.rcMonitor);
        if (msg == WM_LBUTTONUP) {
            p->accepted = validRegion(p->area, p->info.rcMonitor);
            PostQuitMessage(0);
        } else {
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;
    case WM_KEYDOWN:
        if (wp != VK_ESCAPE) break;
        [[fallthrough]];
    case WM_RBUTTONDOWN:
    case WM_CANCELMODE:
    case WM_KILLFOCUS:
    case WM_DISPLAYCHANGE:
    case WM_CAPTURECHANGED:
        PostQuitMessage(0);
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
} // namespace

int selectCaptureRegion(const wchar_t* hint) {
    Picker picker{hint};
    POINT pt{};
    GetCursorPos(&pt);
    if (!GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY), &picker.info)) return 1;
    WNDCLASSW wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpfnWndProc = pickerProc;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32515)); // IDC_CROSS
    wc.lpszClassName = L"OpenScreenRegionPicker";
    if (!RegisterClassW(&wc)) return 1;
    HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_APPWINDOW,
        wc.lpszClassName, L"OpenScreen Area", WS_POPUP,
        GetSystemMetrics(SM_XVIRTUALSCREEN), GetSystemMetrics(SM_YVIRTUALSCREEN),
        GetSystemMetrics(SM_CXVIRTUALSCREEN), GetSystemMetrics(SM_CYVIRTUALSCREEN),
        nullptr, nullptr, wc.hInstance, &picker);
    if (!hwnd || !SetLayeredWindowAttributes(hwnd, key, 168, LWA_COLORKEY | LWA_ALPHA)) return 1;
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    DestroyWindow(hwnd);
    if (msg.wParam != 0) return 1;
    if (picker.accepted) {
        const auto& a = picker.area;
        std::cout << "{\"display_id\":" << reinterpret_cast<intptr_t>(picker.monitor)
                  << ",\"x\":" << a.x << ",\"y\":" << a.y << ",\"width\":" << a.width
                  << ",\"height\":" << a.height << "}" << std::endl;
    }
    return 0;
}
