#ifndef ADRF6755_H
#define ADRF6755_H

#include <linux/regmap.h>
#include <linux/i2c.h>
#include <linux/spi/spi.h>
#include <linux/regmap.h>
#include <linux/clk.h>
#include <linux/clkdev.h>
#include <linux/types.h>
#include <linux/iio/iio.h>
#include <linux/module.h>

/* ADRF6780 Register Map */
#define ADRF6755_REG_CR0 0x00 /* Fractional Word 4*/
#define ADRF6755_FRAC_WORD_FW7_BIT (7)
#define ADRF6755_FRAC_WORD_FW0_BIT (0)

#define ADRF6755_REG_CR1 0x01 /* Fractional Word 3*/
#define ADRF6755_FRAC_WORD_FW15_BIT (7)
#define ADRF6755_FRAC_WORD_FW8_BIT (0)

#define ADRF6755_REG_CR2 0x02 /* Fractional Word 2*/
#define ADRF6755_FRAC_WORD_FW23_BIT (7)
#define ADRF6755_FRAC_WORD_FW16_BIT (0)

#define ADRF6755_REG_CR3 0x03 /* Fractional Word 1*/
#define ADRF6755_FRAC_WORD_FW24_BIT (0)

#define ADRF6755_REG_CR4 0x04 /* Reserved */

#define ADRF6755_REG_CR5 0x05 /* 5-Bit Reference Divider Enable */
#define ADRF6755_5BIT_REF_DIV_ENA_BIT (4)

#define ADRF6755_REG_CR6 0x06 /* Integer Word 2 */
#define ADRF6755_INT_WORD_2_IW7_BIT (7)
#define ADRF6755_INT_WORD_2_IW0_BIT (0)

#define ADRF6755_REG_CR7 0x07 /* Integer Word 1 and MUXOUT Control */
#define ADRF6755_MUXOUT_CTRL_MSB (7)
#define ADRF6755_MUXOUT_CTRL_LSB (4)
#define ADRF6755_INT_WORD_1_IW11_BIT (3)
#define ADRF6755_INT_WORD_1_IW8_BIT (0)

#define ADRF6755_REG_CR8 0x08 /* Reserved */

#define ADRF6755_REG_CR9 0x09 /* Charge Pump Current Setting*/
#define ADRF6755_CHARGE_PUMP_CURRENT_MSB (7)
#define ADRF6755_CHARGE_PUMP_CURRENT_LSB (4)

#define ADRF6755_REG_CR10 0x0A /* Reference Frequency Control*/
#define ADRF6755_REF_FREQ_R2_DIVIDER_ENA_BIT (6)
#define ADRF6755_REF_FREQ_R_DOUBLER_ENA_BIT (5)
#define ADRF6755_REF_FREQ_5BIT_R_DIVIDER_SETTING_MSB (4)
#define ADRF6755_REF_FREQ_5BIT_R_DIVIDER_SETTING_LSB (0)

#define ADRF6755_REG_CR11 0x0B /* Reserved */

#define ADRF6755_REG_CR12 0x0C /* PLL Power-Up*/
#define ADRF6755_PLL_PWR_UP_ENA_BIT (2)

#define ADRF6755_REG_CR13 0x0D /* Lock Detector Control 2 */
#define ADRF6755_LD_COUNT_1_BIT (6)

#define ADRF6755_REG_CR14 0x0E /* TXDIS Control*/
#define ADRF6755_TXDIS_LOCLK_BIT (7)

#define ADRF6755_REG_CR15 0x0F /* Reserved */
#define ADRF6755_REG_CR16 0x10 /* Reserved */
#define ADRF6755_REG_CR17 0x11 /* Reserved */
#define ADRF6755_REG_CR18 0x12 /* Reserved */
#define ADRF6755_REG_CR19 0x13 /* Reserved */
#define ADRF6755_REG_CR20 0x14 /* Reserved */
#define ADRF6755_REG_CR21 0x15 /* Reserved */
#define ADRF6755_REG_CR22 0x16 /* Reserved */

#define ADRF6755_REG_CR23 0x17 /* Lock Detector Control 1*/
#define ADRF6755_LD_ENA_BIT (4)
#define ADRF6755_LD_COUNT_0_BIT (3)
#define ADRF6755_LD_PRECISION_HIGH_ENA_BIT (2)

#define ADRF6755_REG_CR24 0x18 /* Autocalibration */
#define ADRF6755_AUTOCAL_DIS_BIT (0)

#define ADRF6755_REG_CR25 0x19 /* Autocalibration Timer */
#define ADRF6755_AUTOCAL_TIMER_MSB (7)
#define ADRF6755_AUTOCAL_TIMER_LSB (0)

#define ADRF6755_REG_CR26 0x1A /* Reserved */

#define ADRF6755_REG_CR27 0x1B /* LO Monitor Output & LO selection*/
#define ADRF6755_FREQ_RANGE_BIT (4)
#define ADRF6755_PWRUP_LO_MON_OUTPUT_BIT (2)
#define ADRF6755_MON_OUTPUT_PWR_MSB (1)
#define ADRF6755_MON_OUTPUT_PWR_LSB (0)

#define ADRF6755_REG_CR28 0x1C /* LO Selection */
#define ADRF6755_PWRDWN_RFDIVIDER_BIT (4)
#define ADRF6755_RFDIV_MSB (2)
#define ADRF6755_RFDIV_LSB (0)

#define ADRF6755_REG_CR29 0x1D /* Modulator */
#define ADRF6755_MODULATOR_ENA_BIT (0)

#define ADRF6755_REG_CR30 0x1E /* Attenuator */
#define ADRF6755_ATTENUATOR_MSB (7)
#define ADRF6755_ATTENUATOR_LSB (0)

#define ADRF6755_REG_CR31 0x1F /* Reserved */
#define ADRF6755_REG_CR32 0x20 /* Reserved */

#define ADRF6755_REG_CR33 0x21 /* Revision code*/
#define ADRF6755_REV_CODE_MSB (7)
#define ADRF6755_REV_CODE_LSB (0)

enum adrf6755_dev_parameter {
	/* CR0-3 */
	ADRF6755_FRAC_WORD_4,
	ADRF6755_FRAC_WORD_3,
	ADRF6755_FRAC_WORD_2,
	ADRF6755_FRAC_WORD_1,

	/* CR5 */
	/* 5-bit R-divider and divide-by-2 enable */
	ADRF6755_REF_FREQ_R_DIVIDER_ENA,

	/* CR6 */
	/* Integer Word 2 */
	ADRF6755_INT_WORD_2,

	/* CR7 */
	/* MUXOUT Control */
	ADRF6755_MUXOUT_CTRL,
	/* Integer Word 1 */
	ADRF6755_INT_WORD_1,

	/* CR9*/
	/* Charge Pump Current Setting */
	ADRF6755_CHARGE_PUMP_CURRENT,

	/* CR10 */
	/* R/2 divider enable  */
	ADRF6755_REF_FREQ_R_DIVIDER_X2_ENA,
	/* Ref freq doubler enable */
	ADRF6755_REF_FREQ_R_DOUBLER_ENA,
	/* 5-bit R-divider setting */
	ADRF6755_REF_FREQ_R_DIVIDER_VALUE,

	/* CR12 */
	/* PLL Power-Up */
	ADRF6755_PLL_PWR_DOWN,

	/* CR13 */
	/* LD Count1 */
	ADRF6755_LD_COUNT_1,

	/* CR14 */
	/* TXDIS_LOCLK */
	ADRF6755_TXDIS_LO_CLK,

	/* CR23 */
	/* Lock detector enable */
	ADRF6755_LD_ENA,
	/* LD Count0 */
	ADRF6755_LD_COUNT_0,
	/* Lock detector precision high/low */
	ADRF6755_LD_PRECISION_HIGH_ENA,

	/* CR24 */
	/* Disable autocalibration */
	ADRF6755_AUTOCAL_DIS,

	/* CR25 */
	/* Autocalibration timer */
	ADRF6755_AUTOCAL_TIMER,

	/* CR27 */
	/* Frequency range; set according to Table 6 */
	ADRF6755_FREQ_RANGE,
	/* Power up LO monitor output */
	ADRF6755_PWRUP_LO_MON_OUTPUT,
	/* Monitor output power into 50 Ohm */
	ADRF6755_MON_OUTPUT_PWR,

	/* CR28 */
	/* Power down RFDIVIDER */
	ADRF6755_RFDIVIDER_PWRDWN,
	/* RFDIV */
	ADRF6755_RFDIVIDER,

	/* CR29 */
	/* Power up modulator */
	ADRF6755_MODULATOR_ENA,

	/* CR30 */
	/* Attenuator A5 to Attenuator A0 */
	ADRF6755_ATTENUATOR,

	/* CR33 */
	ADRF6755_REV_CODE,

	ADRF6755_MAX_DEV_PARAMETER
};

struct adrf6755_state {
	struct device *dev;

	struct mutex lock;
	struct clk *refclk;

	struct regmap *regmap;
	struct regmap_field *reg_fields[ADRF6755_MAX_DEV_PARAMETER];

	struct gpio_desc *gpio_ldet;
	struct gpio_desc *gpio_txdis;

	u64 lo_frequency;

	u8 data[3] __aligned(IIO_DMA_MINALIGN);
};

extern const struct regmap_config adrf6755_regmap_config;
extern const struct iio_info adrf6755_info;
extern const struct iio_chan_spec adrf6755_chan[];

int adrf6755_chip_init(struct adrf6755_state *);
int adrf6755_init_regmap_fields(struct adrf6755_state *);

#endif
