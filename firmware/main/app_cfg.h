#pragma once

#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "driver/dac_oneshot.h"

/* -------- Pin map (frozen) -------- */
#define CFG_I2C_SDA_GPIO        GPIO_NUM_21
#define CFG_I2C_SCL_GPIO        GPIO_NUM_22
#define CFG_I2C_PORT            I2C_NUM_0
#define CFG_I2C_FREQ_HZ         100000  /* internal pull-ups limit to 100 kHz */

/* ADC1 channels (SENSOR_VP=CH0=GPIO36, SENSOR_VN=CH3=GPIO39) */
#define CFG_ADC_UNIT            ADC_UNIT_1
#define CFG_ADC_CH_THERM        ADC_CHANNEL_0   /* GPIO36 / SENSOR_VP */
#define CFG_ADC_CH_ALS          ADC_CHANNEL_3   /* GPIO39 / SENSOR_VN */
#define CFG_ADC_ATTEN           ADC_ATTEN_DB_12 /* ~0–3.1 V */
#define CFG_ADC_BITS            ADC_BITWIDTH_12

/* DAC channels */
#define CFG_DAC_DIM_CH          DAC_CHAN_0      /* DAC1 = GPIO25 → DIM */
#define CFG_DAC_FB_CH           DAC_CHAN_1      /* DAC2 = GPIO26 → FB bias */

/* -------- Thermistor (NCP18XH103F03RB) -------- */
/*
 * Topology (a):  3.3V ── R_FIX=10kΩ ── SENSOR_VP ── NTC ── GND
 *   V falls with rising T.
 *   R_NTC  = R_FIX · V / (Vref − V)
 *   1/T(K) = 1/T0 + (1/B) · ln(R_NTC / R0)
 */
#define CFG_THERM_VREF_MV       3300
#define CFG_THERM_R_FIX_OHMS    10000.0f
#define CFG_THERM_R0_OHMS       10000.0f
#define CFG_THERM_T0_K          298.15f  /* 25 °C */
#define CFG_THERM_B             3380.0f  /* NCP18XH103F03RB */

/* -------- MP24833 FB network -------- */
/*
 * DAC2 ──20kΩ── FB ──2kΩ── LED− ──0.2Ω── GND
 *   V_FB regulated to 0.2 V internally.
 *   I_LED = (2.2 − V_DAC2) / 2  [A]
 */
#define CFG_DAC2_CODE_FOR_OFF   255   /* V_DAC2 ≈ 3.3 V → I_LED = 0 (safe) */
#define CFG_DAC2_DEFAULT        155   /* V_DAC2 ≈ 2.0 V → I_LED ≈ 100 mA  */

/* -------- Thermal defaults -------- */
#define CFG_TWARN_C_DEFAULT     70
#define CFG_TMAX_C_DEFAULT      85
#define CFG_T_CLEAR_HYST_C      5

/* -------- Brightness PI defaults -------- */
#define CFG_BR_SP_MV_DEFAULT    800
#define CFG_KP_Q16_DEFAULT      (int32_t)(0.02f * 65536.0f)   /* 1310  */
#define CFG_KI_Q16_DEFAULT      (int32_t)(0.05f * 65536.0f)   /* 3277  */

/* -------- Task priorities and rates -------- */
#define CFG_TASK_PRIO_IMU       7
#define CFG_TASK_PRIO_BRIGHT    6
#define CFG_TASK_PRIO_THERMAL   5
#define CFG_TASK_PRIO_BLE_TX    4

#define CFG_TASK_STACK_IMU      4096
#define CFG_TASK_STACK_BRIGHT   4096
#define CFG_TASK_STACK_THERMAL  3072
#define CFG_TASK_STACK_BLE_TX   4096

#define CFG_RATE_IMU_HZ         104
#define CFG_RATE_BRIGHT_HZ      20
#define CFG_RATE_THERMAL_HZ     1
#define CFG_RATE_BLE_SUMMARY_HZ 10

/* -------- IMU ringbuf -------- */
#define CFG_IMU_RINGBUF_SAMPLES 512   /* ~5 s at 104 Hz */

/* -------- Fault flags -------- */
#define FAULT_NONE          0x00
#define FAULT_OVERTEMP      0x01
#define FAULT_IMU_LOST      0x02
#define FAULT_ADC_FAIL      0x04

/* -------- BLE -------- */
#define CFG_BLE_DEVICE_NAME     "LED-SRC"
