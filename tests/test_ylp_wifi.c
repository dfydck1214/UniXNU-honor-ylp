/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#include "ylp_wifi_proto.h"
#include "ylp_pcie0_phy_table.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void
test_phy_table(void)
{
	assert(YLP_PCIE0_PHY_VER == 0x04B0U);
	assert(YLP_PCIE0_PHY_SEQ_COUNT == 197U);
	/* First entry must be power-down release 0x1440 = 0x03 */
	assert(kYlpPcie0PhySeq[0].off == 0x1440U && kYlpPcie0PhySeq[0].val == 0x03U);
	/* Verify Ylp 0x4b0 specific entries that differ from Iceland 0x384 */
	bool saw_3dc = false, saw_3e0 = false, saw_580 = false, saw_19ac = false;
	for (size_t i = 0; i < YLP_PCIE0_PHY_SEQ_COUNT; ++i) {
		assert(kYlpPcie0PhySeq[i].off < 0x2000U);
		assert(kYlpPcie0PhySeq[i].off != YLP_PCIE0_PHY_SW_RESET_OFF);
		assert(kYlpPcie0PhySeq[i].off != YLP_PCIE0_PHY_START_OFF);
		if (kYlpPcie0PhySeq[i].off == 0x03dcU && kYlpPcie0PhySeq[i].val == 0x2fU) saw_3dc = true;
		if (kYlpPcie0PhySeq[i].off == 0x03e0U && kYlpPcie0PhySeq[i].val == 0x84U) saw_3e0 = true;
		if (kYlpPcie0PhySeq[i].off == 0x0580U && kYlpPcie0PhySeq[i].val == 0x88U) saw_580 = true;
		if (kYlpPcie0PhySeq[i].off == 0x19acU && kYlpPcie0PhySeq[i].val == 0x02U) saw_19ac = true;
	}
	assert(saw_3dc && saw_3e0 && saw_580 && saw_19ac);
}

static void
test_rails(void)
{
	assert(kYlpWcnRailCount == 7U);
	bool saw_l3k = false;
	for (size_t i = 0; i < kYlpWcnRailCount; ++i) {
		assert(kYlpWcnRails[i].name != NULL && kYlpWcnRails[i].mv >= 800U && kYlpWcnRails[i].mv <= 2100U);
		if (strcmp(kYlpWcnRails[i].name, "L3K_E1") == 0) {
			assert(kYlpWcnRails[i].mv == 1200U);
			saw_l3k = true;
		}
	}
	assert(saw_l3k);
	assert(kYlpPcie0PhyRailCount == 2U);
	assert(strcmp(kYlpPcie0PhyRails[0].name, "L3I_E0") == 0 && kYlpPcie0PhyRails[0].mv == 880U);
	assert(strcmp(kYlpPcie0PhyRails[1].name, "L1D_E0") == 0 && kYlpPcie0PhyRails[1].mv == 1200U);
}

static void
test_sid_table(void)
{
	assert(ylp_pcie_sid_crc8(0x0000U) == 0x00U);
	uint8_t h1 = ylp_pcie_sid_crc8(0x0100U);
	assert(h1 != 0x00U);

	const uint16_t rids[2] = { 0x0000U, 0x0100U };
	uint32_t tbl[256];
	assert(ylp_pcie_build_sid_table(rids, 2U, tbl));
	assert(tbl[0] == ((0x0000U << 16) | (0U << 8)));
	assert(tbl[h1] == ((0x0100U << 16) | (1U << 8)));

	/* Test collision chaining with two distinct RIDs sharing the same CRC8 */
	uint16_t coll_rid = 0U;
	for (uint16_t r = 1U; r < 0xFFFFU; ++r) {
		if (ylp_pcie_sid_crc8(r) == h1 && r != 0x0100U) {
			coll_rid = r;
			break;
		}
	}
	assert(coll_rid != 0U);
	const uint16_t crids[2] = { 0x0100U, coll_rid };
	assert(ylp_pcie_build_sid_table(crids, 2U, tbl));
	uint8_t next_h = (uint8_t)(h1 + 1U);
	assert(tbl[h1] == ((0x0100U << 16) | (0U << 8) | next_h));
	assert(tbl[next_h] == (((uint32_t)coll_rid << 16) | (1U << 8)));
}

static void
test_bar0_and_window(void)
{
	uint32_t sz = 0U;
	bool is64 = false;
	/* WCN7860 2 MiB 64-bit BAR0 */
	assert(ylp_pcie_size_bar0(0xFFE00004U, 0x00200000U, &sz, &is64));
	assert(sz == 0x00200000U && is64 == true);
	/* 1 MiB 32-bit BAR0 */
	assert(ylp_pcie_size_bar0(0xFFF00000U, 0x00200000U, &sz, &is64));
	assert(sz == 0x00100000U && is64 == false);
	/* Reject I/O BAR, all-ones, oversized 4 MiB, non-contiguous */
	assert(!ylp_pcie_size_bar0(0xFFE00001U, 0x00200000U, &sz, &is64));
	assert(!ylp_pcie_size_bar0(0xFFFFFFFFU, 0x00200000U, &sz, &is64));
	assert(!ylp_pcie_size_bar0(0xFFC00004U, 0x00200000U, &sz, &is64));
	assert(!ylp_pcie_size_bar0(0xF0E00004U, 0x00200000U, &sz, &is64));

	uint32_t win = ylp_pcie_rp_mem_window(YLP_PCIE0_MEM32_BASE, YLP_PCIE0_MEM32_SIZE);
	assert(win == 0x40504040U);
}

static void
test_smmu_planner(void)
{
	uint32_t smr[122], s2cr[122], sctlr[80];
	memset(smr, 0, sizeof(smr));
	memset(s2cr, 0, sizeof(s2cr));
	memset(sctlr, 0, sizeof(sctlr));

	/* Live Ylp SM8850 state:
	 *   SMR0 = UFS (CB0, S1 enabled)
	 *   SMR1 = USB 0x40 (CB78, bypass)
	 *   SMR2 = DPU 0x800 mask 0x2 (CB79, S1 enabled)
	 *   SMR3 = Touch QUP4 0x523 (CB77, bypass)
	 */
	smr[0] = (1U << 31) | 0x0100U; s2cr[0] = 0U;  sctlr[0] = 1U;
	smr[1] = (1U << 31) | 0x0040U; s2cr[1] = 78U; sctlr[78] = 0U;
	smr[2] = (1U << 31) | (0x0002U << 16) | 0x0800U; s2cr[2] = 79U; sctlr[79] = 1U;
	smr[3] = (1U << 31) | 0x0523U; s2cr[3] = 77U; sctlr[77] = 0U;

	struct ylp_pcie_smmu_plan p = ylp_pcie_smmu_plan_masked(
	    122U, 80U, smr, s2cr, sctlr, YLP_PCIE0_SMMU_SID_BASE, YLP_PCIE0_SMMU_SID_MASK);
	assert(p.ok && !p.reuse && p.err == 0U);
	assert(p.slot == 4U);
	assert(p.bank == 76U); /* Right below CB79(DPU), CB78(USB), CB77(Touch)! */
	assert(p.smr_val == ((1U << 31) | (0x0001U << 16) | 0x1400U));
	assert(p.s2cr_val == 76U);

	/* Reuse when already programmed */
	smr[4] = p.smr_val;
	s2cr[4] = p.s2cr_val;
	struct ylp_pcie_smmu_plan p2 = ylp_pcie_smmu_plan_masked(
	    122U, 80U, smr, s2cr, sctlr, YLP_PCIE0_SMMU_SID_BASE, YLP_PCIE0_SMMU_SID_MASK);
	assert(p2.ok && p2.reuse && p2.slot == 4U && p2.bank == 76U);

	/* Detect overlapping conflict (single SID 0x1401 already claimed by another slot) */
	smr[4] = (1U << 31) | 0x1401U;
	s2cr[4] = 50U;
	struct ylp_pcie_smmu_plan p3 = ylp_pcie_smmu_plan_masked(
	    122U, 80U, smr, s2cr, sctlr, YLP_PCIE0_SMMU_SID_BASE, YLP_PCIE0_SMMU_SID_MASK);
	assert(!p3.ok && p3.err == 2U);

	/* Never allocate slot 0 even if slot 0 looks empty, and skip bank 79 because sctlr[79] is still active! */
	memset(smr, 0, sizeof(smr));
	memset(s2cr, 0, sizeof(s2cr));
	struct ylp_pcie_smmu_plan p4 = ylp_pcie_smmu_plan_masked(
	    122U, 80U, smr, s2cr, sctlr, YLP_PCIE0_SMMU_SID_BASE, YLP_PCIE0_SMMU_SID_MASK);
	assert(p4.ok && p4.slot == 1U && p4.bank == 78U);

	sctlr[79] = 0U;
	struct ylp_pcie_smmu_plan p5 = ylp_pcie_smmu_plan_masked(
	    122U, 80U, smr, s2cr, sctlr, YLP_PCIE0_SMMU_SID_BASE, YLP_PCIE0_SMMU_SID_MASK);
	assert(p5.ok && p5.slot == 1U && p5.bank == 79U);
}

int
main(void)
{
	test_phy_table();
	test_rails();
	test_sid_table();
	test_bar0_and_window();
	test_smmu_planner();
	printf("test_ylp_wifi: ALL PASSED\n");
	return 0;
}
