#include "drv_therm.h"
#include "app_cfg.h"

#include <math.h>

float drv_therm_mv_to_celsius(uint32_t mv)
{
    if (mv == 0)                       return -273.15f;      /* bad reading */
    if (mv >= CFG_THERM_VREF_MV - 1)   return -273.15f;      /* saturation */

    float v    = (float)mv * 0.001f;
    float vref = (float)CFG_THERM_VREF_MV * 0.001f;

    /* Topology (a): V_pin = Vref * R_NTC / (R_FIX + R_NTC)
     *   => R_NTC = R_FIX * V / (Vref - V) */
    float r_ntc = CFG_THERM_R_FIX_OHMS * v / (vref - v);

    /* Beta equation: 1/T = 1/T0 + (1/B) ln(R/R0) */
    float inv_t = 1.0f / CFG_THERM_T0_K
                + logf(r_ntc / CFG_THERM_R0_OHMS) / CFG_THERM_B;
    float t_k   = 1.0f / inv_t;
    return t_k - 273.15f;
}
