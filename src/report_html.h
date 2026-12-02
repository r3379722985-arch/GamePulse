#ifndef GAMEPULSE_REPORT_HTML_H
#define GAMEPULSE_REPORT_HTML_H

#include "core.h"
#include <stddef.h>

/* Generates a self-contained, zero-JS, offline dark-mode HTML dashboard with
   embedded SVG charts (Frametime Distribution Histogram + Session Timeline). */
size_t gp_session_format_html(const gp_session_stats_t *ss, const char *gpu_name,
                              char *out, size_t cap);

#endif /* GAMEPULSE_REPORT_HTML_H */
