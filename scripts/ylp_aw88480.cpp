/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/*
 * Lenovo Legion Y700 Ylp (TB324ZC / SM8850) Kernel Dual AW88480 SmartPA Driver.
 *
 * ZERO static C++ constructors (__DATA,__mod_init_func absent).
 * Heap-allocates all runtime state via IOMallocZeroData (tiny static __DATA).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <IOKit/IOLib.h>
#include <IOKit/IOLocks.h>
#include <IOKit/IOMemoryDescriptor.h>
#include <libkern/libkern.h>

#include "ylp_aw88480.h"
#include "ylp_aw88480_proto.h"
#include "ylp_wcn_power.h"

extern "C" __attribute__((format(printf, 1, 2))) void ylp_boot_log(const char *fmt, ...);

namespace {

struct MmioWin {
	IOMemoryMap      *map;
	volatile uint8_t *va;
};

struct YlpAw88480DrvState {
	IOLock                 *lock;
	MmioWin                 gccWin;
	MmioWin                 se4Win;
	MmioWin                 sdaWin;
	MmioWin                 sclWin;
	MmioWin                 rstLWin;
	MmioWin                 rstRWin;
	MmioWin                 mi2sWin[4];
	struct ylp_aw88480_hw  hw;
	bool                    mapped;
};

static YlpAw88480DrvState *volatile gAwDrv = nullptr;
static volatile uint32_t             gAwInitLock = 0U;

static uint32_t
mmio_rd32_cb(void *ctx, uint32_t off)
{
	volatile uint8_t *base = static_cast<volatile uint8_t *>(ctx);
	uint32_t v = *reinterpret_cast<volatile const uint32_t *>(base + off);
#if defined(__aarch64__)
	__asm__ volatile("dsb ld" ::: "memory");
#else
	__atomic_thread_fence(__ATOMIC_ACQUIRE);
#endif
	return v;
}

static void
mmio_wr32_cb(void *ctx, uint32_t off, uint32_t val)
{
	volatile uint8_t *base = static_cast<volatile uint8_t *>(ctx);
#if defined(__aarch64__)
	__asm__ volatile("dsb st" ::: "memory");
	*reinterpret_cast<volatile uint32_t *>(base + off) = val;
	__asm__ volatile("dsb sy" ::: "memory");
#else
	__atomic_thread_fence(__ATOMIC_RELEASE);
	*reinterpret_cast<volatile uint32_t *>(base + off) = val;
	__atomic_thread_fence(__ATOMIC_SEQ_CST);
#endif
}

static void
kernel_delay_us_cb(void *ctx, uint32_t us)
{
	(void)ctx;
	if (us >= 2000U) {
		IOSleep(us / 1000U);
		uint32_t rem = us % 1000U;
		if (rem > 0U) {
			IODelay(rem);
		}
	} else if (us > 0U) {
		IODelay(us);
	}
}

static bool
map_mmio(MmioWin *w, uint64_t pa, uint64_t len)
{
	IOMemoryDescriptor *md = IOMemoryDescriptor::withPhysicalAddress(
		(IOPhysicalAddress)pa, (IOByteCount)len, kIODirectionInOut);
	if (!md) {
		return false;
	}
	IOMemoryMap *m = md->map(kIOMapAnywhere | kIOMapInhibitCache);
	md->release();
	if (!m) {
		return false;
	}
	w->map = m;
	w->va  = reinterpret_cast<volatile uint8_t *>(m->getVirtualAddress());
	return w->va != nullptr;
}

static void
unmap_mmio(MmioWin *w)
{
	if (w->map) {
		w->map->release();
		w->map = nullptr;
	}
	w->va = nullptr;
}

static void
unmap_all(YlpAw88480DrvState *st)
{
	for (unsigned i = 0U; i < 4U; ++i) {
		unmap_mmio(&st->mi2sWin[i]);
	}
	unmap_mmio(&st->rstRWin);
	unmap_mmio(&st->rstLWin);
	unmap_mmio(&st->sclWin);
	unmap_mmio(&st->sdaWin);
	unmap_mmio(&st->se4Win);
	unmap_mmio(&st->gccWin);
	st->mapped = false;
}

static uint64_t
tlmm_pin_pa(uint32_t gpio)
{
	return YLP_AUD_TLMM_PA + (uint64_t)gpio * (uint64_t)YLP_AUD_TLMM_PIN_STRIDE;
}

static bool
map_all(YlpAw88480DrvState *st)
{
	if (st->mapped) {
		return true;
	}
	static const uint32_t kMi2sGpios[4] = {
		YLP_AUD_GPIO_MI2S_SCK,
		YLP_AUD_GPIO_MI2S_D0,
		YLP_AUD_GPIO_MI2S_D1,
		YLP_AUD_GPIO_MI2S_WS,
	};
	if (!map_mmio(&st->gccWin, YLP_AUD_GCC_PA, YLP_AUD_GCC_SIZE) ||
	    !map_mmio(&st->se4Win, YLP_AUD_SE4_PA, YLP_AUD_SE4_SIZE) ||
	    !map_mmio(&st->sdaWin, tlmm_pin_pa(YLP_AUD_GPIO_I2C4_SDA), 0x1000ULL) ||
	    !map_mmio(&st->sclWin, tlmm_pin_pa(YLP_AUD_GPIO_I2C4_SCL), 0x1000ULL) ||
	    !map_mmio(&st->rstLWin, tlmm_pin_pa(YLP_AUD_GPIO_RST_L), 0x1000ULL) ||
	    !map_mmio(&st->rstRWin, tlmm_pin_pa(YLP_AUD_GPIO_RST_R), 0x1000ULL)) {
		unmap_all(st);
		return false;
	}
	for (unsigned i = 0U; i < 4U; ++i) {
		if (!map_mmio(&st->mi2sWin[i], tlmm_pin_pa(kMi2sGpios[i]), 0x1000ULL)) {
			unmap_all(st);
			return false;
		}
	}

	struct ylp_aw88480_hw_ops ops;
	memset(&ops, 0, sizeof(ops));
	ops.gcc        = { const_cast<uint8_t *>(st->gccWin.va),  mmio_rd32_cb, mmio_wr32_cb };
	ops.se4        = { const_cast<uint8_t *>(st->se4Win.va),  mmio_rd32_cb, mmio_wr32_cb };
	ops.tlmm_sda   = { const_cast<uint8_t *>(st->sdaWin.va),  mmio_rd32_cb, mmio_wr32_cb };
	ops.tlmm_scl   = { const_cast<uint8_t *>(st->sclWin.va),  mmio_rd32_cb, mmio_wr32_cb };
	ops.tlmm_rst_l = { const_cast<uint8_t *>(st->rstLWin.va), mmio_rd32_cb, mmio_wr32_cb };
	ops.tlmm_rst_r = { const_cast<uint8_t *>(st->rstRWin.va), mmio_rd32_cb, mmio_wr32_cb };
	for (unsigned i = 0U; i < 4U; ++i) {
		ops.tlmm_mi2s[i] = { const_cast<uint8_t *>(st->mi2sWin[i].va), mmio_rd32_cb, mmio_wr32_cb };
	}
	ops.delay_us       = kernel_delay_us_cb;
	ops.delay_ctx      = nullptr;
	ops.gcc_owner_word = nullptr; /* Uses shared global ylp_gcc_52008_owner */

	ylp_aw88480_hw_init_struct(&st->hw, &ops);
	st->mapped = true;
	return true;
}

static YlpAw88480DrvState *
ensure_state(void)
{
	YlpAw88480DrvState *st = __atomic_load_n(&gAwDrv, __ATOMIC_ACQUIRE);
	if (st) {
		return st;
	}
	while (__atomic_exchange_n(&gAwInitLock, 1U, __ATOMIC_ACQ_REL) != 0U) {
#if defined(__aarch64__)
		__asm__ volatile("yield" ::: "memory");
#endif
	}
	st = __atomic_load_n(&gAwDrv, __ATOMIC_ACQUIRE);
	if (!st) {
		YlpAw88480DrvState *fresh = static_cast<YlpAw88480DrvState *>(
			IOMallocZeroData(sizeof(YlpAw88480DrvState)));
		if (fresh) {
			fresh->lock = IOLockAlloc();
			if (!fresh->lock) {
				IOFreeData(fresh, sizeof(YlpAw88480DrvState));
				fresh = nullptr;
			} else {
				__atomic_store_n(&gAwDrv, fresh, __ATOMIC_RELEASE);
				st = fresh;
			}
		}
	}
	__atomic_store_n(&gAwInitLock, 0U, __ATOMIC_RELEASE);
	return st;
}

static const char *
state_name(uint8_t st)
{
	switch (st) {
	case YLP_AW88480_ST_UNINIT:  return "uninit";
	case YLP_AW88480_ST_PROBED:  return "probed";
	case YLP_AW88480_ST_STANDBY: return "standby";
	case YLP_AW88480_ST_RUNNING: return "run";
	case YLP_AW88480_ST_FAULT:   return "fault";
	default:                      return "?";
	}
}

} /* namespace */

extern "C" int
ylp_aw88480_drv_init(bool read_only, const uint8_t *acf_blob, size_t acf_len, uint16_t slot_bits)
{
	YlpAw88480DrvState *st = ensure_state();
	if (!st) {
		return YLP_AWPA_ERR_IO;
	}
	IOLockLock(st->lock);
	if (!map_all(st)) {
		IOLockUnlock(st->lock);
		ylp_boot_log("ylp-audio: AW88480 MMIO map failed\r\n");
		return YLP_AWPA_ERR_IO;
	}
	/* Power up SmartPA L1G_E0 (pa-vddio 1.2 V, OFF at boot!) + L12B_E0 (pa-dvdd 1.8 V) via RPMh */
	uint32_t railMask = 0U;
	(void)ylp_wcn_vote_audio_pa_rails(&railMask);
	IOSleep(5);

	int rc = ylp_aw88480_hw_bringup(&st->hw, read_only, acf_blob, acf_len,
	                                 slot_bits ? slot_bits : 32U);
	ylp_boot_log("ylp-audio: AW88480 %s rc=%d rails=0x%x ready=0x%x L(0x34)=0x%04x(st=%s) R(0x37)=0x%04x(st=%s) acf=%u/%u geni(fw=0x%x,irq=0x%x,st=0x%x,khz=%u)\r\n",
	              read_only ? "probe" : "init",
	              rc,
	              (unsigned)railMask,
	              (unsigned)st->hw.ready_mask,
	              (unsigned)st->hw.left.chip_id,
	              state_name((uint8_t)st->hw.left.state),
	              (unsigned)st->hw.right.chip_id,
	              state_name((uint8_t)st->hw.right.state),
	              (unsigned)st->hw.left.acf_regs_applied,
	              (unsigned)st->hw.right.acf_regs_applied,
	              (unsigned)st->hw.i2c.info.fw_revision,
	              (unsigned)st->hw.i2c.last_irq,
	              (unsigned)st->hw.i2c.last_status,
	              (unsigned)st->hw.i2c.bus_khz);
	IOLockUnlock(st->lock);
	return rc;
}

extern "C" int
ylp_aw88480_drv_probe(void)
{
	YlpAw88480DrvState *st = ensure_state();
	if (!st) {
		return YLP_AWPA_ERR_IO;
	}
	IOLockLock(st->lock);
	if (!st->mapped || !st->hw.clocks_enabled || !st->hw.i2c.initialized) {
		if (!st->mapped && !map_all(st)) {
			IOLockUnlock(st->lock);
			return YLP_AWPA_ERR_IO;
		}
		uint32_t railMask = 0U;
		(void)ylp_wcn_vote_audio_pa_rails(&railMask);
		IOSleep(5);
		int rc = ylp_aw88480_hw_bringup(&st->hw, true, nullptr, 0U, 32U);
		ylp_boot_log("ylp-audio: AW88480 reprobe rc=%d rails=0x%x ready=0x%x L=0x%04x R=0x%04x geni(fw=0x%x,irq=0x%x,st=0x%x,khz=%u)\r\n",
		              rc, (unsigned)railMask, (unsigned)st->hw.ready_mask,
		              (unsigned)st->hw.left.chip_id, (unsigned)st->hw.right.chip_id,
		              (unsigned)st->hw.i2c.info.fw_revision,
		              (unsigned)st->hw.i2c.last_irq, (unsigned)st->hw.i2c.last_status,
		              (unsigned)st->hw.i2c.bus_khz);
		IOLockUnlock(st->lock);
		return rc;
	}
	int rc_l = ylp_aw88480_probe(&st->hw.left);
	int rc_r = ylp_aw88480_probe(&st->hw.right);
	if (rc_l == 0) st->hw.ready_mask |= YLP_AUD_CH_LEFT;
	if (rc_r == 0) st->hw.ready_mask |= YLP_AUD_CH_RIGHT;
	int rc = (rc_l == 0 || rc_r == 0) ? 0 : rc_l;
	IOLockUnlock(st->lock);
	return rc;
}

extern "C" int
ylp_aw88480_drv_set_mi2s_pins(bool active)
{
	YlpAw88480DrvState *st = __atomic_load_n(&gAwDrv, __ATOMIC_ACQUIRE);
	if (!st) {
		return YLP_AWPA_ERR_NODEV;
	}
	IOLockLock(st->lock);
	int rc = st->mapped ? ylp_aw88480_hw_configure_mi2s_pins(&st->hw, active) : YLP_AWPA_ERR_NODEV;
	IOLockUnlock(st->lock);
	return rc;
}

extern "C" int
ylp_aw88480_drv_start_amps(void)
{
	YlpAw88480DrvState *st = __atomic_load_n(&gAwDrv, __ATOMIC_ACQUIRE);
	if (!st) {
		return YLP_AWPA_ERR_NODEV;
	}
	IOLockLock(st->lock);
	int rc = st->mapped ? ylp_aw88480_hw_start_amps(&st->hw) : YLP_AWPA_ERR_NODEV;
	IOLockUnlock(st->lock);
	return rc;
}

extern "C" int
ylp_aw88480_drv_stop_amps(void)
{
	YlpAw88480DrvState *st = __atomic_load_n(&gAwDrv, __ATOMIC_ACQUIRE);
	if (!st) {
		return 0;
	}
	IOLockLock(st->lock);
	int rc = st->mapped ? ylp_aw88480_hw_stop_amps(&st->hw) : 0;
	IOLockUnlock(st->lock);
	return rc;
}

extern "C" int
ylp_aw88480_drv_set_volume(uint8_t pct)
{
	YlpAw88480DrvState *st = __atomic_load_n(&gAwDrv, __ATOMIC_ACQUIRE);
	if (!st) {
		return YLP_AWPA_ERR_NODEV;
	}
	IOLockLock(st->lock);
	int rc = st->mapped ? ylp_aw88480_hw_set_volume(&st->hw, pct) : YLP_AWPA_ERR_NODEV;
	IOLockUnlock(st->lock);
	return rc;
}

extern "C" int
ylp_aw88480_drv_set_mute(bool mute)
{
	YlpAw88480DrvState *st = __atomic_load_n(&gAwDrv, __ATOMIC_ACQUIRE);
	if (!st) {
		return YLP_AWPA_ERR_NODEV;
	}
	IOLockLock(st->lock);
	int rc = st->mapped ? ylp_aw88480_hw_set_mute(&st->hw, mute) : YLP_AWPA_ERR_NODEV;
	IOLockUnlock(st->lock);
	return rc;
}

extern "C" int
ylp_aw88480_drv_check_health(uint16_t *l_sysst, uint16_t *r_sysst)
{
	YlpAw88480DrvState *st = __atomic_load_n(&gAwDrv, __ATOMIC_ACQUIRE);
	if (!st) {
		return YLP_AWPA_ERR_NODEV;
	}
	IOLockLock(st->lock);
	int rc = 0;
	uint16_t ls = 0U, rs = 0U, lf = 0U, rf = 0U;
	if (st->mapped && (st->hw.ready_mask & YLP_AUD_CH_LEFT) != 0U) {
		int r = ylp_aw88480_check_health(&st->hw.left, &ls, &lf);
		if (r != 0) rc = r;
	}
	if (st->mapped && (st->hw.ready_mask & YLP_AUD_CH_RIGHT) != 0U) {
		int r = ylp_aw88480_check_health(&st->hw.right, &rs, &rf);
		if (r != 0 && rc == 0) rc = r;
	}
	IOLockUnlock(st->lock);
	if (l_sysst) *l_sysst = ls;
	if (r_sysst) *r_sysst = rs;
	return rc;
}

extern "C" void
ylp_aw88480_drv_teardown(void)
{
	YlpAw88480DrvState *st = __atomic_load_n(&gAwDrv, __ATOMIC_ACQUIRE);
	if (!st) {
		return;
	}
	IOLockLock(st->lock);
	if (st->mapped) {
		ylp_aw88480_hw_teardown(&st->hw);
		unmap_all(st);
	}
	IOLockUnlock(st->lock);
}

extern "C" void
ylp_aw88480_drv_get_status(struct ylp_aw88480_drv_status *out)
{
	if (!out) {
		return;
	}
	memset(out, 0, sizeof(*out));
	YlpAw88480DrvState *st = __atomic_load_n(&gAwDrv, __ATOMIC_ACQUIRE);
	if (!st) {
		return;
	}
	IOLockLock(st->lock);
	out->mapped         = st->mapped;
	out->read_only      = st->hw.read_only;
	out->mi2s_active    = st->hw.mi2s_pins_active;
	out->muted          = st->hw.muted;
	out->ready_mask     = st->hw.ready_mask;
	out->volume_pct     = st->hw.volume_pct;
	out->left_state     = (uint8_t)st->hw.left.state;
	out->right_state    = (uint8_t)st->hw.right.state;
	out->left_id        = st->hw.left.chip_id;
	out->right_id       = st->hw.right.chip_id;
	out->left_sysst     = st->hw.left.last_sysst;
	out->right_sysst    = st->hw.right.last_sysst;
	out->left_faults    = st->hw.left.last_fault_mask;
	out->right_faults   = st->hw.right.last_fault_mask;
	out->left_atten     = st->hw.left.cur_atten;
	out->right_atten    = st->hw.right.cur_atten;
	out->left_acf_regs  = st->hw.left.acf_regs_applied;
	out->right_acf_regs = st->hw.right.acf_regs_applied;
	out->i2c_xfers      = st->hw.i2c.xfer_count;
	out->i2c_fails      = st->hw.i2c.fail_count;
	out->last_err       = st->hw.last_err;
	IOLockUnlock(st->lock);
}

extern "C" size_t
ylp_aw88480_drv_format_status(char *buf, size_t cap)
{
	if (!buf || cap == 0U) {
		return 0U;
	}
	struct ylp_aw88480_drv_status s;
	ylp_aw88480_drv_get_status(&s);
	int n = snprintf(buf, cap,
	                 "pa=%s ready=0x%x L(0x34):id=0x%04x,st=%s,sysst=0x%04x,flt=0x%x "
	                 "R(0x37):id=0x%04x,st=%s,sysst=0x%04x,flt=0x%x vol=%u%% mute=%u mi2s=%u i2c=%u/%u err=%d",
	                 s.mapped ? (s.read_only ? "ro" : "on") : "off",
	                 (unsigned)s.ready_mask,
	                 (unsigned)s.left_id, state_name(s.left_state),
	                 (unsigned)s.left_sysst, (unsigned)s.left_faults,
	                 (unsigned)s.right_id, state_name(s.right_state),
	                 (unsigned)s.right_sysst, (unsigned)s.right_faults,
	                 (unsigned)s.volume_pct, s.muted ? 1U : 0U,
	                 s.mi2s_active ? 1U : 0U,
	                 (unsigned)s.i2c_xfers, (unsigned)s.i2c_fails,
	                 s.last_err);
	if (n < 0) {
		buf[0] = '\0';
		return 0U;
	}
	return ((size_t)n >= cap) ? (cap - 1U) : (size_t)n;
}
