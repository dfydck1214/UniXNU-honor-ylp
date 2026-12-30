/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/*
 * Lenovo Legion Y700 Ylp (TB324ZC / SM8850) Hexagon ADSP Sensor Hub Driver
 * (APPS SMMU + FastRPC + SSCPACK1 + QRTR/QMI SNS SVC 400 -> ST LSM6DSV IMU).
 */
#ifndef YLP_SNS_IMU_H
#define YLP_SNS_IMU_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Start Ylp ADSP Sensor Hub (gated by ylp-adsp=2 or ylp-adsp>=1 + ylp-sns>=1;
 * 100% inert when ylp-adsp=0 or unset). */
void ylp_sns_imu_start(void);

/* Update field-calibration axis mask live (bits 0..4: FLIP_X/Y/Z, SWAP_XY, GYRO_NEG). */
void ylp_sns_imu_set_axis_mask(uint32_t mask);
uint32_t ylp_sns_imu_get_axis_mask(void);

/* Format concise single-line IMU/SNS status for USB CDC console ('imu' / 'sns'). */
size_t ylp_sns_imu_format_status(char *buf, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* YLP_SNS_IMU_H */
