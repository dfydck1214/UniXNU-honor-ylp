/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/*
 * Lenovo Legion Y700 Ylp (TB324ZC / SM8850 qcom,canoe v2) shared refcounted
 * WCN7860 (Peach Wi-Fi + Brahma Bluetooth) power manager and Apps-SMMU mutex.
 *
 * Verified against stock dtbo_a_35.dts (fragment@46 cnss-peach & fragment@55 bt_peach):
 *   - 6 shared RPMh VRM rails: L2G_E0 (1800 mV), L3G_E0 (1200 mV), S1J_E1 (1000 mV),
 *     S2J_E1 (1000 mV), S7F_E0 (1340 mV), S8F_E0 (1960 mV) + vrm.wcal + C1A_E0 RFCLK
 *     (32.768 kHz SLEEP_CLK is hardware-routed; pmk8850@0 gpio3 0x0BA is lcm_therm).
 *   - Wi-Fi only: L3K_E1 (1200 mV, vdd-wlan-ant-share) + QPC0 BCM.
 *   - BT only:    L6K_E1 (1800 mV, bt-ant-ldo, pmr735d_l6).
 *   - BT_EN:      pmh0104@9 gpio5 (SPMI bus 1, PPID 0x98C) — Wi-Fi holds BT_EN LOW
 *                 ONLY when Bluetooth is not an active owner!
 */
#ifndef YLP_WCN_POWER_H
#define YLP_WCN_POWER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum ylp_wcn_radio {
	YLP_WCN_WLAN = 0U,
	YLP_WCN_BT   = 1U,
};

#define YLP_WCN_OWNER_WLAN  (1U << YLP_WCN_WLAN)
#define YLP_WCN_OWNER_BT    (1U << YLP_WCN_BT)

/* ---- Pure Host-Testable Refcount Transition Planner ---- */

struct ylp_wcn_pwr_state {
	uint32_t owners;       /* Bitmask: YLP_WCN_OWNER_WLAN | YLP_WCN_OWNER_BT */
	bool     shared_on;
	bool     wlan_rail_on;
	bool     bt_rail_on;
};

struct ylp_wcn_pwr_ops {
	bool noop;
	bool enable_shared;    /* Vote 6 shared rails + vrm.wcal + C1A_E0 */
	bool disable_shared;   /* Drop 6 shared rails + vrm.wcal + C1A_E0 */
	bool enable_wlan_ant;  /* Vote L3K_E1 + QPC0 BCM */
	bool disable_wlan_ant; /* Drop L3K_E1 */
	bool enable_bt_ant;    /* Vote L6K_E1 (1800 mV) */
	bool disable_bt_ant;   /* Drop L6K_E1 */
	bool hold_bt_en_low;   /* Safe ONLY when WLAN bringing up while BT is NOT an owner */
};

/* Compute exact hardware transitions for get/put without side effects.
 * Returns 0 on valid radio, -22 (-EINVAL) otherwise. */
int ylp_wcn_pwr_plan_get(const struct ylp_wcn_pwr_state *st,
                          unsigned radio,
                          struct ylp_wcn_pwr_ops *ops_out);

/* Commit or roll back state after executing get ops.
 * If `ok` is false, computes rollback actions in `rollback_out` (if non-NULL). */
void ylp_wcn_pwr_finish_get(struct ylp_wcn_pwr_state *st,
                             unsigned radio,
                             const struct ylp_wcn_pwr_ops *ops,
                             bool ok,
                             struct ylp_wcn_pwr_ops *rollback_out);

/* Compute exact hardware transitions for put without side effects. */
int ylp_wcn_pwr_plan_put(const struct ylp_wcn_pwr_state *st,
                          unsigned radio,
                          struct ylp_wcn_pwr_ops *ops_out);

/* Commit state after executing put ops. */
void ylp_wcn_pwr_finish_put(struct ylp_wcn_pwr_state *st,
                             unsigned radio,
                             const struct ylp_wcn_pwr_ops *ops,
                             bool ok);

/* ---- Kernel Runtime API (implemented in scripts/ylp_wcn_power.cpp) ---- */

/* Acquire refcounted WCN7860 power for YLP_WCN_WLAN or YLP_WCN_BT.
 * Idempotent per radio bit. Returns 0 on success or negative errno. */
int ylp_wcn_power_get(unsigned radio);

/* Release refcounted WCN7860 power for YLP_WCN_WLAN or YLP_WCN_BT.
 * Drops radio-specific antenna rail; drops 6 shared WCN rails ONLY when owners == 0.
 * Returns 0 on success or negative errno. */
int ylp_wcn_power_put(unsigned radio);

/* Return current active radio owner bitmask (YLP_WCN_OWNER_WLAN | YLP_WCN_OWNER_BT). */
unsigned ylp_wcn_power_owners(void);

/* Return last RPMh rail enable bitmask (bits 0..5 = 6 shared rails, bit 6 = L3K_E1, bit 7 = L6K_E1). */
uint32_t ylp_wcn_power_rail_mask(void);

/* Serialized SPMI v8 EE0 write to BT_EN (pmh0104@9 gpio5, bus 1 PPID 0x98C).
 * Performs mandatory PERPH_TYPE==0x10 & observer/channel subtype safety check before write.
 * Returns 0 on success or negative error code. */
int ylp_wcn_set_bt_en(bool high);

/* Serialized RPMh vote for PCIe0 QMP PHY rails (L3I_E0 880 mV, L1D_E0 1200 mV)
 * on APPS RSC drv-2 (0x18920000) under the shared WCN/RSC mutex. */
int ylp_wcn_vote_pcie0_phy_rails(uint32_t *mask_out);

/* Serialized RPMh vote for dual AW88480 SmartPA rails verified from stock dtbo_a_35.dts:
 *   - pa-vddio-supply: L1G_E0  (pmh0110_g_l1,  1200 mV, HPM mode 7; OFF at boot!)
 *   - pa-dvdd-supply:  L12B_E0 (pmh0101_l12,   1800 mV, HPM mode 7)
 * Executed on APPS RSC drv-2 (0x18920000) under the shared WCN/RSC mutex. */
int ylp_wcn_vote_audio_pa_rails(uint32_t *mask_out);

/* Shared mutex serializing Apps-SMMU (0x15000000) SMR/S2CR/CB programming across
 * Touch (0x0523), Wi-Fi (0x1400/1), Bluetooth (0x04C3), Sensors (0x1006..0x1086),
 * and Audio (0x1001/0x80, 0x1041/0x20). Returns 0 on success. */
int  ylp_apps_smmu_lock(void);
void ylp_apps_smmu_unlock(void);

#ifdef __cplusplus
}
#endif

#endif /* YLP_WCN_POWER_H */
