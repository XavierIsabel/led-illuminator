#include "app_ctrl.h"
#include "app_cfg.h"
#include "drv_dac.h"

#include <string.h>

/* All fields below are plain primitives accessed only via __atomic_* builtins.
 * GCC's atomic builtins work on any integral type and map to word-aligned
 * atomic loads/stores on xtensa, which is all we need: single-word producer/
 * consumer hand-off, no RMW on the hot path. */

static uint16_t s_br_sp_mv;
static int8_t   s_t_warn_c;
static int8_t   s_t_max_c;
static int32_t  s_kp_q16;
static int32_t  s_ki_q16;
static uint8_t  s_enabled;
static int32_t  s_throttle_q16;
static uint8_t  s_fault;

/* telemetry */
static int32_t  s_telem_t_c_q8;   /* Q24.8 °C */
static uint32_t s_telem_als_mv;

void app_ctrl_init(const led_cfg_t *cfg)
{
    __atomic_store_n(&s_br_sp_mv,     cfg->br_sp_mv, __ATOMIC_RELAXED);
    __atomic_store_n(&s_t_warn_c,     cfg->t_warn_c, __ATOMIC_RELAXED);
    __atomic_store_n(&s_t_max_c,      cfg->t_max_c,  __ATOMIC_RELAXED);
    __atomic_store_n(&s_kp_q16,       cfg->kp_q16,   __ATOMIC_RELAXED);
    __atomic_store_n(&s_ki_q16,       cfg->ki_q16,   __ATOMIC_RELAXED);
    __atomic_store_n(&s_enabled,      cfg->enabled,  __ATOMIC_RELAXED);
    __atomic_store_n(&s_throttle_q16, 65536,          __ATOMIC_RELAXED);
    __atomic_store_n(&s_fault,        0,              __ATOMIC_RELAXED);
}

#define GETSET(name, type, field) \
    void    app_ctrl_set_##name(type v) { __atomic_store_n(&s_##field, v, __ATOMIC_RELAXED); } \
    type    app_ctrl_get_##name(void)   { return __atomic_load_n(&s_##field, __ATOMIC_RELAXED); }

GETSET(br_sp_mv,     uint16_t, br_sp_mv)
GETSET(t_warn_c,     int8_t,   t_warn_c)
GETSET(t_max_c,      int8_t,   t_max_c)
GETSET(kp_q16,       int32_t,  kp_q16)
GETSET(ki_q16,       int32_t,  ki_q16)
GETSET(throttle_q16, int32_t,  throttle_q16)

void app_ctrl_set_enabled(bool en)
{
    __atomic_store_n(&s_enabled, en ? 1 : 0, __ATOMIC_RELAXED);
    if (!en) drv_dac_kill_dim();
}

bool app_ctrl_is_enabled(void)
{
    return __atomic_load_n(&s_enabled, __ATOMIC_RELAXED) != 0;
}

void app_ctrl_set_fault(uint8_t mask) { __atomic_fetch_or (&s_fault,  mask,          __ATOMIC_RELAXED); }
void app_ctrl_clr_fault(uint8_t mask) { __atomic_fetch_and(&s_fault, (uint8_t)~mask, __ATOMIC_RELAXED); }
uint8_t app_ctrl_get_fault(void)      { return __atomic_load_n(&s_fault, __ATOMIC_RELAXED); }

void app_ctrl_update_telem_t(float t_c)
{
    int32_t q = (int32_t)(t_c * 256.0f);
    __atomic_store_n(&s_telem_t_c_q8, q, __ATOMIC_RELAXED);
}

void app_ctrl_update_telem_als(uint32_t mv)
{
    __atomic_store_n(&s_telem_als_mv, mv, __ATOMIC_RELAXED);
}

void app_ctrl_snapshot(app_telem_t *out)
{
    int32_t q = __atomic_load_n(&s_telem_t_c_q8, __ATOMIC_RELAXED);
    out->t_c          = (float)q / 256.0f;
    out->als_mv       = __atomic_load_n(&s_telem_als_mv, __ATOMIC_RELAXED);
    out->dim          = drv_dac_get_dim();
    out->fb           = drv_dac_get_fb();
    out->throttle_q16 = app_ctrl_get_throttle_q16();
    out->fault        = app_ctrl_get_fault();
}

void app_ctrl_fill_cfg(led_cfg_t *cfg)
{
    cfg->br_sp_mv = app_ctrl_get_br_sp_mv();
    cfg->dac2_fb  = drv_dac_get_fb();
    cfg->t_warn_c = app_ctrl_get_t_warn_c();
    cfg->t_max_c  = app_ctrl_get_t_max_c();
    cfg->kp_q16   = app_ctrl_get_kp_q16();
    cfg->ki_q16   = app_ctrl_get_ki_q16();
    cfg->enabled  = app_ctrl_is_enabled() ? 1 : 0;
}
