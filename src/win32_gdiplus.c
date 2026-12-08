#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN

#include "win32_gdiplus.h"

#ifndef LOAD_LIBRARY_SEARCH_SYSTEM32
#define LOAD_LIBRARY_SEARCH_SYSTEM32 0x00000800u
#endif

#include <stdlib.h>
#include <string.h>

typedef struct {
    UINT32 GdiplusVersion;
    void  *DebugEventCallback;
    BOOL   SuppressBackgroundThread;
    BOOL   SuppressExternalCodecs;
} gp_gdip_startup_in_t;

typedef struct {
    float X;
    float Y;
} gp_gdip_pointf_t;

typedef INT  (WINAPI *pfn_GdiplusStartup)(ULONG_PTR *, const gp_gdip_startup_in_t *, void *);
typedef VOID (WINAPI *pfn_GdiplusShutdown)(ULONG_PTR);
typedef INT  (WINAPI *pfn_GdipCreateFromHDC)(HDC, void **);
typedef INT  (WINAPI *pfn_GdipDeleteGraphics)(void *);
typedef INT  (WINAPI *pfn_GdipSetSmoothingMode)(void *, INT);
typedef INT  (WINAPI *pfn_GdipCreatePath)(INT, void **);
typedef INT  (WINAPI *pfn_GdipDeletePath)(void *);
typedef INT  (WINAPI *pfn_GdipAddPathArc)(void *, float, float, float, float, float, float);
typedef INT  (WINAPI *pfn_GdipClosePathFigure)(void *);
typedef INT  (WINAPI *pfn_GdipCreateSolidFill)(UINT32, void **);
typedef INT  (WINAPI *pfn_GdipDeleteBrush)(void *);
typedef INT  (WINAPI *pfn_GdipFillPath)(void *, void *, void *);
typedef INT  (WINAPI *pfn_GdipCreatePen1)(UINT32, float, INT, void **);
typedef INT  (WINAPI *pfn_GdipDeletePen)(void *);
typedef INT  (WINAPI *pfn_GdipSetPenLineJoin)(void *, INT);
typedef INT  (WINAPI *pfn_GdipSetPenStartCap)(void *, INT);
typedef INT  (WINAPI *pfn_GdipSetPenEndCap)(void *, INT);
typedef INT  (WINAPI *pfn_GdipDrawPath)(void *, void *, void *);
typedef INT  (WINAPI *pfn_GdipFillEllipse)(void *, void *, float, float, float, float);
typedef INT  (WINAPI *pfn_GdipDrawLines)(void *, void *, const gp_gdip_pointf_t *, INT);
typedef INT  (WINAPI *pfn_GdipFillPolygon)(void *, void *, const gp_gdip_pointf_t *, INT, INT);

static HMODULE   g_gdip_dll   = NULL;
static ULONG_PTR g_gdip_token = 0;
static int       g_gdip_refs  = 0;
static bool      g_gdip_ok    = false;

static pfn_GdiplusStartup      fn_startup       = NULL;
static pfn_GdiplusShutdown     fn_shutdown      = NULL;
static pfn_GdipCreateFromHDC   fn_create_hdc    = NULL;
static pfn_GdipDeleteGraphics  fn_del_gfx       = NULL;
static pfn_GdipSetSmoothingMode fn_set_smooth   = NULL;
static pfn_GdipCreatePath      fn_create_path   = NULL;
static pfn_GdipDeletePath      fn_del_path      = NULL;
static pfn_GdipAddPathArc      fn_add_arc       = NULL;
static pfn_GdipClosePathFigure fn_close_fig     = NULL;
static pfn_GdipCreateSolidFill fn_create_brush  = NULL;
static pfn_GdipDeleteBrush     fn_del_brush     = NULL;
static pfn_GdipFillPath        fn_fill_path     = NULL;
static pfn_GdipCreatePen1      fn_create_pen    = NULL;
static pfn_GdipDeletePen       fn_del_pen       = NULL;
static pfn_GdipSetPenLineJoin  fn_set_join      = NULL;
static pfn_GdipSetPenStartCap  fn_set_scap      = NULL;
static pfn_GdipSetPenEndCap    fn_set_ecap      = NULL;
static pfn_GdipDrawPath        fn_draw_path     = NULL;
static pfn_GdipFillEllipse     fn_fill_ellipse  = NULL;
static pfn_GdipDrawLines       fn_draw_lines    = NULL;
static pfn_GdipFillPolygon     fn_fill_poly     = NULL;

static void bind_sym(HMODULE dll, const char *name, void *dst, size_t sz) {
    FARPROC sym = GetProcAddress(dll, name);
    if (sym) memcpy(dst, &sym, sz);
}

static UINT32 make_argb(COLORREF rgb, uint8_t alpha) {
    return ((UINT32)alpha << 24) |
           ((UINT32)GetRValue(rgb) << 16) |
           ((UINT32)GetGValue(rgb) << 8) |
           (UINT32)GetBValue(rgb);
}

bool gp_gfx_init(void) {
    gp_gdip_startup_in_t in;
    if (g_gdip_refs > 0) {
        g_gdip_refs++;
        return g_gdip_ok;
    }
    g_gdip_refs = 1;
    g_gdip_dll = LoadLibraryExW(L"gdiplus.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!g_gdip_dll) {
        g_gdip_ok = false;
        return false;
    }
    bind_sym(g_gdip_dll, "GdiplusStartup",      &fn_startup,      sizeof(fn_startup));
    bind_sym(g_gdip_dll, "GdiplusShutdown",     &fn_shutdown,     sizeof(fn_shutdown));
    bind_sym(g_gdip_dll, "GdipCreateFromHDC",   &fn_create_hdc,   sizeof(fn_create_hdc));
    bind_sym(g_gdip_dll, "GdipDeleteGraphics",  &fn_del_gfx,      sizeof(fn_del_gfx));
    bind_sym(g_gdip_dll, "GdipSetSmoothingMode",&fn_set_smooth,   sizeof(fn_set_smooth));
    bind_sym(g_gdip_dll, "GdipCreatePath",      &fn_create_path,  sizeof(fn_create_path));
    bind_sym(g_gdip_dll, "GdipDeletePath",      &fn_del_path,     sizeof(fn_del_path));
    bind_sym(g_gdip_dll, "GdipAddPathArc",      &fn_add_arc,      sizeof(fn_add_arc));
    bind_sym(g_gdip_dll, "GdipClosePathFigure", &fn_close_fig,    sizeof(fn_close_fig));
    bind_sym(g_gdip_dll, "GdipCreateSolidFill", &fn_create_brush, sizeof(fn_create_brush));
    bind_sym(g_gdip_dll, "GdipDeleteBrush",     &fn_del_brush,    sizeof(fn_del_brush));
    bind_sym(g_gdip_dll, "GdipFillPath",        &fn_fill_path,    sizeof(fn_fill_path));
    bind_sym(g_gdip_dll, "GdipCreatePen1",      &fn_create_pen,   sizeof(fn_create_pen));
    bind_sym(g_gdip_dll, "GdipDeletePen",       &fn_del_pen,      sizeof(fn_del_pen));
    bind_sym(g_gdip_dll, "GdipSetPenLineJoin",  &fn_set_join,     sizeof(fn_set_join));
    bind_sym(g_gdip_dll, "GdipSetPenStartCap",  &fn_set_scap,     sizeof(fn_set_scap));
    bind_sym(g_gdip_dll, "GdipSetPenEndCap",    &fn_set_ecap,     sizeof(fn_set_ecap));
    bind_sym(g_gdip_dll, "GdipDrawPath",        &fn_draw_path,    sizeof(fn_draw_path));
    bind_sym(g_gdip_dll, "GdipFillEllipse",     &fn_fill_ellipse, sizeof(fn_fill_ellipse));
    bind_sym(g_gdip_dll, "GdipDrawLines",       &fn_draw_lines,   sizeof(fn_draw_lines));
    bind_sym(g_gdip_dll, "GdipFillPolygon",     &fn_fill_poly,    sizeof(fn_fill_poly));

    if (!fn_startup || !fn_shutdown || !fn_create_hdc || !fn_del_gfx ||
        !fn_set_smooth || !fn_create_path || !fn_del_path || !fn_add_arc ||
        !fn_close_fig || !fn_create_brush || !fn_del_brush || !fn_fill_path ||
        !fn_create_pen || !fn_del_pen || !fn_draw_path || !fn_fill_ellipse ||
        !fn_draw_lines || !fn_fill_poly) {
        FreeLibrary(g_gdip_dll);
        g_gdip_dll = NULL;
        g_gdip_ok = false;
        return false;
    }

    memset(&in, 0, sizeof(in));
    in.GdiplusVersion = 1u;
    if (fn_startup(&g_gdip_token, &in, NULL) != 0) {
        FreeLibrary(g_gdip_dll);
        g_gdip_dll = NULL;
        g_gdip_ok = false;
        return false;
    }
    g_gdip_ok = true;
    return true;
}

void gp_gfx_shutdown(void) {
    if (g_gdip_refs <= 0) return;
    g_gdip_refs--;
    if (g_gdip_refs == 0) {
        if (g_gdip_ok && fn_shutdown) {
            fn_shutdown(g_gdip_token);
        }
        g_gdip_ok = false;
        g_gdip_token = 0;
        fn_startup = NULL; fn_shutdown = NULL; fn_create_hdc = NULL; fn_del_gfx = NULL;
        fn_set_smooth = NULL; fn_create_path = NULL; fn_del_path = NULL; fn_add_arc = NULL;
        fn_close_fig = NULL; fn_create_brush = NULL; fn_del_brush = NULL; fn_fill_path = NULL;
        fn_create_pen = NULL; fn_del_pen = NULL; fn_set_join = NULL; fn_set_scap = NULL;
        fn_set_ecap = NULL; fn_draw_path = NULL; fn_fill_ellipse = NULL; fn_draw_lines = NULL;
        fn_fill_poly = NULL;
        if (g_gdip_dll) {
            FreeLibrary(g_gdip_dll);
            g_gdip_dll = NULL;
        }
    }
}

static void *build_round_rect_path(float x, float y, float w, float h, float r) {
    void *path = NULL;
    float d;
    if (w <= 0.0f || h <= 0.0f) return NULL;
    if (r < 0.0f) r = 0.0f;
    if (r * 2.0f > w) r = w * 0.5f;
    if (r * 2.0f > h) r = h * 0.5f;
    d = r * 2.0f;
    if (d < 1.0f) d = 1.0f;
    if (fn_create_path(0, &path) != 0 || !path) return NULL;
    fn_add_arc(path, x,         y,         d, d, 180.0f, 90.0f);
    fn_add_arc(path, x + w - d, y,         d, d, 270.0f, 90.0f);
    fn_add_arc(path, x + w - d, y + h - d, d, d,   0.0f, 90.0f);
    fn_add_arc(path, x,         y + h - d, d, d,  90.0f, 90.0f);
    fn_close_fig(path);
    return path;
}

void gp_gfx_round_rect(HDC hdc, int x, int y, int w, int h, int radius,
                       COLORREF fill_rgb, uint8_t fill_alpha,
                       COLORREF border_rgb, uint8_t border_alpha, float border_w) {
    if (w <= 0 || h <= 0) return;
    if (g_gdip_ok) {
        void *gfx = NULL;
        void *path = NULL;
        if (fn_create_hdc(hdc, &gfx) == 0 && gfx) {
            fn_set_smooth(gfx, 4); /* SmoothingModeAntiAlias */
            path = build_round_rect_path((float)x + 0.5f, (float)y + 0.5f,
                                         (float)w - 1.0f, (float)h - 1.0f, (float)radius);
            if (path) {
                if (fill_alpha > 0u) {
                    void *br = NULL;
                    if (fn_create_brush(make_argb(fill_rgb, fill_alpha), &br) == 0 && br) {
                        fn_fill_path(gfx, br, path);
                        fn_del_brush(br);
                    }
                }
                if (border_alpha > 0u && border_w > 0.0f) {
                    void *pen = NULL;
                    if (fn_create_pen(make_argb(border_rgb, border_alpha), border_w, 2, &pen) == 0 && pen) {
                        fn_draw_path(gfx, pen, path);
                        fn_del_pen(pen);
                    }
                }
                fn_del_path(path);
            }
            fn_del_gfx(gfx);
            return;
        }
    }

    /* GDI fallback */
    {
        HBRUSH br = (fill_alpha > 0u) ? CreateSolidBrush(fill_rgb) : (HBRUSH)GetStockObject(NULL_BRUSH);
        HPEN pen = (border_alpha > 0u && border_w > 0.0f)
                       ? CreatePen(PS_SOLID, (int)(border_w + 0.5f), border_rgb)
                       : (HPEN)GetStockObject(NULL_PEN);
        HGDIOBJ ob = SelectObject(hdc, br);
        HGDIOBJ op = SelectObject(hdc, pen);
        RoundRect(hdc, x, y, x + w, y + h, radius * 2, radius * 2);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        if (fill_alpha > 0u) DeleteObject(br);
        if (border_alpha > 0u && border_w > 0.0f) DeleteObject(pen);
    }
}

void gp_gfx_circle(HDC hdc, int cx, int cy, int radius, COLORREF fill_rgb, uint8_t alpha) {
    if (radius <= 0) return;
    if (g_gdip_ok) {
        void *gfx = NULL;
        if (fn_create_hdc(hdc, &gfx) == 0 && gfx) {
            void *br = NULL;
            fn_set_smooth(gfx, 4);
            if (fn_create_brush(make_argb(fill_rgb, alpha), &br) == 0 && br) {
                fn_fill_ellipse(gfx, br, (float)(cx - radius), (float)(cy - radius),
                                (float)(radius * 2), (float)(radius * 2));
                fn_del_brush(br);
            }
            fn_del_gfx(gfx);
            return;
        }
    }
    {
        HBRUSH br = CreateSolidBrush(fill_rgb);
        HPEN pen = CreatePen(PS_SOLID, 1, fill_rgb);
        HGDIOBJ ob = SelectObject(hdc, br);
        HGDIOBJ op = SelectObject(hdc, pen);
        Ellipse(hdc, cx - radius, cy - radius, cx + radius, cy + radius);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(br);
        DeleteObject(pen);
    }
}

void gp_gfx_pulse_logo(HDC hdc, int x, int y, int sz, int dpi, bool dark_theme) {
    int r = MulDiv(7, dpi, 96);
    COLORREF bg = dark_theme ? RGB(20, 32, 54) : RGB(15, 23, 42);
    COLORREF bd = dark_theme ? RGB(56, 189, 248) : RGB(30, 41, 59);
    uint8_t bd_a = dark_theme ? 110u : 255u;

    gp_gfx_round_rect(hdc, x, y, sz, sz, r, bg, 255u, bd, bd_a, 1.0f);

    if (g_gdip_ok) {
        void *gfx = NULL;
        if (fn_create_hdc(hdc, &gfx) == 0 && gfx) {
            void *pen = NULL;
            float fs = (float)sz;
            float stroke = (fs * 0.085f);
            gp_gdip_pointf_t pts[7];
            if (stroke < 1.8f) stroke = 1.8f;
            pts[0].X = (float)x + fs * 0.16f; pts[0].Y = (float)y + fs * 0.54f;
            pts[1].X = (float)x + fs * 0.32f; pts[1].Y = (float)y + fs * 0.54f;
            pts[2].X = (float)x + fs * 0.42f; pts[2].Y = (float)y + fs * 0.24f;
            pts[3].X = (float)x + fs * 0.54f; pts[3].Y = (float)y + fs * 0.76f;
            pts[4].X = (float)x + fs * 0.64f; pts[4].Y = (float)y + fs * 0.44f;
            pts[5].X = (float)x + fs * 0.71f; pts[5].Y = (float)y + fs * 0.54f;
            pts[6].X = (float)x + fs * 0.84f; pts[6].Y = (float)y + fs * 0.54f;

            fn_set_smooth(gfx, 4);
            if (fn_create_pen(make_argb(RGB(56, 189, 248), 255u), stroke, 2, &pen) == 0 && pen) {
                if (fn_set_join) fn_set_join(pen, 2);
                if (fn_set_scap) fn_set_scap(pen, 2);
                if (fn_set_ecap) fn_set_ecap(pen, 2);
                fn_draw_lines(gfx, pen, pts, 7);
                fn_del_pen(pen);
            }
            fn_del_gfx(gfx);
            return;
        }
    }
    {
        HPEN wave = CreatePen(PS_SOLID, (dpi >= 144) ? 3 : 2, RGB(56, 189, 248));
        HGDIOBJ op = SelectObject(hdc, wave);
        POINT pts[7];
        pts[0].x = x + (sz * 16) / 100; pts[0].y = y + (sz * 54) / 100;
        pts[1].x = x + (sz * 32) / 100; pts[1].y = y + (sz * 54) / 100;
        pts[2].x = x + (sz * 42) / 100; pts[2].y = y + (sz * 24) / 100;
        pts[3].x = x + (sz * 54) / 100; pts[3].y = y + (sz * 76) / 100;
        pts[4].x = x + (sz * 64) / 100; pts[4].y = y + (sz * 44) / 100;
        pts[5].x = x + (sz * 71) / 100; pts[5].y = y + (sz * 54) / 100;
        pts[6].x = x + (sz * 84) / 100; pts[6].y = y + (sz * 54) / 100;
        Polyline(hdc, pts, 7);
        SelectObject(hdc, op);
        DeleteObject(wave);
    }
}

void gp_gfx_toggle_switch(HDC hdc, const RECT *rc, bool checked, bool hovered,
                          bool disabled, bool focused, bool dark_theme,
                          COLORREF bg_parent, COLORREF accent_col, int dpi) {
    int tw = MulDiv(40, dpi, 96);
    int th = MulDiv(20, dpi, 96);
    int x = rc->left + ((rc->right - rc->left) - tw) / 2;
    int y = rc->top + ((rc->bottom - rc->top) - th) / 2;
    int pad = MulDiv(3, dpi, 96);
    int kr = (th - pad * 2) / 2;
    int kcx = checked ? (x + tw - pad - kr) : (x + pad + kr);
    int kcy = y + th / 2;
    HBRUSH pbr = CreateSolidBrush(bg_parent);
    COLORREF track_bg, track_bd, knob_col;

    if (kr < 4) kr = 4;
    FillRect(hdc, rc, pbr);
    DeleteObject(pbr);

    if (disabled) {
        track_bg = dark_theme ? RGB(55, 65, 81) : RGB(226, 232, 240);
        track_bd = track_bg;
        knob_col = dark_theme ? RGB(107, 114, 128) : RGB(148, 163, 184);
    } else if (checked) {
        track_bg = hovered ? (dark_theme ? RGB(14, 165, 233) : RGB(0, 88, 166)) : accent_col;
        track_bd = focused ? (dark_theme ? RGB(224, 242, 254) : RGB(17, 24, 39)) : track_bg;
        knob_col = dark_theme ? RGB(15, 23, 42) : RGB(255, 255, 255);
    } else {
        track_bg = dark_theme ? (hovered ? RGB(63, 63, 70) : RGB(48, 48, 54))
                              : (hovered ? RGB(226, 232, 240) : RGB(241, 245, 249));
        track_bd = focused ? accent_col : (dark_theme ? RGB(113, 113, 122) : RGB(148, 163, 184));
        knob_col = dark_theme ? RGB(212, 212, 216) : RGB(100, 116, 139);
    }

    gp_gfx_round_rect(hdc, x, y, tw, th, th / 2, track_bg, 255u, track_bd, 255u, focused ? 1.5f : 1.0f);
    gp_gfx_circle(hdc, kcx, kcy, kr, knob_col, 255u);
}

void gp_gfx_sparkline(HDC hdc, int x, int y, int w, int h,
                      const float *vals, size_t count, float min_v, float max_v,
                      COLORREF line_rgb, COLORREF fill_rgb, uint8_t fill_alpha) {
    gp_gdip_pointf_t pts[64];
    gp_gdip_pointf_t poly[66];
    float span;
    size_t i, n;

    if (!vals || count < 2u || w < 8 || h < 6) return;
    n = (count > 60u) ? 60u : count;
    span = max_v - min_v;
    if (span < 0.001f) span = 1.0f;

    for (i = 0; i < n; i++) {
        float v = vals[count - n + i];
        float t;
        if (v < min_v) v = min_v;
        if (v > max_v) v = max_v;
        t = (v - min_v) / span;
        pts[i].X = (float)x + ((float)i / (float)(n - 1u)) * (float)w;
        pts[i].Y = (float)(y + h - 1) - t * (float)(h - 3);
    }

    if (g_gdip_ok) {
        void *gfx = NULL;
        if (fn_create_hdc(hdc, &gfx) == 0 && gfx) {
            void *br = NULL;
            void *pen = NULL;
            fn_set_smooth(gfx, 4);

            if (fill_alpha > 0u) {
                for (i = 0; i < n; i++) poly[i] = pts[i];
                poly[n].X = pts[n - 1u].X;
                poly[n].Y = (float)(y + h);
                poly[n + 1u].X = pts[0].X;
                poly[n + 1u].Y = (float)(y + h);
                if (fn_create_brush(make_argb(fill_rgb, fill_alpha), &br) == 0 && br) {
                    fn_fill_poly(gfx, br, poly, (INT)(n + 2u), 0);
                    fn_del_brush(br);
                }
            }
            if (fn_create_pen(make_argb(line_rgb, 235u), 1.6f, 2, &pen) == 0 && pen) {
                if (fn_set_join) fn_set_join(pen, 2);
                fn_draw_lines(gfx, pen, pts, (INT)n);
                fn_del_pen(pen);
            }
            fn_del_gfx(gfx);
            return;
        }
    }

    /* GDI fallback */
    {
        POINT gpts[64];
        HPEN pen = CreatePen(PS_SOLID, 1, line_rgb);
        HGDIOBJ op = SelectObject(hdc, pen);
        for (i = 0; i < n; i++) {
            gpts[i].x = (LONG)(pts[i].X + 0.5f);
            gpts[i].y = (LONG)(pts[i].Y + 0.5f);
        }
        Polyline(hdc, gpts, (int)n);
        SelectObject(hdc, op);
        DeleteObject(pen);
    }
}
