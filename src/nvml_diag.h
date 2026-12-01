#ifndef GAMEPULSE_NVML_DIAG_H
#define GAMEPULSE_NVML_DIAG_H

#include "core.h"
#include <stdbool.h>
#include <stddef.h>

/* Strictly read-only dynamic NVML loader: zero SDK dependency, never modifies OC/fan/voltage. */
bool gp_nvml_init(void);
void gp_nvml_shutdown(void);
bool gp_nvml_is_available(void);
bool gp_nvml_get_gpu_name(char *out_name, size_t out_cap);
bool gp_nvml_sample(gp_gpu_sample_t *out_sample);

#endif /* GAMEPULSE_NVML_DIAG_H */
