#ifndef GAMEPULSE_WIN32_GDIPLUS_H
#define GAMEPULSE_WIN32_GDIPLUS_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Pure-C11 dynamic GDI+ Flat API renderer (zero extra .lib, automatic GDI fallback). */
bool gp_gfx_init(void);
void gp_gfx_shutdown(void);

void gp_gfx_round_rect(HDC hdc, int x, int y, int w, int h, int radius,
                       COLORREF fill_rgb, uint8_t fill_alpha,
                       COLORREF border_rgb, uint8_t border_alpha, float border_w);

void gp_gfx_circle(HDC hdc, int cx, int cy, int radius, COLORREF fill_rgb, uint8_t alpha);

void gp_gfx_pulse_logo(HDC hdc, int x, int y, int sz, int dpi, bool dark_theme);

void gp_gfx_toggle_switch(HDC hdc, const RECT *rc, bool checked, bool hovered,
                          bool disabled, bool focused, bool dark_theme,
                          COLORREF bg_parent, COLORREF accent_col, int dpi);

void gp_gfx_sparkline(HDC hdc, int x, int y, int w, int h,
                      const float *vals, size_t count, float min_v, float max_v,
                      COLORREF line_rgb, COLORREF fill_rgb, uint8_t fill_alpha);

#endif /* GAMEPULSE_WIN32_GDIPLUS_H */
