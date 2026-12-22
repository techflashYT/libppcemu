/*
 * libppcemu - SPRs
 *
 * Copyright (C) 2026 Techflash
 */

#ifndef _LIBPPCEMU_SPR_H
#define _LIBPPCEMU_SPR_H

enum ppcemu_sprn {
	/*
	 * integer eXEception Register
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_XER = 1,

	/*
	 * Link Register
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_LR = 8,

	/*
	 * Count Register
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_CTR = 9,

	/*
	 * DSI Status Registers
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_DSISR = 18,

	/*
	 * Data Address Register
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_DAR = 19,

	/*
	 * Decrementer
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_DEC = 22,

	/*
	 * Page Table Base Address
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_SDR1 = 25,

	/*
	 * Machine Status Save/Restore Register 0/1
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_SRR0 = 26,
	PPCEMU_SPRN_SRR1 = 27,

	/*
	 * Timebase usermode registers
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_TBL_VEA = 268,
	PPCEMU_SPRN_TBU_VEA = 269,

	/*
	 * General purpose SPRs
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_SPRG0 = 272,
	PPCEMU_SPRN_SPRG1 = 273,
	PPCEMU_SPRN_SPRG2 = 274,
	PPCEMU_SPRN_SPRG3 = 275,

	/*
	 * Timebase supervisor mode registers
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_TBL_OEA = 284,
	PPCEMU_SPRN_TBU_OEA = 285,

	/*
	 * Processor Version Register
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_PVR = 287,

	/*
	 * Lower BATs
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_IBAT0U = 528,
	PPCEMU_SPRN_IBAT0L = 529,
	PPCEMU_SPRN_IBAT1U = 530,
	PPCEMU_SPRN_IBAT1L = 531,
	PPCEMU_SPRN_IBAT2U = 532,
	PPCEMU_SPRN_IBAT2L = 533,
	PPCEMU_SPRN_IBAT3U = 534,
	PPCEMU_SPRN_IBAT3L = 535,
	PPCEMU_SPRN_DBAT0U = 536,
	PPCEMU_SPRN_DBAT0L = 537,
	PPCEMU_SPRN_DBAT1U = 538,
	PPCEMU_SPRN_DBAT1L = 539,
	PPCEMU_SPRN_DBAT2U = 540,
	PPCEMU_SPRN_DBAT2L = 541,
	PPCEMU_SPRN_DBAT3U = 542,
	PPCEMU_SPRN_DBAT3L = 543,

	/*
	 * Upper BATs
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_IBAT4U = 560,
	PPCEMU_SPRN_IBAT4L = 561,
	PPCEMU_SPRN_IBAT5U = 562,
	PPCEMU_SPRN_IBAT5L = 563,
	PPCEMU_SPRN_IBAT6U = 564,
	PPCEMU_SPRN_IBAT6L = 565,
	PPCEMU_SPRN_IBAT7U = 566,
	PPCEMU_SPRN_IBAT7L = 567,
	PPCEMU_SPRN_DBAT4U = 568,
	PPCEMU_SPRN_DBAT4L = 569,
	PPCEMU_SPRN_DBAT5U = 570,
	PPCEMU_SPRN_DBAT5L = 571,
	PPCEMU_SPRN_DBAT6U = 572,
	PPCEMU_SPRN_DBAT6L = 573,
	PPCEMU_SPRN_DBAT7U = 574,
	PPCEMU_SPRN_DBAT7L = 575,

	/*
	 * Graphics Quantization Registers
	 *
	 * Available in: Gekko, 750CL, Broadway, Espresso
	 */
	PPCEMU_SPRN_GQR0 = 912,
	PPCEMU_SPRN_GQR1 = 913,
	PPCEMU_SPRN_GQR2 = 914,
	PPCEMU_SPRN_GQR3 = 915,
	PPCEMU_SPRN_GQR4 = 916,
	PPCEMU_SPRN_GQR5 = 917,
	PPCEMU_SPRN_GQR6 = 918,
	PPCEMU_SPRN_GQR7 = 919,

	/*
	 * Hardware Implementation Dependent Register 2 - Gekko
	 *
	 * Available in: Gekko, 750CL, Broadway, Espresso
	 */
	PPCEMU_SPRN_HID2_GEKKO = 920,

	/*
	 * Write-gather Pipe Address Register
	 *
	 * Available in: Gekko, 750CL, Broadway, Espresso
	 */
	PPCEMU_SPRN_WPAR = 921,

	/*
	 * Monitor Control Register 0
	 *
	 * Available in: Gekko, 750CL, Broadway, Espresso
	 */
	PPCEMU_SPRN_MMCR0 = 952,

	/*
	 * Performance Counters 1-2
	 *
	 * Available in: Gekko, 750CL, Broadway, Espresso
	 */
	PPCEMU_SPRN_PMC1 = 953,
	PPCEMU_SPRN_PMC2 = 954,

	/*
	 * Sampled Instruction Address Register
	 *
	 * Available in: Gekko, 750CL, Broadway, Espresso
	 */
	PPCEMU_SPRN_SIA = 955,


	/*
	 * Monitor Control Register 1
	 *
	 * Available in: Gekko, 750CL, Broadway, Espresso
	 */
	PPCEMU_SPRN_MMCR1 = 956,


	/*
	 * Performance Counters 3-4
	 *
	 * Available in: Gekko, 750CL, Broadway, Espresso
	 */
	PPCEMU_SPRN_PMC3 = 957,
	PPCEMU_SPRN_PMC4 = 958,

	/*
	 * Hardware Implementation Dependent Register 0
	 *
	 * Available in: 750CXe, Gekko, 750CL, Broadway, Espresso
	 */
	PPCEMU_SPRN_HID0 = 1008,

	/*
	 * Hardware Implementation Dependent Register 4
	 *
	 * Available in: 750CL, Broadway, Espresso
	 */
	PPCEMU_SPRN_HID4 = 1011,

	/*
	 * Data Address Breakpoint Register
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_DABR = 1013,

	/*
	 * L2 Cache Control Register
	 *
	 * Available in: Gekko, 750CL, Broadway, Espresso
	 */
	PPCEMU_SPRN_L2CR = 1017,

	/*
	 * Instruction Cache Throttling Control
	 *
	 * Available in: 750CXe, Gekko, 750CL, Broadway, Espresso
	 */
	PPCEMU_SPRN_ICTC = 1019,

	/*
	 * Thermal Assist Unit (TAU) registers
	 *
	 * Available in: All
	 */
	PPCEMU_SPRN_THRM1 = 1020,
	PPCEMU_SPRN_THRM2 = 1021,
	PPCEMU_SPRN_THRM3 = 1022
};

/*
 * DSISR bits
 */
#define PPCEMU_DSISR_NOT_FOUND  (1u << 30)
#define PPCEMU_DSISR_PROTECTION (1u << 27)
#define PPCEMU_DSISR_DIRECT_STORE (1u << 26)
#define PPCEMU_DSISR_STORE      (1u << 25)

#define PPCEMU_SRR1_ISI_NOPT (1u << 30)
#define PPCEMU_SRR1_ISI_PROT (1u << 27)

/*
 * XER bits
 */
#define PPCEMU_XER_SO_SHIFT 31
#define PPCEMU_XER_SO       (1u << PPCEMU_XER_SO_SHIFT)
#define PPCEMU_XER_OV       (1u << 30)
#define PPCEMU_XER_CA       (1u << 29)
#define PPCEMU_XER_COUNT    (127 << 0)

/*
 * HID0 bits
 */
#define PPCEMU_HID0_DOZE       (1u << 23)
#define PPCEMU_HID0_NAP        (1u << 22)
#define PPCEMU_HID0_SLEEP      (1u << 21)
#define PPCEMU_HID0_DCE_SHIFT  14
#define PPCEMU_HID0_DCE        (1u << PPCEMU_HID0_DCE_SHIFT)
#define PPCEMU_HID0_ICE_SHIFT  15
#define PPCEMU_HID0_ICE        (1u << PPCEMU_HID0_ICE_SHIFT)

/*
 * HID2 bits
 */
#define PPCEMU_HID2_750CL_RSRVD0   (0xffff | (1u << 31))
#define PPCEMU_HID2_BW_RSRVD0      0xffff
#define PPCEMU_HID2_DQOEE          (1u << 16)
#define PPCEMU_HID2_DCMEE          (1u << 17)
#define PPCEMU_HID2_DNCEE          (1u << 18)
#define PPCEMU_HID2_DCHEE          (1u << 19)
#define PPCEMU_HID2_DQOERR         (1u << 20)
#define PPCEMU_HID2_DCMERR         (1u << 21)
#define PPCEMU_HID2_DNCERR         (1u << 22)
#define PPCEMU_HID2_DCHERR         (1u << 23)
#define PPCEMU_HID2_DMAQL          (15 << 24)
#define PPCEMU_HID2_LCE            (1u << 28)
#define PPCEMU_HID2_PSE            (1u << 29)
#define PPCEMU_HID2_WPE            (1u << 30)
/* reserved on 750CL, "LSQE" (Load/Store Quantized Enable?) on Broadway/Espresso */
#define PPCEMU_HID2_BW_LSQE        (1u << 31)

/*
 * HID4 bits
 */
#define PPCEMU_HID4_L2CFI          (1u << 20)
#define PPCEMU_HID4_L2MUM          (1u << 21)
#define PPCEMU_HID4_DBP            (1u << 22)
/* this is reserved on 750CL, "LPE" (?) on Broadway/Espresso */
#define PPCEMU_HID4_BW_LPE         (1u << 23)
/* this is Paired-singles control bit 1 on 750CL, "ST0" (STore 0?) on Broadway/Espresso */
#define PPCEMU_HID4_BW_ST0         (1u << 24)
#define PPCEMU_HID4_750CL_PS1_CTL  (1u << 24)
#define PPCEMU_HID4_SBE            (1u << 25)
/* this is L2 second castout buffer enable on 750CL, reserved on Broadway/Espresso */
#define PPCEMU_HID4_750CL_BCO      (1u << 26)
#define PPCEMU_HID4_BPD            (3 << 27)
#define PPCEMU_HID4_L2FM           (3 << 29)

/* reserved bits that must be 0 on Broadway/Espresso */
#define PPCEMU_HID4_BW_RSRVD0      (0xfffff | (1u << 26))
/* reserved bits that must be 0 on 750CL */
#define PPCEMU_HID4_750CL_RSRVD0   (0x7ffff | (1u << 23))
/* reserved bits that must be 1 on all implementations */
#define PPCEMU_HID4_RSRVD1         (1u << 31)


/*
 * BATU bits
 */
#define PPCEMU_BATU_VP_SHIFT   0
#define PPCEMU_BATU_VP         (1u << PPCEMU_BATU_VP_SHIFT)
#define PPCEMU_BATU_VS_SHIFT   1
#define PPCEMU_BATU_VS         (1u << PPCEMU_BATU_VS_SHIFT)
#define PPCEMU_BATU_BL_SHIFT   2
#define PPCEMU_BATU_BL         (2047u << PPCEMU_BATU_BL_SHIFT)
#define PPCEMU_BATU_BL_128KB   0x000
#define PPCEMU_BATU_BL_256KB   0x001
#define PPCEMU_BATU_BL_512KB   0x003
#define PPCEMU_BATU_BL_1MB     0x007
#define PPCEMU_BATU_BL_2MB     0x00F
#define PPCEMU_BATU_BL_4MB     0x01F
#define PPCEMU_BATU_BL_8MB     0x03F
#define PPCEMU_BATU_BL_16MB    0x07F
#define PPCEMU_BATU_BL_32MB    0x0FF
#define PPCEMU_BATU_BL_64MB    0x1FF
#define PPCEMU_BATU_BL_128MB   0x3FF
#define PPCEMU_BATU_BL_256MB   0x7FF
#define PPCEMU_BATU_BEPI_SHIFT 17
#define PPCEMU_BATU_BEPI       (32767u << PPCEMU_BATU_BEPI_SHIFT)

/*
 * BATL bits
 */
#define PPCEMU_BATL_PP_SHIFT   0
#define PPCEMU_BATL_PP         (3u << PPCEMU_BATL_PP_SHIFT)
#define PPCEMU_BATL_PP___      0 /* No access */
#define PPCEMU_BATL_PP_R_      1 /* Read-only */
#define PPCEMU_BATL_PP_RW      2 /* Read-write */
#define PPCEMU_BATL_WIMG_SHIFT 3
#define PPCEMU_BATL_WIMG       (15u << PPCEMU_BATL_WIMG_SHIFT)
#define PPCEMU_BATL_BPRN_SHIFT 17
#define PPCEMU_BATL_BPRN       (32767u << PPCEMU_BATL_BPRN_SHIFT)

/*
 * SDR1 bits (page table base address)
 */
#define PPCEMU_SDR1_HTABMASK_SHIFT 0
#define PPCEMU_SDR1_HTABMASK       (511u << PPCEMU_SDR1_HTABMASK_SHIFT)
#define PPCEMU_SDR1_HTABORG_SHIFT  16
#define PPCEMU_SDR1_HTABORG        (65535u << PPCEMU_SDR1_HTABORG_SHIFT)

/*
 * Segment register bits (non-direct-store form)
 */
#define PPCEMU_SR_VSID_SHIFT 0
#define PPCEMU_SR_VSID       (0xffffffu << PPCEMU_SR_VSID_SHIFT)
#define PPCEMU_SR_N_SHIFT    28
#define PPCEMU_SR_N          (1u << PPCEMU_SR_N_SHIFT)
#define PPCEMU_SR_KP_SHIFT   29
#define PPCEMU_SR_KP         (1u << PPCEMU_SR_KP_SHIFT)
#define PPCEMU_SR_KS_SHIFT   30
#define PPCEMU_SR_KS         (1u << PPCEMU_SR_KS_SHIFT)
#define PPCEMU_SR_T_SHIFT    31
#define PPCEMU_SR_T          (1u << PPCEMU_SR_T_SHIFT)

/*
 * Hashed page table entry (PTE) bits.  Word 0 is the first 32-bit word of the
 * 8-byte PTE ("PTE Hi"); word 1 is the second ("PTE Lo").
 */
#define PPCEMU_PTE_API_SHIFT   0
#define PPCEMU_PTE_API         (63u << PPCEMU_PTE_API_SHIFT)
#define PPCEMU_PTE_H_SHIFT     6
#define PPCEMU_PTE_H           (1u << PPCEMU_PTE_H_SHIFT)
#define PPCEMU_PTE_VSID_SHIFT  7
#define PPCEMU_PTE_VSID        (0xffffffu << PPCEMU_PTE_VSID_SHIFT)
#define PPCEMU_PTE_V_SHIFT     31
#define PPCEMU_PTE_V           (1u << PPCEMU_PTE_V_SHIFT)

#define PPCEMU_PTE_PP_SHIFT    0
#define PPCEMU_PTE_PP          (3u << PPCEMU_PTE_PP_SHIFT)
#define PPCEMU_PTE_PP_NA       0 /* No access when Key=1 */
#define PPCEMU_PTE_PP_RO_KEY   1 /* Read-only when Key=1 */
#define PPCEMU_PTE_PP_RW       2 /* Read/write */
#define PPCEMU_PTE_PP_RO       3 /* Read-only regardless of Key */
#define PPCEMU_PTE_G_SHIFT     3
#define PPCEMU_PTE_G           (1u << PPCEMU_PTE_G_SHIFT)
#define PPCEMU_PTE_M_SHIFT     4
#define PPCEMU_PTE_M           (1u << PPCEMU_PTE_M_SHIFT)
#define PPCEMU_PTE_I_SHIFT     5
#define PPCEMU_PTE_I           (1u << PPCEMU_PTE_I_SHIFT)
#define PPCEMU_PTE_W_SHIFT     6
#define PPCEMU_PTE_W           (1u << PPCEMU_PTE_W_SHIFT)
#define PPCEMU_PTE_C_SHIFT     7
#define PPCEMU_PTE_C           (1u << PPCEMU_PTE_C_SHIFT)
#define PPCEMU_PTE_R_SHIFT     8
#define PPCEMU_PTE_R           (1u << PPCEMU_PTE_R_SHIFT)
#define PPCEMU_PTE_RPN_SHIFT   12
#define PPCEMU_PTE_RPN         (0xfffffu << PPCEMU_PTE_RPN_SHIFT)

/*
 * GQR bits
 */
#define PPCEMU_GQR_ST_TYPE_SHIFT   0
#define PPCEMU_GQR_ST_TYPE         (7 << PPCEMU_GQR_ST_TYPE_SHIFT)
#define PPCEMU_GQR_ST_SCALE_SHIFT  8
#define PPCEMU_GQR_ST_SCALE        (63 << PPCEMU_GQR_ST_SCALE_SHIFT)
#define PPCEMU_GQR_LD_TYPE_SHIFT   16
#define PPCEMU_GQR_LD_TYPE         (7 << PPCEMU_GQR_LD_TYPE_SHIFT)
#define PPCEMU_GQR_LD_SCALE_SHIFT  24
#define PPCEMU_GQR_LD_SCALE        (63 << PPCEMU_GQR_LD_SCALE_SHIFT)

enum ppcemu_gqr_quantization_type {
	PPCEMU_GQR_QUANTIZATION_SINGLE = 0,
	PPCEMU_GQR_QUANTIZATION_U8 = 4,
	PPCEMU_GQR_QUANTIZATION_U16 = 5,
	PPCEMU_GQR_QUANTIZATION_I8 = 6,
	PPCEMU_GQR_QUANTIZATION_I16 = 7
};

enum ppcemu_pvr_values {
	/*
	 * 750CXe PVRs
	 */
	PPCEMU_PVR_750CXE_DD1_0 = 0x00080100,
	PPCEMU_PVR_750CXE_DD2_0 = 0x00080100, /* FIXME: according to the datasheet it's the same as DD1.0?  Datasheet typo perhaps? */
	PPCEMU_PVR_750CXE_DD2_1 = 0x00082201,
	PPCEMU_PVR_750CXE_DD2_2 = 0x00082202,
	PPCEMU_PVR_750CXE_DD2_3 = 0x00082203,
	PPCEMU_PVR_750CXE_DD3_1 = 0x00083311,
	PPCEMU_PVR_750CXE_DD3_1_PRE_GA = 0x00082311,
	PPCEMU_PVR_750CXE_DEFAULT = PPCEMU_PVR_750CXE_DD3_1,

	/*
	 * 750CL PVRs
	 */
	PPCEMU_PVR_750CL_DD2_0 = 0x00087200, /* FIXME: check the supposed reserved nibble `r` of 872r0 on a real 750CL */
	PPCEMU_PVR_750CL_DEFAULT = PPCEMU_PVR_750CL_DD2_0,

	/*
	 * Gekko PVRs
	 */
	PPCEMU_PVR_GEKKO_DD2_3A   = 0x00083203,
	PPCEMU_PVR_GEKKO_DD2_3EI  = 0x00083203, /* FIXME: overlaps w/ DD2.3a */
	PPCEMU_PVR_GEKKO_DD2_3    = 0x00083213,
	PPCEMU_PVR_GEKKO_DD2_3B   = 0x00083213, /* FIXME: overlaps w/ DD2.3 */
	PPCEMU_PVR_GEKKO_DD2_3E   = 0x00083213, /* FIXME: overlaps w/ DD2.3 */
	PPCEMU_PVR_GEKKO_DD2_4    = 0x00083204,
	/* First retail */
	PPCEMU_PVR_GEKKO_DD2_4E   = 0x00083214,
	PPCEMU_PVR_GEKKO_DD4_0    = 0x00083410,
	PPCEMU_PVR_GEKKO_DEFAULT  = PPCEMU_PVR_GEKKO_DD4_0,

	/*
	 * Broadway PVRs
	 */
	PPCEMU_PVR_BROADWAY_DD1_0   = 0x00087100,
	PPCEMU_PVR_BROADWAY_DD1_0_1 = 0x00087110,
	/* First retail */
	PPCEMU_PVR_BROADWAY_DD1_2   = 0x00087102,
	PPCEMU_PVR_BROADWAY_DD1_2I  = 0x00087112,
	PPCEMU_PVR_BROADWAY_DD1_3   = 0x00087103,
	PPCEMU_PVR_BROADWAY_DD1_3I  = 0x00087113,
	PPCEMU_PVR_BROADWAY_DD2_0   = 0x00087200, /* FIXME: collides with 750CL DD2.0 PVR, but this is genuinely the observed value on real hardware */
	PPCEMU_PVR_BROADWAY_DEFAULT = PPCEMU_PVR_BROADWAY_DD2_0,

	/*
	 * Espresso PVRs
	 */
	PPCEMU_PVR_ESPRESSO_DD1_0   = 0x70010100,
	PPCEMU_PVR_ESPRESSO_DD2_0   = 0x70010200,
	/* First retail */
	PPCEMU_PVR_ESPRESSO_DD2_1   = 0x70010201,
	PPCEMU_PVR_ESPRESSO_DEFAULT = PPCEMU_PVR_ESPRESSO_DD2_1
};

#endif /* _LIBPPCEMU_SPR_H */
