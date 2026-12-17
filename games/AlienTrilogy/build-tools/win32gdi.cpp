// win32gdi.cpp: the Windows API that Alien Trilogy's PC host calls, on Linux, for the MiSTer hybrid build.
// GDI draws into memory bitmaps of 32-bit 0x00RRGGBB pixels (top-down or bottom-up DIBs). The program's one window
// is the screen: what WM_PAINT draws into its DC goes to the MiSTer core (misterPresent, at_mister.cpp).
// MiSTer port, WindyCityJess 2026-12-12. MIT, as the game it builds.
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <cstdarg>
#include <ctime>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/sysinfo.h>
#include <pwd.h>
#include "compat_font.h"

namespace fs = std::filesystem;

// ---------------------------------------------------------------- objects
enum GdiType { GBitmap = 1, GBrush, GPen, GFont, GRegion };
struct GdiObject {
    GdiType type;
    bool stock = false;
    // bitmap
    int w = 0, h = 0;
    std::vector<uint32_t> own;
    uint32_t* bits = nullptr;   // row 0 = top row of the picture
    long pitch = 0;             // in pixels; negative for a bottom-up DIB
    void* dibBase = nullptr;    // what CreateDIBSection returned
    // brush / pen
    COLORREF color = 0;
    bool null = false;
    bool dcColor = false;       // DC_BRUSH / DC_PEN
    int width = 1;
    // font
    int height = 16, weight = 400;
    std::wstring face;
    // region
    RECT rect{};
};

struct DCState {
    GdiObject* bitmap = nullptr; GdiObject* brush = nullptr; GdiObject* pen = nullptr; GdiObject* font = nullptr;
    COLORREF text = 0, bk = 0xffffff, dcBrush = 0xffffff, dcPen = 0;
    int bkMode = OPAQUE; UINT align = 0;
    bool clipped = false; RECT clip{};
    POINT pos{}, org{};
};
struct GdiDC {
    DCState s;
    std::vector<DCState> saved;
    bool window = false;
};
struct GdiWindow {
    WNDPROC proc = nullptr;
    LONG_PTR user = 0, style = 0, exstyle = 0;
    bool visible = false, dirty = true;
    GdiDC dc;
    GdiObject screen{GBitmap};
};

static GdiObject stockBlackBrush{GBrush}, stockWhiteBrush{GBrush}, stockGrayBrush{GBrush}, stockNullBrush{GBrush},
    stockDcBrush{GBrush}, stockWhitePen{GPen}, stockBlackPen{GPen}, stockNullPen{GPen}, stockDcPen{GPen}, stockFont{GFont},
    stockBitmap{GBitmap};
static void initStock() {
    static bool done = false; if (done) return; done = true;
    for (auto* o : {&stockBlackBrush, &stockWhiteBrush, &stockGrayBrush, &stockNullBrush, &stockDcBrush, &stockWhitePen,
                    &stockBlackPen, &stockNullPen, &stockDcPen, &stockFont, &stockBitmap}) o->stock = true;
    stockBlackBrush.color = 0; stockWhiteBrush.color = 0xffffff; stockGrayBrush.color = 0x808080; stockNullBrush.null = true;
    stockDcBrush.dcColor = true; stockWhitePen.color = 0xffffff; stockBlackPen.color = 0; stockNullPen.null = true;
    stockDcPen.dcColor = true; stockFont.height = 16;
}

static inline uint32_t toPixel(COLORREF c) { return (GetRValue(c) << 16) | (GetGValue(c) << 8) | GetBValue(c); }
static inline COLORREF toColor(uint32_t p) { return RGB((p >> 16) & 255, (p >> 8) & 255, p & 255); }

// ---------------------------------------------------------------- the screen (one window)
static int screenW = 640, screenH = 480;
static GdiWindow* theWindow = nullptr;
void misterPresent(const uint32_t* pixels, int width, int height);   // at_mister.cpp
void compatSetScreen(int w, int h) { screenW = w; screenH = h; }
static void sizeScreen(GdiWindow* win) {
    auto& b = win->screen;
    if (b.w != screenW || b.h != screenH) { b.w = screenW; b.h = screenH; b.own.assign(size_t(screenW) * screenH, 0); }
    b.bits = b.own.data(); b.pitch = b.w;
}

// ---------------------------------------------------------------- DC basics
static GdiDC screenDC;   // GetDC(nullptr)
HDC GetDC(HWND w) {
    initStock();
    if (w) { sizeScreen(w); w->dc.window = true; w->dc.s.bitmap = &w->screen; if (!w->dc.s.brush) { w->dc.s.brush = &stockWhiteBrush; w->dc.s.pen = &stockBlackPen; w->dc.s.font = &stockFont; } return &w->dc; }
    screenDC.s.brush = &stockWhiteBrush; screenDC.s.pen = &stockBlackPen; screenDC.s.font = &stockFont; screenDC.s.bitmap = &stockBitmap;
    return &screenDC;
}
int ReleaseDC(HWND, HDC) { return 1; }
HDC CreateCompatibleDC(HDC) {
    initStock(); auto* dc = new GdiDC;
    dc->s.bitmap = &stockBitmap; dc->s.brush = &stockWhiteBrush; dc->s.pen = &stockBlackPen; dc->s.font = &stockFont;
    return dc;
}
BOOL DeleteDC(HDC dc) { if (dc && dc != &screenDC && !dc->window) delete dc; return TRUE; }

static GdiObject* newBitmap(int w, int h) {
    auto* b = new GdiObject{GBitmap}; b->w = std::max(0, w); b->h = std::max(0, h);
    b->own.assign(size_t(b->w) * b->h, 0); b->bits = b->own.data(); b->pitch = b->w; return b;
}
HBITMAP CreateCompatibleBitmap(HDC, int w, int h) { return newBitmap(w, h); }
HBITMAP CreateBitmap(int w, int h, UINT, UINT bpp, const void* data) {
    auto* b = newBitmap(w, h);
    if (data && bpp == 32) std::memcpy(b->bits, data, size_t(w) * h * 4);
    return b;
}
HBITMAP CreateDIBSection(HDC, const BITMAPINFO* info, UINT, void** bits, HANDLE, DWORD) {
    if (!info || info->bmiHeader.biBitCount != 32) { if (bits) *bits = nullptr; return nullptr; }
    int w = info->bmiHeader.biWidth, h = std::abs(info->bmiHeader.biHeight);
    auto* b = newBitmap(w, h);
    b->dibBase = b->own.data();
    if (info->bmiHeader.biHeight > 0) { b->bits = b->own.data() + size_t(h - 1) * w; b->pitch = -w; }   // bottom-up
    if (bits) *bits = b->dibBase;
    return b;
}
HGDIOBJ SelectObject(HDC dc, HGDIOBJ o) {
    if (!dc || !o) return nullptr;
    GdiObject* old = nullptr;
    switch (o->type) {
    case GBitmap: old = dc->s.bitmap; dc->s.bitmap = o; break;
    case GBrush: old = dc->s.brush; dc->s.brush = o; break;
    case GPen: old = dc->s.pen; dc->s.pen = o; break;
    case GFont: old = dc->s.font; dc->s.font = o; break;
    case GRegion: dc->s.clipped = true; dc->s.clip = o->rect; return (HGDIOBJ)(intptr_t)SIMPLEREGION;
    }
    return old;
}
BOOL DeleteObject(HGDIOBJ o) { if (o && !o->stock) delete o; return TRUE; }
HGDIOBJ GetStockObject(int i) {
    initStock();
    switch (i) {
    case BLACK_BRUSH: return &stockBlackBrush; case WHITE_BRUSH: return &stockWhiteBrush; case GRAY_BRUSH: return &stockGrayBrush;
    case NULL_BRUSH: return &stockNullBrush; case DC_BRUSH: return &stockDcBrush; case WHITE_PEN: return &stockWhitePen;
    case BLACK_PEN: return &stockBlackPen; case NULL_PEN: return &stockNullPen; case DC_PEN: return &stockDcPen;
    default: return &stockFont;
    }
}
HBRUSH CreateSolidBrush(COLORREF c) { auto* b = new GdiObject{GBrush}; b->color = c; return b; }
HBRUSH CreateBrushIndirect(const LOGBRUSH* l) { auto* b = new GdiObject{GBrush}; b->color = l ? l->lbColor : 0; b->null = l && l->lbStyle == 1; return b; }
HPEN CreatePen(int style, int width, COLORREF c) { auto* p = new GdiObject{GPen}; p->color = c; p->width = std::max(1, width); p->null = (style & 15) == PS_NULL; return p; }
HPEN ExtCreatePen(DWORD style, DWORD width, const LOGBRUSH* l, DWORD, const DWORD*) { return CreatePen(int(style & 15), int(width), l ? l->lbColor : 0); }
HFONT CreateFontW(int height, int, int, int, int weight, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCWSTR face) {
    auto* f = new GdiObject{GFont}; f->height = std::max(6, std::abs(height ? height : 16)); f->weight = weight; if (face) f->face = face; return f;
}
HRGN CreateRectRgn(int l, int t, int r, int b) { auto* g = new GdiObject{GRegion}; g->rect = RECT{l, t, r, b}; return g; }
int SelectClipRgn(HDC dc, HRGN r) { if (!dc) return ERROR; if (!r) { dc->s.clipped = false; return NULLREGION; } dc->s.clipped = true; dc->s.clip = r->rect; return SIMPLEREGION; }
// v0.9.8 (2026-12-16) clears only the bars around the picture before copying it in; one clip rectangle is all this
// GDI keeps, so nothing is excluded: the fill then covers the picture too, and the copy right after draws over it.
int ExcludeClipRect(HDC dc, int, int, int, int) { return dc ? SIMPLEREGION : ERROR; }
int IntersectClipRect(HDC dc, int l, int t, int r, int b) {
    if (!dc) return ERROR;
    RECT c{l + dc->s.org.x, t + dc->s.org.y, r + dc->s.org.x, b + dc->s.org.y};
    if (dc->s.clipped) { c.left = std::max(c.left, dc->s.clip.left); c.top = std::max(c.top, dc->s.clip.top); c.right = std::min(c.right, dc->s.clip.right); c.bottom = std::min(c.bottom, dc->s.clip.bottom); }
    dc->s.clipped = true; dc->s.clip = c; return SIMPLEREGION;
}
BOOL SetViewportOrgEx(HDC dc, int x, int y, LPPOINT old) { if (old) *old = dc->s.org; dc->s.org = POINT{x, y}; return TRUE; }
int SaveDC(HDC dc) { dc->saved.push_back(dc->s); return int(dc->saved.size()); }
BOOL RestoreDC(HDC dc, int n) {
    if (dc->saved.empty()) return FALSE;
    size_t at = n < 0 ? dc->saved.size() + n : size_t(n - 1);
    if (at >= dc->saved.size()) return FALSE;
    dc->s = dc->saved[at]; dc->saved.resize(at); return TRUE;
}
BOOL GdiFlush() { return TRUE; }
int SetStretchBltMode(HDC, int) { return COLORONCOLOR; }
int SetBkMode(HDC dc, int m) { int o = dc->s.bkMode; dc->s.bkMode = m; return o; }
COLORREF SetBkColor(HDC dc, COLORREF c) { auto o = dc->s.bk; dc->s.bk = c; return o; }
COLORREF SetTextColor(HDC dc, COLORREF c) { auto o = dc->s.text; dc->s.text = c; return o; }
COLORREF SetDCBrushColor(HDC dc, COLORREF c) { auto o = dc->s.dcBrush; dc->s.dcBrush = c; return o; }
COLORREF SetDCPenColor(HDC dc, COLORREF c) { auto o = dc->s.dcPen; dc->s.dcPen = c; return o; }
UINT SetTextAlign(HDC dc, UINT a) { auto o = dc->s.align; dc->s.align = a; return o; }
int GetDeviceCaps(HDC, int i) { return i == LOGPIXELSX || i == LOGPIXELSY ? 96 : i == HORZRES ? screenW : i == VERTRES ? screenH : 0; }

// ---------------------------------------------------------------- pixels
struct Target {
    uint32_t* bits = nullptr; long pitch = 0; int w = 0, h = 0; RECT clip{}; POINT org{};
    bool ok() const { return bits && w > 0 && h > 0; }
    uint32_t* row(int y) const { return bits + long(y) * pitch; }
};
static Target target(HDC dc) {
    Target t; if (!dc) return t;
    if (dc->window && theWindow) sizeScreen(theWindow);
    auto* b = dc->s.bitmap; if (!b || !b->bits) return t;
    t.bits = b->bits; t.pitch = b->pitch; t.w = b->w; t.h = b->h; t.org = dc->s.org;
    t.clip = RECT{0, 0, b->w, b->h};
    if (dc->s.clipped) { t.clip.left = std::max(t.clip.left, dc->s.clip.left); t.clip.top = std::max(t.clip.top, dc->s.clip.top); t.clip.right = std::min(t.clip.right, dc->s.clip.right); t.clip.bottom = std::min(t.clip.bottom, dc->s.clip.bottom); }
    return t;
}
static void fillSpan(const Target& t, int y, int x0, int x1, uint32_t c) {   // device coordinates, x1 exclusive
    if (y < t.clip.top || y >= t.clip.bottom) return;
    x0 = std::max<int>(x0, t.clip.left); x1 = std::min<int>(x1, t.clip.right);
    if (x0 >= x1) return;
    std::fill(t.row(y) + x0, t.row(y) + x1, c);
}
static void fillBox(const Target& t, int l, int tp, int r, int b, uint32_t c) {
    for (int y = std::max<int>(tp, t.clip.top); y < std::min<int>(b, t.clip.bottom); ++y) fillSpan(t, y, l, r, c);
}
static inline void plot(const Target& t, int x, int y, uint32_t c) {
    if (x >= t.clip.left && x < t.clip.right && y >= t.clip.top && y < t.clip.bottom) t.row(y)[x] = c;
}
static uint32_t brushPixel(HDC dc, HBRUSH b, bool& none) {
    none = !b || b->null; if (none) return 0;
    return toPixel(b->dcColor ? dc->s.dcBrush : b->color);
}
static uint32_t penPixel(HDC dc, bool& none, int& width) {
    auto* p = dc->s.pen; none = !p || p->null; width = p ? p->width : 1; if (none) return 0;
    return toPixel(p->dcColor ? dc->s.dcPen : p->color);
}

int FillRect(HDC dc, const RECT* r, HBRUSH b) {
    auto t = target(dc); if (!t.ok() || !r) return 0; bool none; auto c = brushPixel(dc, b, none); if (none) return 1;
    fillBox(t, r->left + t.org.x, r->top + t.org.y, r->right + t.org.x, r->bottom + t.org.y, c); return 1;
}
int FrameRect(HDC dc, const RECT* r, HBRUSH b) {
    auto t = target(dc); if (!t.ok() || !r) return 0; bool none; auto c = brushPixel(dc, b, none); if (none) return 1;
    int l = r->left + t.org.x, tp = r->top + t.org.y, rt = r->right + t.org.x, bt = r->bottom + t.org.y;
    fillBox(t, l, tp, rt, tp + 1, c); fillBox(t, l, bt - 1, rt, bt, c); fillBox(t, l, tp, l + 1, bt, c); fillBox(t, rt - 1, tp, rt, bt, c); return 1;
}
static void thickLine(const Target& t, int x0, int y0, int x1, int y1, int width, uint32_t c) {
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    int half = (width - 1) / 2;
    for (;;) {
        if (width <= 1) plot(t, x0, y0, c); else fillBox(t, x0 - half, y0 - half, x0 - half + width, y0 - half + width, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err; if (e2 >= dy) { err += dy; x0 += sx; } if (e2 <= dx) { err += dx; y0 += sy; }
    }
}
BOOL MoveToEx(HDC dc, int x, int y, LPPOINT old) { if (old) *old = dc->s.pos; dc->s.pos = POINT{x, y}; return TRUE; }
BOOL LineTo(HDC dc, int x, int y) {
    auto t = target(dc); bool none; int width; auto c = penPixel(dc, none, width);
    if (t.ok() && !none) {   // GDI leaves out the last pixel
        int x0 = dc->s.pos.x + t.org.x, y0 = dc->s.pos.y + t.org.y, x1 = x + t.org.x, y1 = y + t.org.y;
        int ex = x1 - (x1 > x0 ? 1 : x1 < x0 ? -1 : 0), ey = y1 - (y1 > y0 ? 1 : y1 < y0 ? -1 : 0);
        if (std::abs(x1 - x0) >= std::abs(y1 - y0)) ey = y1 == y0 ? y0 : y0 + int(std::lround(double(ex - x0) * (y1 - y0) / std::max(1, std::abs(x1 - x0)) * (x1 > x0 ? 1 : -1)));
        else ex = x1 == x0 ? x0 : x0 + int(std::lround(double(ey - y0) * (x1 - x0) / std::max(1, std::abs(y1 - y0)) * (y1 > y0 ? 1 : -1)));
        thickLine(t, x0, y0, ex, ey, width, c);
    }
    dc->s.pos = POINT{x, y}; return TRUE;
}
BOOL Polyline(HDC dc, const POINT* p, int n) {
    if (n < 2) return FALSE; auto t = target(dc); bool none; int width; auto c = penPixel(dc, none, width);
    if (t.ok() && !none) for (int i = 1; i < n; ++i) thickLine(t, p[i - 1].x + t.org.x, p[i - 1].y + t.org.y, p[i].x + t.org.x, p[i].y + t.org.y, width, c);
    return TRUE;
}
static void fillPolygon(const Target& t, const POINT* p, int n, uint32_t c) {
    if (n < 3) return;
    int top = INT32_MAX, bottom = INT32_MIN;
    for (int i = 0; i < n; ++i) { top = std::min<int>(top, p[i].y + t.org.y); bottom = std::max<int>(bottom, p[i].y + t.org.y); }
    top = std::max<int>(top, t.clip.top); bottom = std::min<int>(bottom, t.clip.bottom - 1);
    std::vector<int> xs;
    for (int y = top; y <= bottom; ++y) {
        xs.clear(); double sy = y + .5;
        for (int i = 0, j = n - 1; i < n; j = i++) {
            double yi = p[i].y + t.org.y, yj = p[j].y + t.org.y;
            if ((yi <= sy && yj > sy) || (yj <= sy && yi > sy)) {
                double xi = p[i].x + t.org.x, xj = p[j].x + t.org.x;
                xs.push_back(int(std::ceil(xi + (sy - yi) * (xj - xi) / (yj - yi) - .5)));
            }
        }
        std::sort(xs.begin(), xs.end());
        for (size_t k = 0; k + 1 < xs.size(); k += 2) fillSpan(t, y, xs[k], xs[k + 1], c);
    }
}
BOOL Polygon(HDC dc, const POINT* p, int n) {
    auto t = target(dc); if (!t.ok() || n < 2) return FALSE;
    bool none; auto c = brushPixel(dc, dc->s.brush, none); if (!none) fillPolygon(t, p, n, c);
    int width; auto pc = penPixel(dc, none, width);
    if (!none) { for (int i = 0; i < n; ++i) { auto& a = p[i]; auto& b = p[(i + 1) % n]; thickLine(t, a.x + t.org.x, a.y + t.org.y, b.x + t.org.x, b.y + t.org.y, width, pc); } }
    return TRUE;
}
BOOL Rectangle(HDC dc, int l, int tp, int r, int b) {
    auto t = target(dc); if (!t.ok()) return FALSE;
    bool none; int width; auto pc = penPixel(dc, none, width); int inset = none ? 0 : width;
    bool bn; auto bc = brushPixel(dc, dc->s.brush, bn);
    l += t.org.x; r += t.org.x; tp += t.org.y; b += t.org.y;
    if (!bn) fillBox(t, l + inset, tp + inset, r - inset, b - inset, bc);
    if (!none) { fillBox(t, l, tp, r, tp + width, pc); fillBox(t, l, b - width, r, b, pc); fillBox(t, l, tp, l + width, b, pc); fillBox(t, r - width, tp, r, b, pc); }
    return TRUE;
}
BOOL RoundRect(HDC dc, int l, int t, int r, int b, int, int) { return Rectangle(dc, l, t, r, b); }
BOOL Ellipse(HDC dc, int l, int tp, int r, int b) {
    auto t = target(dc); if (!t.ok()) return FALSE;
    double cx = (l + r) / 2.0 + t.org.x, cy = (tp + b) / 2.0 + t.org.y, rx = (r - l) / 2.0, ry = (b - tp) / 2.0;
    bool bn; auto bc = brushPixel(dc, dc->s.brush, bn); bool pn; int width; auto pc = penPixel(dc, pn, width);
    if (rx <= 0 || ry <= 0) return TRUE;
    for (int y = int(std::floor(cy - ry)); y < int(std::ceil(cy + ry)); ++y) {
        double dy = (y + .5 - cy) / ry; if (std::abs(dy) > 1) continue;
        double half = rx * std::sqrt(1 - dy * dy);
        int x0 = int(std::lround(cx - half)), x1 = int(std::lround(cx + half));
        if (!bn) fillSpan(t, y, x0, x1, bc);
        if (!pn) { double inner = rx - width > 0 && std::abs((y + .5 - cy) / (ry - width)) < 1 ? (rx - width) * std::sqrt(1 - std::pow((y + .5 - cy) / (ry - width), 2)) : 0;
                   int i0 = int(std::lround(cx - inner)), i1 = int(std::lround(cx + inner));
                   if (inner <= 0) fillSpan(t, y, x0, x1, pc); else { fillSpan(t, y, x0, i0, pc); fillSpan(t, y, i1, x1, pc); } }
    }
    return TRUE;
}
COLORREF SetPixel(HDC dc, int x, int y, COLORREF c) { auto t = target(dc); if (t.ok()) plot(t, x + t.org.x, y + t.org.y, toPixel(c)); return c; }
BOOL SetPixelV(HDC dc, int x, int y, COLORREF c) { SetPixel(dc, x, y, c); return TRUE; }
COLORREF GetPixel(HDC dc, int x, int y) {
    auto t = target(dc); x += t.org.x; y += t.org.y;
    if (!t.ok() || x < 0 || y < 0 || x >= t.w || y >= t.h) return CLR_INVALID;
    return toColor(t.row(y)[x]);
}
BOOL PatBlt(HDC dc, int x, int y, int w, int h, DWORD rop) {
    auto t = target(dc); if (!t.ok()) return FALSE;
    uint32_t c = 0; bool none = false;
    if (rop == WHITENESS) c = 0xffffff; else if (rop == BLACKNESS) c = 0; else c = brushPixel(dc, dc->s.brush, none);
    if (none) return TRUE;
    if (w < 0) { x += w; w = -w; } if (h < 0) { y += h; h = -h; }
    fillBox(t, x + t.org.x, y + t.org.y, x + w + t.org.x, y + h + t.org.y, c); return TRUE;
}
static inline uint32_t rop3(uint32_t d, uint32_t s, DWORD rop) {
    switch (rop & ~CAPTUREBLT) { case SRCPAINT: return d | s; case SRCAND: return d & s; case SRCINVERT: return d ^ s; case BLACKNESS: return 0; case WHITENESS: return 0xffffff; default: return s; }
}
// Copies (stretching nearest) the source rectangle of `src` (rows of `spitch` pixels from `sbits`) onto `t`.
static void blit(const Target& t, int dx, int dy, int dw, int dh, const uint32_t* sbits, long spitch, int sw, int sh,
                 int sx, int sy, int sww, int shh, DWORD rop) {
    if (!t.ok() || !sbits || dw == 0 || dh == 0 || sww == 0 || shh == 0) return;
    bool flipX = (dw < 0) != (sww < 0), flipY = (dh < 0) != (shh < 0);
    if (dw < 0) { dx += dw; dw = -dw; } if (dh < 0) { dy += dh; dh = -dh; }
    if (sww < 0) { sx += sww; sww = -sww; } if (shh < 0) { sy += shh; shh = -shh; }
    int y0 = std::max<int>(dy, t.clip.top), y1 = std::min<int>(dy + dh, t.clip.bottom);
    int x0 = std::max<int>(dx, t.clip.left), x1 = std::min<int>(dx + dw, t.clip.right);
    if (x0 >= x1 || y0 >= y1) return;
    const bool same = dw == sww && dh == shh && !flipX && !flipY;
    for (int y = y0; y < y1; ++y) {
        int v = same ? sy + (y - dy) : sy + int((long long)(flipY ? dh - 1 - (y - dy) : y - dy) * shh / dh);
        if (v < 0 || v >= sh) continue;
        const uint32_t* srow = sbits + long(v) * spitch; uint32_t* drow = t.row(y);
        if (same && (rop & ~CAPTUREBLT) == SRCCOPY) {
            int a = x0, b = x1, ua = sx + (x0 - dx);
            if (ua < 0) { a -= ua; ua = 0; } if (ua + (b - a) > sw) b = a + (sw - ua);
            if (a < b) std::memmove(drow + a, srow + ua, size_t(b - a) * 4);
            continue;
        }
        // the source column of each target column, worked out once a call (the MiSTer's ARM has no divide)
        static thread_local std::vector<int> columns;
        if (y == y0) {
            columns.resize(size_t(x1 - x0));
            for (int x = x0; x < x1; ++x)
                columns[size_t(x - x0)] = same ? sx + (x - dx) : sx + int((long long)(flipX ? dw - 1 - (x - dx) : x - dx) * sww / dw);
        }
        if ((rop & ~CAPTUREBLT) == SRCCOPY) {   // fast paths of 2026-12-16: a stretched plain copy (the level picture)
            static thread_local const uint32_t* lastSrc = nullptr; static thread_local uint32_t* lastDst = nullptr; static thread_local bool whole = false;
            if (y == y0) { lastSrc = nullptr; whole = true; for (int x = x0; x < x1; ++x) { int u = columns[size_t(x - x0)]; if (u < 0 || u >= sw) { whole = false; break; } } }
            if (whole && lastSrc == srow) std::memcpy(drow + x0, lastDst + x0, size_t(x1 - x0) * 4);   // the row above, again
            else if (whole) { const int* col = columns.data(); uint32_t* o = drow + x0; for (int i = 0, n = x1 - x0; i < n; ++i) o[i] = srow[col[i]] & 0xffffff; }
            else for (int x = x0; x < x1; ++x) { int u = columns[size_t(x - x0)]; if (u < 0 || u >= sw) continue; drow[x] = srow[u] & 0xffffff; }
            lastSrc = srow; lastDst = drow;
            continue;
        }
        for (int x = x0; x < x1; ++x) {
            int u = columns[size_t(x - x0)];
            if (u < 0 || u >= sw) continue;
            drow[x] = rop3(drow[x], srow[u] & 0xffffff, rop);
        }
    }
}
BOOL BitBlt(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, DWORD rop) {
    auto t = target(d); if (!t.ok()) return FALSE;
    if (!s || rop == BLACKNESS || rop == WHITENESS || rop == PATCOPY) return PatBlt(d, x, y, w, h, rop);
    auto st = target(s); if (!st.ok()) return FALSE;
    blit(t, x + t.org.x, y + t.org.y, w, h, st.bits, st.pitch, st.w, st.h, sx + st.org.x, sy + st.org.y, w, h, rop); return TRUE;
}
BOOL StretchBlt(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, int sw, int sh, DWORD rop) {
    auto t = target(d), st = target(s); if (!t.ok() || !st.ok()) return FALSE;
    blit(t, x + t.org.x, y + t.org.y, w, h, st.bits, st.pitch, st.w, st.h, sx + st.org.x, sy + st.org.y, sw, sh, rop); return TRUE;
}
static bool dibRows(const BITMAPINFO* info, const void* bits, const uint32_t*& top, long& pitch, int& w, int& h, std::vector<uint32_t>& conv) {
    if (!info || !bits) return false;
    w = info->bmiHeader.biWidth; h = std::abs(info->bmiHeader.biHeight); int bpp = info->bmiHeader.biBitCount;
    if (bpp == 32) {
        auto* p = static_cast<const uint32_t*>(bits);
        if (info->bmiHeader.biHeight > 0) { top = p + size_t(h - 1) * w; pitch = -w; } else { top = p; pitch = w; }
        return true;
    }
    if (bpp == 24 || bpp == 8) {
        long stride = ((long(w) * bpp / 8) + 3) & ~3L; conv.resize(size_t(w) * h);
        auto* b = static_cast<const unsigned char*>(bits);
        for (int y = 0; y < h; ++y) {
            const unsigned char* row = b + stride * (info->bmiHeader.biHeight > 0 ? h - 1 - y : y);
            for (int x = 0; x < w; ++x) {
                if (bpp == 24) conv[size_t(y) * w + x] = row[x * 3] | (row[x * 3 + 1] << 8) | (row[x * 3 + 2] << 16);
                else { auto& q = info->bmiColors[row[x]]; conv[size_t(y) * w + x] = q.rgbBlue | (q.rgbGreen << 8) | (q.rgbRed << 16); }
            }
        }
        top = conv.data(); pitch = w; return true;
    }
    return false;
}
int StretchDIBits(HDC d, int x, int y, int w, int h, int sx, int sy, int sw, int sh, const void* bits, const BITMAPINFO* info, UINT, DWORD rop) {
    auto t = target(d); const uint32_t* top; long pitch; int bw, bh; std::vector<uint32_t> conv;
    if (!t.ok() || !dibRows(info, bits, top, pitch, bw, bh, conv)) return 0;
    // the source rectangle is measured from the bottom of a bottom-up DIB
    int syTop = info->bmiHeader.biHeight > 0 ? bh - sy - sh : sy;
    blit(t, x + t.org.x, y + t.org.y, w, h, top, pitch, bw, bh, sx, syTop, sw, sh, rop); return sh;
}
int SetDIBitsToDevice(HDC d, int x, int y, DWORD w, DWORD h, int sx, int sy, UINT, UINT lines, const void* bits, const BITMAPINFO* info, UINT) {
    return StretchDIBits(d, x, y, int(w), int(h), sx, sy, int(w), int(h), bits, info, 0, SRCCOPY) ? int(lines) : 0;
}
int SetDIBits(HDC, HBITMAP b, UINT start, UINT lines, const void* bits, const BITMAPINFO* info, UINT) {
    if (!b || !b->bits) return 0; const uint32_t* top; long pitch; int w, h; std::vector<uint32_t> conv;
    if (!dibRows(info, bits, top, pitch, w, h, conv)) return 0;
    for (int yy = 0; yy < std::min(h, b->h); ++yy) std::memcpy(b->bits + long(yy) * b->pitch, top + long(yy) * pitch, size_t(std::min(w, b->w)) * 4);
    (void)start; return int(lines);
}
int GetDIBits(HDC, HBITMAP b, UINT start, UINT lines, void* out, BITMAPINFO* info, UINT) {
    if (!b || !info) return 0;
    if (!out) { info->bmiHeader.biWidth = b->w; info->bmiHeader.biHeight = b->h; info->bmiHeader.biPlanes = 1; info->bmiHeader.biBitCount = 32; info->bmiHeader.biSizeImage = DWORD(b->w * b->h * 4); return b->h; }
    if (info->bmiHeader.biBitCount != 32) return 0;
    int w = std::min<int>(b->w, info->bmiHeader.biWidth); bool bottomUp = info->bmiHeader.biHeight > 0; int h = std::abs(info->bmiHeader.biHeight);
    auto* o = static_cast<uint32_t*>(out); UINT n = 0;
    for (UINT i = 0; i < lines; ++i) {
        int dibRow = int(start + i); if (dibRow >= h) break;
        int picRow = bottomUp ? b->h - 1 - dibRow : dibRow; if (picRow < 0 || picRow >= b->h) continue;
        std::memcpy(o + size_t(i) * info->bmiHeader.biWidth, b->bits + long(picRow) * b->pitch, size_t(w) * 4); ++n;
    }
    return int(n);
}
LONG GetBitmapBits(HBITMAP b, LONG bytes, void* out) {
    if (!b || !out) return 0; LONG row = b->w * 4, done = 0;
    for (int y = 0; y < b->h && done + row <= bytes; ++y, done += row) std::memcpy(static_cast<char*>(out) + done, b->bits + long(y) * b->pitch, size_t(row));
    return done;
}
int GetObjectW(HGDIOBJ o, int size, void* out) {
    if (!o || !out) return 0;
    if (o->type == GBitmap && size >= int(sizeof(BITMAP))) {
        BITMAP bm{}; bm.bmWidth = o->w; bm.bmHeight = o->h; bm.bmWidthBytes = o->w * 4; bm.bmPlanes = 1; bm.bmBitsPixel = 32; bm.bmBits = o->dibBase;
        std::memcpy(out, &bm, sizeof bm); return sizeof bm;
    }
    return 0;
}
BOOL AlphaBlend(HDC d, int x, int y, int w, int h, HDC s, int sx, int sy, int sw, int sh, BLENDFUNCTION f) {
    auto t = target(d), st = target(s); if (!t.ok() || !st.ok() || w <= 0 || h <= 0 || sw <= 0 || sh <= 0) return FALSE;
    x += t.org.x; y += t.org.y; sx += st.org.x; sy += st.org.y;
    const unsigned ca = f.SourceConstantAlpha; const bool perPixel = f.AlphaFormat & AC_SRC_ALPHA;
    if (!ca) return TRUE;
    int y0 = std::max<int>(y, t.clip.top), y1 = std::min<int>(y + h, t.clip.bottom), x0 = std::max<int>(x, t.clip.left), x1 = std::min<int>(x + w, t.clip.right);
    if (x0 >= x1 || y0 >= y1) return TRUE;
    // x * a / 255 without a divide (the MiSTer's ARM has none): exact for 0..255 x 0..255
    auto mul = [](unsigned x, unsigned a) { unsigned p = x * a + 128; return (p + (p >> 8)) >> 8; };
    const unsigned ca256 = ca + (ca >> 7);   // 0..256
    // the source column of each target column, once a call
    static thread_local std::vector<int> columns; columns.resize(size_t(x1 - x0));
    for (int xx = x0; xx < x1; ++xx) columns[size_t(xx - x0)] = sx + (sw == w ? xx - x : int((long long)(xx - x) * sw / w));
    const bool solid = sw == 1 && sh == 1;   // a fade or a flash: one colour over the rectangle
    for (int yy = y0; yy < y1; ++yy) {
        int v = sy + (sh == h ? yy - y : int((long long)(yy - y) * sh / h)); if (v < 0 || v >= st.h) continue;
        const uint32_t* srow = st.row(v); uint32_t* drow = t.row(yy);
        if (solid && !perPixel) {   // d = s*ca + d*(1-ca), the source's part worked out once
            if (sx < 0 || sx >= st.w) continue;
            uint32_t sp = srow[sx]; const unsigned inv = 256 - ca256;
            const uint32_t srb = (((sp & 0xff00ff) * ca256) >> 8) & 0xff00ff, sg = (((sp & 0xff00) * ca256) >> 8) & 0xff00;
            for (int xx = x0; xx < x1; ++xx) { uint32_t dp = drow[xx]; drow[xx] = ((((dp & 0xff00ff) * inv) >> 8) & 0xff00ff) + srb + (((((dp & 0xff00) * inv) >> 8) & 0xff00) + sg); }
            continue;
        }
        if (perPixel && ca == 255 && sw == w) {   // fast paths of 2026-12-16: a layer of the screen's size, mostly transparent
            int a = x0, b = x1, ua = sx + (x0 - x);
            if (ua < 0) { a -= ua; ua = 0; }
            if (ua + (b - a) > st.w) b = a + (st.w - ua);
            const uint32_t* sp_ = srow + ua; uint32_t* dp_ = drow + a; const int n = b - a; int i = 0;
            while (i < n) {
                if (i + 4 <= n && !((sp_[i] | sp_[i + 1] | sp_[i + 2] | sp_[i + 3]) >> 24)) { i += 4; continue; }
                const uint32_t sp = sp_[i]; const unsigned sa = sp >> 24;
                if (sa == 255) dp_[i] = sp & 0xffffff;
                else if (sa) {
                    const uint32_t dp = dp_[i]; const unsigned inv = 255 - sa;
                    const unsigned r = std::min(255u, ((sp >> 16) & 255) + mul((dp >> 16) & 255, inv)), g = std::min(255u, ((sp >> 8) & 255) + mul((dp >> 8) & 255, inv)), bl = std::min(255u, (sp & 255) + mul(dp & 255, inv));
                    dp_[i] = (r << 16) | (g << 8) | bl;
                }
                ++i;
            }
            continue;
        }
        for (int xx = x0; xx < x1; ++xx) {
            int u = columns[size_t(xx - x0)]; if (u < 0 || u >= st.w) continue;
            uint32_t sp = srow[u];
            if (perPixel) {   // premultiplied source: d = s*ca + d*(1 - sa*ca)
                unsigned sa = sp >> 24; if (!sa) continue;   // a transparent pixel (most of the HUD layer)
                if (ca == 255) {
                    if (sa == 255) { drow[xx] = sp & 0xffffff; continue; }
                    uint32_t dp = drow[xx]; unsigned inv = 255 - sa;
                    unsigned r = std::min(255u, ((sp >> 16) & 255) + mul((dp >> 16) & 255, inv)), g = std::min(255u, ((sp >> 8) & 255) + mul((dp >> 8) & 255, inv)), b = std::min(255u, (sp & 255) + mul(dp & 255, inv));
                    drow[xx] = (r << 16) | (g << 8) | b; continue;
                }
                sa = mul(sa, ca); uint32_t dp = drow[xx]; unsigned inv = 255 - sa;
                unsigned r = std::min(255u, mul((sp >> 16) & 255, ca) + mul((dp >> 16) & 255, inv)), g = std::min(255u, mul((sp >> 8) & 255, ca) + mul((dp >> 8) & 255, inv)), b = std::min(255u, mul(sp & 255, ca) + mul(dp & 255, inv));
                drow[xx] = (r << 16) | (g << 8) | b;
            } else {
                uint32_t dp = drow[xx]; const unsigned inv = 256 - ca256;
                drow[xx] = ((((dp & 0xff00ff) * inv + (sp & 0xff00ff) * ca256) >> 8) & 0xff00ff) | ((((dp & 0xff00) * inv + (sp & 0xff00) * ca256) >> 8) & 0xff00);
            }
        }
    }
    return TRUE;
}
BOOL GradientFill(HDC, void*, ULONG, void*, ULONG, ULONG) { return FALSE; }
BOOL PlgBlt(HDC d, const POINT* pts, HDC s, int sx, int sy, int sw, int sh, HBITMAP, int, int) {
    // the source rectangle onto the parallelogram pts[0] (its top left), pts[1] (top right), pts[2] (bottom left)
    auto t = target(d), st = target(s); if (!t.ok() || !st.ok() || sw <= 0 || sh <= 0) return FALSE;
    double ax = pts[0].x + t.org.x, ay = pts[0].y + t.org.y, ux = pts[1].x - pts[0].x, uy = pts[1].y - pts[0].y, vx = pts[2].x - pts[0].x, vy = pts[2].y - pts[0].y;
    double det = ux * vy - uy * vx; if (std::abs(det) < 1e-9) return FALSE;
    double minx = std::min({ax, ax + ux, ax + vx, ax + ux + vx}), maxx = std::max({ax, ax + ux, ax + vx, ax + ux + vx});
    double miny = std::min({ay, ay + uy, ay + vy, ay + uy + vy}), maxy = std::max({ay, ay + uy, ay + vy, ay + uy + vy});
    for (int y = std::max<int>(int(std::floor(miny)), t.clip.top); y < std::min<int>(int(std::ceil(maxy)), t.clip.bottom); ++y)
        for (int x = std::max<int>(int(std::floor(minx)), t.clip.left); x < std::min<int>(int(std::ceil(maxx)), t.clip.right); ++x) {
            double px = x + .5 - ax, py = y + .5 - ay, a = (px * vy - py * vx) / det, b = (ux * py - uy * px) / det;
            if (a < 0 || a >= 1 || b < 0 || b >= 1) continue;
            int u = sx + int(a * sw) + st.org.x, v = sy + int(b * sh) + st.org.y;
            if (u >= 0 && u < st.w && v >= 0 && v < st.h) t.row(y)[x] = st.row(v)[u];
        }
    return TRUE;
}

// ---------------------------------------------------------------- text: the 8x8 font, scaled to the font's height
static int fontScale(HDC dc) { auto* f = dc && dc->s.font ? dc->s.font : &stockFont; return std::max(1, (f->height + 4) / 9); }
static int glyphAdvance(HDC dc) { return 8 * fontScale(dc); }
static int glyphHeight(HDC dc) { return 9 * fontScale(dc); }
static void drawGlyphs(HDC dc, int x, int y, LPCWSTR text, int n) {
    auto t = target(dc); if (!t.ok()) return;
    int s = fontScale(dc), adv = glyphAdvance(dc), gh = glyphHeight(dc); bool bold = dc->s.font && dc->s.font->weight >= 600;
    x += t.org.x; y += t.org.y;
    if (dc->s.align & TA_CENTER & ~TA_LEFT) { if ((dc->s.align & TA_CENTER) == TA_CENTER) x -= n * adv / 2; else if (dc->s.align & TA_RIGHT) x -= n * adv; }
    if ((dc->s.align & TA_BASELINE) == TA_BASELINE) y -= 7 * s; else if (dc->s.align & TA_BOTTOM) y -= gh;
    uint32_t fg = toPixel(dc->s.text), bg = toPixel(dc->s.bk);
    for (int i = 0; i < n; ++i, x += adv) {
        if (dc->s.bkMode == OPAQUE) fillBox(t, x, y, x + adv, y + gh, bg);
        unsigned c = unsigned(text[i]); const unsigned char* g = compatGlyph(c);
        for (int row = 0; row < 8; ++row) for (int col = 0; col < 8; ++col)
            if (g[row] & (1 << col)) { fillBox(t, x + col * s, y + row * s, x + col * s + s + (bold ? 1 : 0), y + row * s + s, fg); }
    }
}
BOOL TextOutW(HDC dc, int x, int y, LPCWSTR text, int n) { if (!text) return FALSE; if (n < 0) n = int(wcslen(text)); drawGlyphs(dc, x, y, text, n); return TRUE; }
BOOL GetTextExtentPoint32W(HDC dc, LPCWSTR, int n, LPSIZE size) { if (!size) return FALSE; size->cx = n * glyphAdvance(dc); size->cy = glyphHeight(dc); return TRUE; }
BOOL GetTextMetricsW(HDC dc, TEXTMETRICW* m) {
    if (!m) return FALSE; std::memset(m, 0, sizeof *m); m->tmHeight = glyphHeight(dc); m->tmAscent = 7 * fontScale(dc); m->tmDescent = m->tmHeight - m->tmAscent;
    m->tmAveCharWidth = m->tmMaxCharWidth = glyphAdvance(dc); m->tmWeight = dc && dc->s.font ? dc->s.font->weight : 400; return TRUE;
}
int GetTextFaceW(HDC dc, int n, LPWSTR out) {
    std::wstring face = dc && dc->s.font && !dc->s.font->face.empty() ? dc->s.font->face : L"MiSTer";
    if (out && n > 0) { wcsncpy(out, face.c_str(), size_t(n - 1)); out[n - 1] = 0; } return int(face.size());
}
int DrawTextW(HDC dc, LPCWSTR text, int n, LPRECT r, UINT format) {
    if (!text || !r) return 0; if (n < 0) n = int(wcslen(text));
    int adv = glyphAdvance(dc), gh = glyphHeight(dc);
    // lines: explicit breaks, and word wrap to the rectangle with DT_WORDBREAK
    std::vector<std::wstring> lines; std::wstring cur, word;
    int maxChars = (format & DT_WORDBREAK) ? std::max(1, int((r->right - r->left) / adv)) : INT32_MAX;
    auto flushWord = [&] { if (cur.size() + word.size() > size_t(maxChars) && !cur.empty()) { while (!cur.empty() && cur.back() == L' ') cur.pop_back(); lines.push_back(cur); cur.clear(); } cur += word; word.clear(); };
    for (int i = 0; i < n; ++i) {
        wchar_t c = text[i];
        if (c == L'\r') continue;
        if (c == L'\n' && !(format & DT_SINGLELINE)) { flushWord(); lines.push_back(cur); cur.clear(); continue; }
        word += c; if (c == L' ') flushWord();
    }
    flushWord(); lines.push_back(cur);
    int width = 0; for (auto& l : lines) width = std::max(width, int(l.size()) * adv);
    int height = int(lines.size()) * gh;
    if (format & DT_CALCRECT) { r->right = r->left + width; r->bottom = r->top + height; return height; }
    int y = r->top; if (format & DT_SINGLELINE) { if (format & DT_VCENTER) y = (r->top + r->bottom - gh) / 2; else if (format & DT_BOTTOM) y = r->bottom - gh; }
    UINT align = dc->s.align; dc->s.align = 0;
    for (auto& l : lines) {
        int w = int(l.size()) * adv, x = r->left;
        if (format & DT_CENTER) x = (r->left + r->right - w) / 2; else if (format & DT_RIGHT) x = r->right - w;
        drawGlyphs(dc, x, y, l.c_str(), int(l.size())); y += gh;
    }
    dc->s.align = align; return height;
}

// ---------------------------------------------------------------- the window and its messages
static std::deque<MSG> messages;
static std::mutex messageLock;
static bool quitPosted = false;
static unsigned char keyDown[256];
static HWND capture = nullptr;
void compatKeyEvent(int vk, bool down) {   // at_mister.cpp: the keyboard and the pad's keys
    if (vk <= 0 || vk > 255) return;
    bool was = keyDown[vk]; keyDown[vk] = down;
    MSG m{}; m.hwnd = theWindow; m.message = down ? WM_KEYDOWN : WM_KEYUP; m.wParam = WPARAM(vk);
    m.lParam = LPARAM((down ? 0 : (1u << 31) | (1u << 30)) | (was && down ? (1u << 30) : 0) | 1);
    std::lock_guard g(messageLock); messages.push_back(m);
    if (down && ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9') || vk == VK_SPACE)) {
        MSG c = m; c.message = WM_CHAR; c.wParam = WPARAM(vk >= 'A' && vk <= 'Z' && !keyDown[VK_SHIFT] ? vk + 32 : vk); messages.push_back(c);
    }
}
ATOM RegisterClassW(const WNDCLASSW* c) { static WNDPROC p; p = c ? c->lpfnWndProc : nullptr; extern WNDPROC compatClassProc; compatClassProc = p; return 1; }
WNDPROC compatClassProc = nullptr;
ATOM RegisterClassExW(const WNDCLASSEXW* c) { compatClassProc = c ? c->lpfnWndProc : nullptr; return 1; }
HWND CreateWindowExW(DWORD ex, LPCWSTR, LPCWSTR, DWORD style, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID) {
    if (theWindow) return theWindow;
    theWindow = new GdiWindow; theWindow->proc = compatClassProc; theWindow->style = style; theWindow->exstyle = ex; sizeScreen(theWindow);
    if (theWindow->proc) { theWindow->proc(theWindow, WM_CREATE, 0, 0); theWindow->proc(theWindow, WM_SIZE, SIZE_RESTORED, MAKELPARAM(screenW, screenH)); }
    return theWindow;
}
HWND CreateWindowW(LPCWSTR c, LPCWSTR t, DWORD s, int x, int y, int w, int h, HWND p, HMENU m, HINSTANCE i, LPVOID l) { return CreateWindowExW(0, c, t, s, x, y, w, h, p, m, i, l); }
BOOL DestroyWindow(HWND) { return TRUE; }
LRESULT DefWindowProcW(HWND, UINT msg, WPARAM, LPARAM) { if (msg == WM_CLOSE) PostQuitMessage(0); return 0; }
BOOL ShowWindow(HWND w, int how) { if (w) { w->visible = how != SW_HIDE; w->dirty = true; } return TRUE; }
BOOL SetForegroundWindow(HWND) { return TRUE; }
HWND GetForegroundWindow() { return theWindow; }
HWND GetActiveWindow() { return theWindow; }
HWND SetFocus(HWND w) { return w; }
BOOL IsWindowVisible(HWND w) { return w && w->visible; }
BOOL IsIconic(HWND) { return FALSE; }
BOOL IsZoomed(HWND) { return FALSE; }
BOOL GetClientRect(HWND, LPRECT r) { if (r) *r = RECT{0, 0, screenW, screenH}; return TRUE; }
BOOL GetWindowRect(HWND, LPRECT r) { if (r) *r = RECT{0, 0, screenW, screenH}; return TRUE; }
BOOL SetWindowPos(HWND w, HWND, int, int, int, int, UINT) { if (w) w->dirty = true; return TRUE; }
BOOL MoveWindow(HWND w, int, int, int, int, BOOL) { if (w) w->dirty = true; return TRUE; }
LONG_PTR GetWindowLongPtrW(HWND w, int i) { if (!w) return 0; return i == GWLP_USERDATA ? w->user : i == GWL_STYLE ? w->style : i == GWL_EXSTYLE ? w->exstyle : 0; }
LONG_PTR SetWindowLongPtrW(HWND w, int i, LONG_PTR v) { if (!w) return 0; LONG_PTR o = GetWindowLongPtrW(w, i); if (i == GWLP_USERDATA) w->user = v; else if (i == GWL_STYLE) w->style = v; else if (i == GWL_EXSTYLE) w->exstyle = v; return o; }
BOOL SetWindowTextW(HWND, LPCWSTR) { return TRUE; }
BOOL AdjustWindowRect(LPRECT, DWORD, BOOL) { return TRUE; }
BOOL AdjustWindowRectEx(LPRECT, DWORD, BOOL, DWORD) { return TRUE; }
BOOL AdjustWindowRectExForDpi(LPRECT, DWORD, BOOL, DWORD, UINT) { return TRUE; }
BOOL ClientToScreen(HWND, LPPOINT) { return TRUE; }
BOOL ScreenToClient(HWND, LPPOINT) { return TRUE; }
BOOL InvalidateRect(HWND w, const RECT*, BOOL) { if (w) w->dirty = true; else if (theWindow) theWindow->dirty = true; return TRUE; }
BOOL UpdateWindow(HWND w) { if (w && w->dirty && w->proc) { w->dirty = false; w->proc(w, WM_PAINT, 0, 0); } return TRUE; }
BOOL ValidateRect(HWND w, const RECT*) { if (w) w->dirty = false; return TRUE; }
HDC BeginPaint(HWND w, PAINTSTRUCT* ps) { HDC dc = GetDC(w); if (ps) { std::memset(ps, 0, sizeof *ps); ps->hdc = dc; ps->rcPaint = RECT{0, 0, screenW, screenH}; } if (w) w->dirty = false; return dc; }
BOOL EndPaint(HWND w, const PAINTSTRUCT*) { if (w) misterPresent(w->screen.bits, w->screen.w, w->screen.h); return TRUE; }
void compatPollInput();   // at_mister.cpp
BOOL PeekMessageW(MSG* m, HWND, UINT, UINT, UINT remove) {
    compatPollInput();
    std::lock_guard g(messageLock);
    if (!messages.empty()) { *m = messages.front(); if (remove & PM_REMOVE) messages.pop_front(); return TRUE; }
    if (quitPosted) { std::memset(m, 0, sizeof *m); m->message = WM_QUIT; if (remove & PM_REMOVE) quitPosted = false; return TRUE; }
    if (theWindow && theWindow->dirty) { std::memset(m, 0, sizeof *m); m->hwnd = theWindow; m->message = WM_PAINT; return TRUE; }
    return FALSE;
}
BOOL GetMessageW(MSG* m, HWND w, UINT a, UINT b) { while (!PeekMessageW(m, w, a, b, PM_REMOVE)) Sleep(1); return m->message != WM_QUIT; }
BOOL TranslateMessage(const MSG*) { return TRUE; }
LRESULT DispatchMessageW(const MSG* m) {
    HWND w = m->hwnd ? m->hwnd : theWindow; if (!w || !w->proc) return 0;
    if (m->message == WM_PAINT && !w->dirty) return 0;
    if (m->message == WM_PAINT) w->dirty = false, w->dirty = true;   // BeginPaint clears it
    return w->proc(w, m->message, m->wParam, m->lParam);
}
BOOL PostMessageW(HWND w, UINT msg, WPARAM wp, LPARAM lp) { MSG m{}; m.hwnd = w ? w : theWindow; m.message = msg; m.wParam = wp; m.lParam = lp; std::lock_guard g(messageLock); messages.push_back(m); return TRUE; }
LRESULT SendMessageW(HWND w, UINT msg, WPARAM wp, LPARAM lp) { HWND t = w ? w : theWindow; return t && t->proc ? t->proc(t, msg, wp, lp) : 0; }
void PostQuitMessage(int) { std::lock_guard g(messageLock); quitPosted = true; }
DWORD MsgWaitForMultipleObjectsEx(DWORD, const HANDLE*, DWORD ms, DWORD, DWORD) {
    if (ms && ms != INFINITE) std::this_thread::sleep_for(std::chrono::microseconds(std::min<DWORD>(ms, 50) * 1000));
    return WAIT_TIMEOUT;
}
HWND SetCapture(HWND w) { auto o = capture; capture = w; return o; }
BOOL ReleaseCapture() { capture = nullptr; return TRUE; }
HWND GetCapture() { return capture; }
BOOL ClipCursor(const RECT*) { return TRUE; }
int ShowCursor(BOOL show) { return show ? 0 : -1; }
HCURSOR SetCursor(HCURSOR c) { return c; }
HCURSOR LoadCursorW(HINSTANCE, LPCWSTR) { return nullptr; }
HICON LoadIconW(HINSTANCE, LPCWSTR) { return nullptr; }
BOOL GetCursorPos(LPPOINT p) { if (p) *p = POINT{screenW / 2, screenH / 2}; return TRUE; }
BOOL SetCursorPos(int, int) { return TRUE; }
short GetAsyncKeyState(int vk) { return vk > 0 && vk < 256 && keyDown[vk] ? short(0x8000) : 0; }
short GetKeyState(int vk) { return GetAsyncKeyState(vk); }
UINT MapVirtualKeyW(UINT vk, UINT) { return vk; }
int GetKeyNameTextW(LONG l, LPWSTR out, int n) {
    int vk = int((l >> 16) & 255); wchar_t name[32];
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) swprintf(name, 32, L"%lc", wchar_t(vk));
    else if (vk >= VK_F1 && vk <= VK_F12) swprintf(name, 32, L"F%d", vk - VK_F1 + 1);
    else swprintf(name, 32, L"Key %d", vk);
    if (out && n > 0) { wcsncpy(out, name, size_t(n - 1)); out[n - 1] = 0; } return int(wcslen(name));
}
int GetSystemMetrics(int i) { return i == SM_CXSCREEN || i == SM_CXVIRTUALSCREEN ? screenW : i == SM_CYSCREEN || i == SM_CYVIRTUALSCREEN ? screenH : 0; }
int MessageBoxA(HWND, LPCSTR text, LPCSTR title, UINT) { std::fprintf(stderr, "%s: %s\n", title ? title : "", text ? text : ""); return 1; }
int MessageBoxW(HWND, LPCWSTR text, LPCWSTR title, UINT) { std::fprintf(stderr, "%ls: %ls\n", title ? title : L"", text ? text : L""); return 1; }
BOOL RegisterRawInputDevices(const RAWINPUTDEVICE*, UINT, UINT) { return TRUE; }
UINT GetRawInputData(HRAWINPUT, UINT, LPVOID, UINT* size, UINT) { if (size) *size = 0; return 0; }
BOOL EnumDisplayMonitors(HDC, LPCRECT, MONITORENUMPROC proc, LPARAM l) { RECT r{0, 0, screenW, screenH}; if (proc) proc((HMONITOR)1, nullptr, &r, l); return TRUE; }
BOOL GetMonitorInfoW(HMONITOR, MONITORINFO* m) { if (!m) return FALSE; m->rcMonitor = m->rcWork = RECT{0, 0, screenW, screenH}; m->dwFlags = MONITORINFOF_PRIMARY; return TRUE; }
HMONITOR MonitorFromWindow(HWND, DWORD) { return (HMONITOR)1; }
BOOL EnumDisplayDevicesW(LPCWSTR, DWORD i, DISPLAY_DEVICEW* d, DWORD) { if (i || !d) return FALSE; wcscpy(d->DeviceName, L"MiSTer"); wcscpy(d->DeviceString, L"MiSTer"); d->StateFlags = DISPLAY_DEVICE_PRIMARY_DEVICE | DISPLAY_DEVICE_ATTACHED_TO_DESKTOP; return TRUE; }
BOOL EnumDisplaySettingsW(LPCWSTR, DWORD, DEVMODEW* d) { if (!d) return FALSE; d->dmPelsWidth = DWORD(screenW); d->dmPelsHeight = DWORD(screenH); d->dmBitsPerPel = 32; d->dmDisplayFrequency = 60; return TRUE; }
LONG ChangeDisplaySettingsExW(LPCWSTR, DEVMODEW*, HWND, DWORD, LPVOID) { return DISP_CHANGE_SUCCESSFUL; }
BOOL SetProcessDPIAware() { return TRUE; }
BOOL SetProcessDpiAwarenessContext(HANDLE) { return TRUE; }
UINT GetDpiForWindow(HWND) { return 96; }
HRESULT GetDpiForMonitor(HMONITOR, int, UINT* x, UINT* y) { if (x) *x = 96; if (y) *y = 96; return S_OK; }
BOOL OpenClipboard(HWND) { return FALSE; }
BOOL CloseClipboard() { return TRUE; }
BOOL EmptyClipboard() { return TRUE; }
HANDLE GetClipboardData(UINT) { return nullptr; }
HANDLE SetClipboardData(UINT, HANDLE) { return nullptr; }
HGLOBAL GlobalAlloc(UINT, SIZE_T n) { auto* p = static_cast<SIZE_T*>(std::calloc(1, n + sizeof(SIZE_T))); if (!p) return nullptr; *p = n; return p; }
LPVOID GlobalLock(HGLOBAL h) { return h ? static_cast<SIZE_T*>(h) + 1 : nullptr; }
BOOL GlobalUnlock(HGLOBAL) { return TRUE; }
SIZE_T GlobalSize(HGLOBAL h) { return h ? *static_cast<SIZE_T*>(h) : 0; }
HGLOBAL GlobalFree(HGLOBAL h) { std::free(h); return nullptr; }
HLOCAL LocalFree(HLOCAL) { return nullptr; }   // CommandLineToArgvW's array is kept
HINSTANCE ShellExecuteW(HWND, LPCWSTR, LPCWSTR, LPCWSTR, LPCWSTR, int) { return (HINSTANCE)1; }
HINSTANCE ShellExecuteW(HWND, LPCWSTR, const char*, LPCWSTR, LPCWSTR, int) { return (HINSTANCE)1; }

// ---------------------------------------------------------------- command line
static std::wstring commandLine;
static std::vector<std::wstring> argWords;
static std::vector<wchar_t*> argPointers;
static std::wstring widen(const std::string& s) { std::wstring w(s.size() + 1, 0); int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), w.data(), int(w.size())); w.resize(size_t(std::max(0, n))); return w; }
static std::string narrow(const std::wstring& w) { std::string s(w.size() * 3 + 1, 0); int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), s.data(), int(s.size()), nullptr, nullptr); s.resize(size_t(std::max(0, n))); return s; }
static std::string exePath;
void compatSetArgs(int argc, char** argv, const std::string& exe) {
    exePath = exe; argWords.clear();
    for (int i = 0; i < argc; ++i) argWords.push_back(widen(argv[i]));
    commandLine.clear();
    for (auto& w : argWords) { if (!commandLine.empty()) commandLine += L' '; commandLine += w.find(L' ') != std::wstring::npos ? L"\"" + w + L"\"" : w; }
}
LPWSTR GetCommandLineW() { return commandLine.data(); }
LPWSTR* CommandLineToArgvW(LPCWSTR, int* n) {
    argPointers.clear(); for (auto& w : argWords) argPointers.push_back(w.data()); argPointers.push_back(nullptr);
    if (n) *n = int(argWords.size()); return argPointers.data();
}

// ---------------------------------------------------------------- kernel
static auto clockStart = std::chrono::steady_clock::now();
ULONGLONG GetTickCount64() { return ULONGLONG(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - clockStart).count()) + 100000; }
DWORD GetTickCount() { return DWORD(GetTickCount64()); }
BOOL QueryPerformanceCounter(LARGE_INTEGER* c) { c->QuadPart = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); return TRUE; }
BOOL QueryPerformanceFrequency(LARGE_INTEGER* f) { f->QuadPart = 1000000; return TRUE; }
void Sleep(DWORD ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
static void fillTime(SYSTEMTIME* st, bool local) {
    timeval tv; gettimeofday(&tv, nullptr); time_t t = tv.tv_sec; tm r; if (local) localtime_r(&t, &r); else gmtime_r(&t, &r);
    st->wYear = WORD(r.tm_year + 1900); st->wMonth = WORD(r.tm_mon + 1); st->wDayOfWeek = WORD(r.tm_wday); st->wDay = WORD(r.tm_mday);
    st->wHour = WORD(r.tm_hour); st->wMinute = WORD(r.tm_min); st->wSecond = WORD(r.tm_sec); st->wMilliseconds = WORD(tv.tv_usec / 1000);
}
void GetLocalTime(SYSTEMTIME* st) { fillTime(st, true); }
void GetSystemTime(SYSTEMTIME* st) { fillTime(st, false); }
void GetSystemTimeAsFileTime(FILETIME* f) {
    timeval tv; gettimeofday(&tv, nullptr); ULONGLONG v = (ULONGLONG(tv.tv_sec) + 11644473600ULL) * 10000000ULL + ULONGLONG(tv.tv_usec) * 10;
    f->dwLowDateTime = DWORD(v); f->dwHighDateTime = DWORD(v >> 32);
}
LONG CompareFileTime(const FILETIME* a, const FILETIME* b) {
    ULONGLONG x = (ULONGLONG(a->dwHighDateTime) << 32) | a->dwLowDateTime, y = (ULONGLONG(b->dwHighDateTime) << 32) | b->dwLowDateTime;
    return x < y ? -1 : x > y ? 1 : 0;
}
DWORD GetCurrentProcessId() { return DWORD(getpid()); }
DWORD GetCurrentThreadId() { return DWORD(std::hash<std::thread::id>{}(std::this_thread::get_id())); }
HANDLE GetCurrentProcess() { return (HANDLE)(intptr_t)-1; }
HANDLE GetCurrentThread() { return (HANDLE)(intptr_t)-2; }
BOOL SetThreadPriority(HANDLE, int) { return TRUE; }
static thread_local DWORD lastError = 0;
DWORD GetLastError() { return lastError; }
void SetLastError(DWORD e) { lastError = e; }
HMODULE GetModuleHandleW(LPCWSTR) { return nullptr; }   // so every GetProcAddress lookup of an optional Windows function fails
BOOL GetModuleHandleExW(DWORD, LPCWSTR, HMODULE* m) { if (m) *m = nullptr; return FALSE; }
DWORD GetModuleFileNameW(HMODULE, LPWSTR out, DWORD n) {
    std::wstring w = widen(exePath); if (!out || !n) return 0;
    wcsncpy(out, w.c_str(), n - 1); out[n - 1] = 0; return DWORD(std::min<size_t>(w.size(), n - 1));
}
HMODULE LoadLibraryExW(LPCWSTR, HANDLE, DWORD) { return nullptr; }
HMODULE LoadLibraryW(LPCWSTR) { return nullptr; }
FARPROC GetProcAddress(HMODULE, LPCSTR) { return nullptr; }
BOOL FreeLibrary(HMODULE) { return TRUE; }
DWORD GetEnvironmentVariableW(LPCWSTR name, LPWSTR out, DWORD n) {
    const char* v = std::getenv(narrow(name).c_str()); if (!v) { lastError = 203; return 0; }
    std::wstring w = widen(v); if (!out || n <= w.size()) return DWORD(w.size() + 1);
    wcscpy(out, w.c_str()); return DWORD(w.size());
}
wchar_t* _wgetenv(const wchar_t* name) {
    static thread_local std::wstring value; const char* v = std::getenv(narrow(name).c_str()); if (!v) return nullptr; value = widen(v); return value.data();
}
BOOL GetUserNameW(LPWSTR out, LPDWORD n) { const wchar_t* u = L"mister"; if (!out || !n || *n < 7) return FALSE; wcscpy(out, u); *n = 7; return TRUE; }
DWORD GetVersion() { return 0x0A; }
void GetNativeSystemInfo(SYSTEM_INFO* s) { std::memset(s, 0, sizeof *s); s->dwNumberOfProcessors = DWORD(std::max(1u, std::thread::hardware_concurrency())); s->dwPageSize = 4096; }
BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX* m) {
    struct sysinfo i; if (sysinfo(&i)) return FALSE;
    m->ullTotalPhys = ULONGLONG(i.totalram) * i.mem_unit; m->ullAvailPhys = ULONGLONG(i.freeram) * i.mem_unit; m->dwMemoryLoad = m->ullTotalPhys ? DWORD(100 - m->ullAvailPhys * 100 / m->ullTotalPhys) : 0; return TRUE;
}
int WideCharToMultiByte(UINT, DWORD, LPCWSTR in, int n, LPSTR out, int size, LPCSTR, BOOL*) {
    if (!in) return 0; if (n < 0) n = int(wcslen(in)) + 1;
    std::string s;
    for (int i = 0; i < n; ++i) {
        unsigned u = unsigned(in[i]);
        if (u < 0x80) s += char(u);
        else if (u < 0x800) { s += char(0xC0 | (u >> 6)); s += char(0x80 | (u & 63)); }
        else if (u < 0x10000) { s += char(0xE0 | (u >> 12)); s += char(0x80 | ((u >> 6) & 63)); s += char(0x80 | (u & 63)); }
        else { s += char(0xF0 | (u >> 18)); s += char(0x80 | ((u >> 12) & 63)); s += char(0x80 | ((u >> 6) & 63)); s += char(0x80 | (u & 63)); }
    }
    if (!out || !size) return int(s.size());
    int m = std::min<int>(size, int(s.size())); std::memcpy(out, s.data(), size_t(m)); return m;
}
int MultiByteToWideChar(UINT, DWORD, LPCSTR in, int n, LPWSTR out, int size) {
    if (!in) return 0; if (n < 0) n = int(std::strlen(in)) + 1;
    std::wstring w; auto* p = reinterpret_cast<const unsigned char*>(in); int i = 0;
    while (i < n) {
        unsigned c = p[i++], u = c, extra = 0;
        if (c >= 0xF0) { u = c & 7; extra = 3; } else if (c >= 0xE0) { u = c & 15; extra = 2; } else if (c >= 0xC0) { u = c & 31; extra = 1; }
        while (extra-- && i < n) u = (u << 6) | (p[i++] & 63);
        w += wchar_t(u);
    }
    if (!out || !size) return int(w.size());
    int m = std::min<int>(size, int(w.size())); std::memcpy(out, w.data(), size_t(m) * sizeof(wchar_t)); return m;
}
// files: a HANDLE is a FILE*
static std::string pathOf(LPCWSTR p) { return narrow(p ? p : L""); }
HANDLE CreateFileW(const char* path, DWORD access, DWORD, SECURITY_ATTRIBUTES*, DWORD disposition, DWORD, HANDLE) {
    const char* mode = "rb";
    if (access & FILE_APPEND_DATA) mode = "ab";
    else if (access & GENERIC_WRITE) mode = disposition == OPEN_EXISTING ? "r+b" : disposition == OPEN_ALWAYS ? "ab" : "wb";
    FILE* f = std::fopen(path, mode); if (!f) { lastError = ERROR_FILE_NOT_FOUND; return INVALID_HANDLE_VALUE; }
    return f;
}
HANDLE CreateFileW(LPCWSTR p, DWORD a, DWORD s, SECURITY_ATTRIBUTES* sa, DWORD d, DWORD f, HANDLE t) { return CreateFileW(pathOf(p).c_str(), a, s, sa, d, f, t); }
BOOL WriteFile(HANDLE h, LPCVOID data, DWORD n, LPDWORD done, void*) {
    if (!h || h == INVALID_HANDLE_VALUE) return FALSE; size_t w = std::fwrite(data, 1, n, static_cast<FILE*>(h)); if (done) *done = DWORD(w); return w == n;
}
BOOL ReadFile(HANDLE h, LPVOID data, DWORD n, LPDWORD done, void*) {
    if (!h || h == INVALID_HANDLE_VALUE) return FALSE; size_t r = std::fread(data, 1, n, static_cast<FILE*>(h)); if (done) *done = DWORD(r); return TRUE;
}
BOOL FlushFileBuffers(HANDLE h) { return h && h != INVALID_HANDLE_VALUE && std::fflush(static_cast<FILE*>(h)) == 0; }
struct CompatEvent { std::mutex m; std::condition_variable c; bool set = false, manual = false; };
static std::mutex handleKinds; static std::vector<void*> events;
static bool isEvent(HANDLE h) { std::lock_guard g(handleKinds); return std::find(events.begin(), events.end(), h) != events.end(); }
BOOL CloseHandle(HANDLE h) {
    if (!h || h == INVALID_HANDLE_VALUE) return FALSE;
    if (isEvent(h)) { { std::lock_guard g(handleKinds); events.erase(std::find(events.begin(), events.end(), h)); } delete static_cast<CompatEvent*>(h); return TRUE; }
    if (h == GetCurrentProcess() || h == GetCurrentThread()) return TRUE;
    std::fclose(static_cast<FILE*>(h)); return TRUE;
}
BOOL CreateDirectoryW(const char* p, SECURITY_ATTRIBUTES*) { if (mkdir(p, 0755) == 0) return TRUE; lastError = errno == EEXIST ? ERROR_ALREADY_EXISTS : 3; return FALSE; }
BOOL CreateDirectoryW(LPCWSTR p, SECURITY_ATTRIBUTES* s) { return CreateDirectoryW(pathOf(p).c_str(), s); }
BOOL CopyFileW(const char* a, const char* b, BOOL failIfExists) {
    std::error_code ec; fs::copy_file(a, b, failIfExists ? fs::copy_options::none : fs::copy_options::overwrite_existing, ec); return !ec;
}
BOOL CopyFileW(LPCWSTR a, LPCWSTR b, BOOL f) { return CopyFileW(pathOf(a).c_str(), pathOf(b).c_str(), f); }
BOOL MoveFileExW(const char* a, const char* b, DWORD flags) {
    if (std::rename(a, b) == 0) { if (flags & MOVEFILE_WRITE_THROUGH) sync(); return TRUE; }
    std::error_code ec; fs::copy_file(a, b, fs::copy_options::overwrite_existing, ec); if (ec) return FALSE; fs::remove(a, ec); return TRUE;
}
BOOL MoveFileExW(LPCWSTR a, LPCWSTR b, DWORD f) { return MoveFileExW(pathOf(a).c_str(), pathOf(b).c_str(), f); }
BOOL DeleteFileW(const char* p) { return std::remove(p) == 0; }
BOOL DeleteFileW(LPCWSTR p) { return DeleteFileW(pathOf(p).c_str()); }
BOOL GetFileAttributesExW(const char* p, GET_FILEEX_INFO_LEVELS, LPVOID out) {
    struct stat st; if (stat(p, &st)) return FALSE;
    auto* d = static_cast<WIN32_FILE_ATTRIBUTE_DATA*>(out); std::memset(d, 0, sizeof *d);
    d->dwFileAttributes = S_ISDIR(st.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
    ULONGLONG v = (ULONGLONG(st.st_mtime) + 11644473600ULL) * 10000000ULL;
    d->ftLastWriteTime.dwLowDateTime = DWORD(v); d->ftLastWriteTime.dwHighDateTime = DWORD(v >> 32); d->ftCreationTime = d->ftLastAccessTime = d->ftLastWriteTime;
    d->nFileSizeLow = DWORD(st.st_size); d->nFileSizeHigh = DWORD(ULONGLONG(st.st_size) >> 32); return TRUE;
}
BOOL GetFileAttributesExW(LPCWSTR p, GET_FILEEX_INFO_LEVELS l, LPVOID o) { return GetFileAttributesExW(pathOf(p).c_str(), l, o); }
FILE* compat_wfopen(const char* p, const wchar_t* mode) { return std::fopen(p, narrow(mode).c_str()); }
FILE* compat_wfopen(const wchar_t* p, const wchar_t* mode) { return compat_wfopen(pathOf(p).c_str(), mode); }
void InitializeCriticalSection(CRITICAL_SECTION* c) { c->impl = new std::recursive_mutex; }
void DeleteCriticalSection(CRITICAL_SECTION* c) { delete static_cast<std::recursive_mutex*>(c->impl); c->impl = nullptr; }
void EnterCriticalSection(CRITICAL_SECTION* c) { if (!c->impl) InitializeCriticalSection(c); static_cast<std::recursive_mutex*>(c->impl)->lock(); }
void LeaveCriticalSection(CRITICAL_SECTION* c) { if (c->impl) static_cast<std::recursive_mutex*>(c->impl)->unlock(); }
LONG InterlockedExchange(volatile LONG* p, LONG v) { return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST); }
LONG InterlockedIncrement(volatile LONG* p) { return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST); }
LONG InterlockedDecrement(volatile LONG* p) { return __atomic_sub_fetch(p, 1, __ATOMIC_SEQ_CST); }
HANDLE CreateEventW(SECURITY_ATTRIBUTES*, BOOL manual, BOOL initial, LPCWSTR) {
    auto* e = new CompatEvent; e->manual = manual; e->set = initial; std::lock_guard g(handleKinds); events.push_back(e); return e;
}
BOOL SetEvent(HANDLE h) { if (!isEvent(h)) return FALSE; auto* e = static_cast<CompatEvent*>(h); { std::lock_guard g(e->m); e->set = true; } e->c.notify_all(); return TRUE; }
BOOL ResetEvent(HANDLE h) { if (!isEvent(h)) return FALSE; auto* e = static_cast<CompatEvent*>(h); std::lock_guard g(e->m); e->set = false; return TRUE; }
DWORD WaitForSingleObject(HANDLE h, DWORD ms) {
    if (!isEvent(h)) { if (ms && ms != INFINITE) Sleep(std::min<DWORD>(ms, 20)); return WAIT_OBJECT_0; }
    auto* e = static_cast<CompatEvent*>(h); std::unique_lock g(e->m);
    bool ok = ms == INFINITE ? (e->c.wait(g, [&] { return e->set; }), true) : e->c.wait_for(g, std::chrono::milliseconds(ms), [&] { return e->set; });
    if (!ok) return WAIT_TIMEOUT; if (!e->manual) e->set = false; return WAIT_OBJECT_0;
}
// waitable timers: the frame pacer sets one and waits on it; here the wait just sleeps the time asked
static thread_local LONGLONG timerDue = 0;
HANDLE CreateWaitableTimerW(SECURITY_ATTRIBUTES*, BOOL, LPCWSTR) { return CreateEventW(nullptr, FALSE, FALSE, nullptr); }
HANDLE CreateWaitableTimerExW(SECURITY_ATTRIBUTES*, LPCWSTR, DWORD, DWORD) { return CreateEventW(nullptr, FALSE, FALSE, nullptr); }
BOOL SetWaitableTimer(HANDLE h, const LARGE_INTEGER* due, LONG, void*, LPVOID, BOOL) {
    // relative (negative, 100 ns units): sleep it now, so the wait that follows returns at once
    if (due && due->QuadPart < 0) std::this_thread::sleep_for(std::chrono::microseconds(-due->QuadPart / 10));
    timerDue = 0; SetEvent(h); return TRUE;
}
BOOL CreateProcessW(LPCWSTR, LPWSTR, SECURITY_ATTRIBUTES*, SECURITY_ATTRIBUTES*, BOOL, DWORD, LPVOID, LPCWSTR, STARTUPINFOW*, PROCESS_INFORMATION*) { return FALSE; }
BOOL TerminateProcess(HANDLE, UINT) { return FALSE; }
BOOL GetExitCodeProcess(HANDLE, LPDWORD c) { if (c) *c = 0; return FALSE; }
HANDLE CreateNamedPipeW(LPCWSTR, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, SECURITY_ATTRIBUTES*) { return INVALID_HANDLE_VALUE; }
BOOL ConnectNamedPipe(HANDLE, void*) { return FALSE; }
BOOL PeekNamedPipe(HANDLE, LPVOID, DWORD, LPDWORD, LPDWORD, LPDWORD) { return FALSE; }
BOOL GetNamedPipeClientProcessId(HANDLE, ULONG*) { return FALSE; }
BOOL SetThreadStackGuarantee(ULONG*) { return TRUE; }
HRESULT CoInitializeEx(LPVOID, DWORD) { return S_OK; }
void CoUninitialize() {}
HRESULT CoCreateGuid(GUID* g) { for (auto* p = reinterpret_cast<unsigned char*>(g); p < reinterpret_cast<unsigned char*>(g + 1); ++p) *p = (unsigned char)std::rand(); return S_OK; }
BOOL EqualRect(const RECT* a, const RECT* b) { return a && b && a->left == b->left && a->top == b->top && a->right == b->right && a->bottom == b->bottom; }
BOOL PtInRect(const RECT* r, POINT p) { return r && p.x >= r->left && p.x < r->right && p.y >= r->top && p.y < r->bottom; }
BOOL SetRect(LPRECT r, int l, int t, int rt, int b) { if (!r) return FALSE; *r = RECT{l, t, rt, b}; return TRUE; }
BOOL OffsetRect(LPRECT r, int x, int y) { if (!r) return FALSE; r->left += x; r->right += x; r->top += y; r->bottom += y; return TRUE; }
BOOL InflateRect(LPRECT r, int x, int y) { if (!r) return FALSE; r->left -= x; r->right += x; r->top -= y; r->bottom += y; return TRUE; }
BOOL IntersectRect(LPRECT o, const RECT* a, const RECT* b) {
    RECT r{std::max(a->left, b->left), std::max(a->top, b->top), std::min(a->right, b->right), std::min(a->bottom, b->bottom)};
    if (r.left >= r.right || r.top >= r.bottom) { *o = RECT{}; return FALSE; } *o = r; return TRUE;
}
