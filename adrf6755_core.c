// SPDX-License-Identifier: GPL-2.0-only
/*
 * ADRF6755 SPI/I2C 100 MHz to 2400 MHz I/Q Modulator with Integrated
 * Fractional-N PLL and VCO
 *
 * Copyright 2026 Alexey Tugeev alx.tugeev@gmail.com
 */

#include <linux/bitfield.h>
#include <linux/bits.h>
#include <linux/delay.h>
#include <linux/unaligned.h>

#include <linux/iio/iio.h>
#include <linux/module.h>
#include <linux/unaligned.h>
#include <linux/device.h>
#include <linux/iopoll.h>
#include <linux/kernel.h>
#include <linux/regmap.h>
#include <linux/mutex.h>
#include <linux/delay.h>
#include <linux/reset.h>
#include <linux/clk.h>
#include <linux/clkdev.h>
#include <linux/types.h>

#include <linux/iio/frequency/adrf6755.h>

#define ADRF675_SYNTHESIZER_MIN_LO (100 * 1000000ull)
#define ADRF675_SYNTHESIZER_MAX_LO (2400 * 1000000ull)

#define ADRF675_SYNTHESIZER_MIN_PFD (10 * 1000000u)
#define ADRF675_SYNTHESIZER_MAX_PFD (40 * 1000000u)

#define ADRF675_REFIN_MIN (10 * 1000000u)
#define ADRF675_REFIN_DIV2_ENABLED_MAX (300 * 1000000u)
#define ADRF675_REFIN_DIV2_DISABLED_MAX (165 * 1000000u)
#define ADRF675_REFIN_DOUBLER_ENABLED_MAX (80 * 1000000u)

#define ADRF6755_AUTOCAL_PREFERRED_TIME_US (70)

static const struct regmap_range adrf6755_read_ranges[] = {
	regmap_reg_range(ADRF6755_REG_CR0, ADRF6755_REG_CR33),
};
static const struct regmap_access_table adrf6755_read_table = {
	.yes_ranges = adrf6755_read_ranges,
	.n_yes_ranges = ARRAY_SIZE(adrf6755_read_ranges),
};

static const struct regmap_range adrf6755_write_ranges[] = {
	regmap_reg_range(ADRF6755_REG_CR0, ADRF6755_REG_CR30),

};
static const struct regmap_access_table adrf6755_write_table = {
	.yes_ranges = adrf6755_write_ranges,
	.n_yes_ranges = ARRAY_SIZE(adrf6755_write_ranges),
};

const struct regmap_config adrf6755_regmap_config = {
	.reg_bits = 8,
	.val_bits = 8,
	.reg_stride = 1,
	.max_register = ADRF6755_REG_CR33,

	.rd_table = &adrf6755_read_table,
	.wr_table = &adrf6755_write_table,

	.cache_type = REGCACHE_FLAT,
	.name = "adrf6755",
};
EXPORT_SYMBOL_NS(adrf6755_regmap_config, "IIO_ADRF6755");

int adrf6755_init_regmap_fields(struct adrf6755_state *chip)
{
	/* CR3 */
	struct reg_field adrf6755_reg_field_frac_word_1 =
		REG_FIELD(ADRF6755_REG_CR3, ADRF6755_FRAC_WORD_FW24_BIT,
			  ADRF6755_FRAC_WORD_FW24_BIT);
	if (!(chip->reg_fields[ADRF6755_FRAC_WORD_1] = devm_regmap_field_alloc(
		      chip->dev, chip->regmap, adrf6755_reg_field_frac_word_1)))
		return PTR_ERR(chip->reg_fields[ADRF6755_FRAC_WORD_1]);

	/* CR5 */
	struct reg_field adrf6755_reg_field_ref_freq_r_divider_ena =
		REG_FIELD(ADRF6755_REG_CR5, ADRF6755_5BIT_REF_DIV_ENA_BIT,
			  ADRF6755_5BIT_REF_DIV_ENA_BIT);
	if (!(chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_ENA] =
		      devm_regmap_field_alloc(
			      chip->dev, chip->regmap,
			      adrf6755_reg_field_ref_freq_r_divider_ena)))
		return PTR_ERR(
			chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_ENA]);

	/* CR7 */
	struct reg_field adrf6755_reg_field_muxout_ctrl =
		REG_FIELD(ADRF6755_REG_CR7, ADRF6755_MUXOUT_CTRL_LSB,
			  ADRF6755_MUXOUT_CTRL_MSB);
	if (!(chip->reg_fields[ADRF6755_MUXOUT_CTRL] = devm_regmap_field_alloc(
		      chip->dev, chip->regmap, adrf6755_reg_field_muxout_ctrl)))
		return PTR_ERR(chip->reg_fields[ADRF6755_MUXOUT_CTRL]);
	struct reg_field adrf6755_reg_field_int_word_1 =
		REG_FIELD(ADRF6755_REG_CR7, ADRF6755_INT_WORD_1_IW8_BIT,
			  ADRF6755_INT_WORD_1_IW11_BIT);
	if (!(chip->reg_fields[ADRF6755_INT_WORD_1] = devm_regmap_field_alloc(
		      chip->dev, chip->regmap, adrf6755_reg_field_int_word_1)))
		return PTR_ERR(chip->reg_fields[ADRF6755_INT_WORD_1]);

	/* CR9 */
	struct reg_field adrf6755_reg_field_pump_current =
		REG_FIELD(ADRF6755_REG_CR9, ADRF6755_CHARGE_PUMP_CURRENT_LSB,
			  ADRF6755_CHARGE_PUMP_CURRENT_MSB);
	if (!(chip->reg_fields[ADRF6755_CHARGE_PUMP_CURRENT] =
		      devm_regmap_field_alloc(chip->dev, chip->regmap,
					      adrf6755_reg_field_pump_current)))
		return PTR_ERR(chip->reg_fields[ADRF6755_CHARGE_PUMP_CURRENT]);

	/* CR10 */
	struct reg_field adrf6755_reg_field_ref_freq_r_divider_x2_ena =
		REG_FIELD(ADRF6755_REG_CR10,
			  ADRF6755_REF_FREQ_R2_DIVIDER_ENA_BIT,
			  ADRF6755_REF_FREQ_R2_DIVIDER_ENA_BIT);
	if (!(chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_X2_ENA] =
		      devm_regmap_field_alloc(
			      chip->dev, chip->regmap,
			      adrf6755_reg_field_ref_freq_r_divider_x2_ena)))
		return PTR_ERR(
			chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_X2_ENA]);
	struct reg_field adrf6755_reg_field_ref_freq_r_doubler_ena = REG_FIELD(
		ADRF6755_REG_CR10, ADRF6755_REF_FREQ_R_DOUBLER_ENA_BIT,
		ADRF6755_REF_FREQ_R_DOUBLER_ENA_BIT);
	if (!(chip->reg_fields[ADRF6755_REF_FREQ_R_DOUBLER_ENA] =
		      devm_regmap_field_alloc(
			      chip->dev, chip->regmap,
			      adrf6755_reg_field_ref_freq_r_doubler_ena)))
		return PTR_ERR(
			chip->reg_fields[ADRF6755_REF_FREQ_R_DOUBLER_ENA]);
	struct reg_field adrf6755_reg_field_ref_freq_r_divider_value =
		REG_FIELD(ADRF6755_REG_CR10,
			  ADRF6755_REF_FREQ_5BIT_R_DIVIDER_SETTING_LSB,
			  ADRF6755_REF_FREQ_5BIT_R_DIVIDER_SETTING_MSB);
	if (!(chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_VALUE] =
		      devm_regmap_field_alloc(
			      chip->dev, chip->regmap,
			      adrf6755_reg_field_ref_freq_r_divider_value)))
		return PTR_ERR(
			chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_VALUE]);

	/* CR12 */
	struct reg_field adrf6755_reg_field_pll_pwr_down =
		REG_FIELD(ADRF6755_REG_CR12, ADRF6755_PLL_PWR_UP_ENA_BIT,
			  ADRF6755_PLL_PWR_UP_ENA_BIT);
	if (!(chip->reg_fields[ADRF6755_PLL_PWR_DOWN] =
		      devm_regmap_field_alloc(chip->dev, chip->regmap,
					      adrf6755_reg_field_pll_pwr_down)))
		return PTR_ERR(chip->reg_fields[ADRF6755_PLL_PWR_DOWN]);

	/* CR13 */
	struct reg_field adrf6755_reg_field_ld_count_1 =
		REG_FIELD(ADRF6755_REG_CR13, ADRF6755_LD_COUNT_1_BIT,
			  ADRF6755_LD_COUNT_1_BIT);
	if (!(chip->reg_fields[ADRF6755_LD_COUNT_1] = devm_regmap_field_alloc(
		      chip->dev, chip->regmap, adrf6755_reg_field_ld_count_1)))
		return PTR_ERR(chip->reg_fields[ADRF6755_LD_COUNT_1]);

	/* CR14 */
	struct reg_field adrf6755_reg_field_txdis_loclk =
		REG_FIELD(ADRF6755_REG_CR14, ADRF6755_TXDIS_LOCLK_BIT,
			  ADRF6755_TXDIS_LOCLK_BIT);
	if (!(chip->reg_fields[ADRF6755_TXDIS_LO_CLK] = devm_regmap_field_alloc(
		      chip->dev, chip->regmap, adrf6755_reg_field_txdis_loclk)))
		return PTR_ERR(chip->reg_fields[ADRF6755_TXDIS_LO_CLK]);

	/* CR23 */
	struct reg_field adrf6755_reg_field_ld_ena = REG_FIELD(
		ADRF6755_REG_CR23, ADRF6755_LD_ENA_BIT, ADRF6755_LD_ENA_BIT);
	if (!(chip->reg_fields[ADRF6755_LD_ENA] = devm_regmap_field_alloc(
		      chip->dev, chip->regmap, adrf6755_reg_field_ld_ena)))
		return PTR_ERR(chip->reg_fields[ADRF6755_LD_ENA]);
	struct reg_field adrf6755_reg_field_ld_count_0 =
		REG_FIELD(ADRF6755_REG_CR23, ADRF6755_LD_COUNT_0_BIT,
			  ADRF6755_LD_COUNT_0_BIT);
	if (!(chip->reg_fields[ADRF6755_LD_COUNT_0] = devm_regmap_field_alloc(
		      chip->dev, chip->regmap, adrf6755_reg_field_ld_count_0)))
		return PTR_ERR(chip->reg_fields[ADRF6755_LD_COUNT_0]);
	struct reg_field adrf6755_reg_field_ld_precision_high_ena =
		REG_FIELD(ADRF6755_REG_CR23, ADRF6755_LD_PRECISION_HIGH_ENA_BIT,
			  ADRF6755_LD_PRECISION_HIGH_ENA_BIT);
	if (!(chip->reg_fields[ADRF6755_LD_PRECISION_HIGH_ENA] =
		      devm_regmap_field_alloc(
			      chip->dev, chip->regmap,
			      adrf6755_reg_field_ld_precision_high_ena)))
		return PTR_ERR(
			chip->reg_fields[ADRF6755_LD_PRECISION_HIGH_ENA]);

	/* CR24 */
	struct reg_field adrf6755_reg_field_autocal_dis =
		REG_FIELD(ADRF6755_REG_CR24, ADRF6755_AUTOCAL_DIS_BIT,
			  ADRF6755_AUTOCAL_DIS_BIT);
	if (!(chip->reg_fields[ADRF6755_AUTOCAL_DIS] = devm_regmap_field_alloc(
		      chip->dev, chip->regmap, adrf6755_reg_field_autocal_dis)))
		return PTR_ERR(chip->reg_fields[ADRF6755_AUTOCAL_DIS]);

	/* CR25 */
	struct reg_field adrf6755_reg_field_autocal_timer =
		REG_FIELD(ADRF6755_REG_CR25, ADRF6755_AUTOCAL_TIMER_LSB,
			  ADRF6755_AUTOCAL_TIMER_MSB);
	if (!(chip->reg_fields[ADRF6755_AUTOCAL_TIMER] =
		      devm_regmap_field_alloc(chip->dev, chip->regmap,
					      adrf6755_reg_field_autocal_timer)))
		return PTR_ERR(chip->reg_fields[ADRF6755_AUTOCAL_TIMER]);

	/* CR27 */
	struct reg_field adrf6755_reg_field_freq_range =
		REG_FIELD(ADRF6755_REG_CR27, ADRF6755_FREQ_RANGE_BIT,
			  ADRF6755_FREQ_RANGE_BIT);
	if (!(chip->reg_fields[ADRF6755_FREQ_RANGE] = devm_regmap_field_alloc(
		      chip->dev, chip->regmap, adrf6755_reg_field_freq_range)))
		return PTR_ERR(chip->reg_fields[ADRF6755_FREQ_RANGE]);
	struct reg_field adrf6755_reg_field_pwrup_lo_mon_output =
		REG_FIELD(ADRF6755_REG_CR27, ADRF6755_PWRUP_LO_MON_OUTPUT_BIT,
			  ADRF6755_PWRUP_LO_MON_OUTPUT_BIT);
	if (!(chip->reg_fields[ADRF6755_PWRUP_LO_MON_OUTPUT] =
		      devm_regmap_field_alloc(
			      chip->dev, chip->regmap,
			      adrf6755_reg_field_pwrup_lo_mon_output)))
		return PTR_ERR(chip->reg_fields[ADRF6755_PWRUP_LO_MON_OUTPUT]);
	struct reg_field adrf6755_reg_field_mon_output_pwr =
		REG_FIELD(ADRF6755_REG_CR27, ADRF6755_MON_OUTPUT_PWR_LSB,
			  ADRF6755_MON_OUTPUT_PWR_MSB);
	if (!(chip->reg_fields[ADRF6755_MON_OUTPUT_PWR] =
		      devm_regmap_field_alloc(
			      chip->dev, chip->regmap,
			      adrf6755_reg_field_mon_output_pwr)))
		return PTR_ERR(chip->reg_fields[ADRF6755_MON_OUTPUT_PWR]);

	/* CR28 */
	struct reg_field adrf6755_reg_field_rfdivider_pwrdwn =
		REG_FIELD(ADRF6755_REG_CR28, ADRF6755_PWRDWN_RFDIVIDER_BIT,
			  ADRF6755_PWRDWN_RFDIVIDER_BIT);
	if (!(chip->reg_fields[ADRF6755_RFDIVIDER_PWRDWN] =
		      devm_regmap_field_alloc(
			      chip->dev, chip->regmap,
			      adrf6755_reg_field_rfdivider_pwrdwn)))
		return PTR_ERR(chip->reg_fields[ADRF6755_RFDIVIDER_PWRDWN]);
	struct reg_field adrf6755_reg_field_rfdivider = REG_FIELD(
		ADRF6755_REG_CR28, ADRF6755_RFDIV_LSB, ADRF6755_RFDIV_MSB);
	if (!(chip->reg_fields[ADRF6755_RFDIVIDER] = devm_regmap_field_alloc(
		      chip->dev, chip->regmap, adrf6755_reg_field_rfdivider)))
		return PTR_ERR(chip->reg_fields[ADRF6755_RFDIVIDER]);

	/* CR29 */
	struct reg_field adrf6755_reg_field_modulator_ena =
		REG_FIELD(ADRF6755_REG_CR29, ADRF6755_MODULATOR_ENA_BIT,
			  ADRF6755_MODULATOR_ENA_BIT);
	if (!(chip->reg_fields[ADRF6755_MODULATOR_ENA] =
		      devm_regmap_field_alloc(chip->dev, chip->regmap,
					      adrf6755_reg_field_modulator_ena)))
		return PTR_ERR(chip->reg_fields[ADRF6755_MODULATOR_ENA]);

	/* CR30 */
	struct reg_field adrf6755_reg_field_attenuator =
		REG_FIELD(ADRF6755_REG_CR30, ADRF6755_ATTENUATOR_LSB,
			  ADRF6755_ATTENUATOR_MSB);
	if (!(chip->reg_fields[ADRF6755_ATTENUATOR] = devm_regmap_field_alloc(
		      chip->dev, chip->regmap, adrf6755_reg_field_attenuator)))
		return PTR_ERR(chip->reg_fields[ADRF6755_ATTENUATOR]);

	/* CR33 */
	struct reg_field adrf6755_reg_field_rev_code =
		REG_FIELD(ADRF6755_REG_CR33, ADRF6755_REV_CODE_LSB,
			  ADRF6755_REV_CODE_MSB);
	if (!(chip->reg_fields[ADRF6755_REV_CODE] = devm_regmap_field_alloc(
		      chip->dev, chip->regmap, adrf6755_reg_field_rev_code)))
		return PTR_ERR(chip->reg_fields[ADRF6755_REV_CODE]);

	return 0;
}
EXPORT_SYMBOL_NS_GPL(adrf6755_init_regmap_fields, "IIO_ADRF6755");

static int adrf6755_get_max_refin(bool rdoubler, bool rdivx2)
{
	int max_refin;
	if (rdivx2 && !rdoubler) {
		max_refin = ADRF675_REFIN_DIV2_ENABLED_MAX;
	} else {
		if (!rdivx2 && rdoubler) {
			max_refin = ADRF675_REFIN_DOUBLER_ENABLED_MAX;
		} else
			max_refin = ADRF675_REFIN_DIV2_DISABLED_MAX;
	}
	return max_refin;
}

static int adrf6755_get_pfd_frequency(struct adrf6755_state *chip,
				      u64 *pfd_freq)
{
	int ret, d, r, t, r_ena;
	u64 tmp_freq, ref_clk;

	if (!chip->refclk)
		return -ENODEV;

	ref_clk = clk_get_rate(chip->refclk);
	if (!pfd_freq || !ref_clk)
		return -EINVAL;

	ret = regmap_field_read(
		chip->reg_fields[ADRF6755_REF_FREQ_R_DOUBLER_ENA], &d);
	if (ret)
		return ret;

	ret = regmap_field_read(
		chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_ENA], &r_ena);
	if (ret)
		return ret;

	if (r_ena) {
		ret = regmap_field_read(
			chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_VALUE],
			&r);
		if (ret)
			return ret;
		if (r == 0)
			r = 32;

		ret = regmap_field_read(
			chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_X2_ENA],
			&t);
		if (ret)
			return ret;
	} else {
		r = 1;
		t = 0;
	}
	tmp_freq = ref_clk * (1 + d);
	do_div(tmp_freq, r * (1 + t));

	*pfd_freq = tmp_freq;

	return ret;
}

static int adrf6755_get_range_rfdiv_from_lo_frequnecy(u64 lo, int *range,
						      int *rfdiv)
{
	if (range == NULL || rfdiv == NULL)
		return -EINVAL;

	if (lo > ADRF675_SYNTHESIZER_MAX_LO ||
	    lo < ADRF675_SYNTHESIZER_MIN_LO) {
		return -EINVAL;
	} else {
		if (lo > 100000000ull && lo <= 144375000ull) {
			*range = 0;
			*rfdiv = 4;
		} else {
			if (lo > 144375000ull && lo <= 288750000ull) {
				*range = 0;
				*rfdiv = 3;
			} else {
				if (lo > 288750000ull && lo <= 577500000ull) {
					*range = 0;
					*rfdiv = 2;
				} else {
					if (lo > 577500000ull &&
					    lo <= 1155000000ull) {
						*range = 0;
						*rfdiv = 1;
					} else {
						if (lo > 1155000000ull &&
						    lo < 2400000000ull) {
							*range = 1;
							*rfdiv = 0;
						}
					}
				}
			}
		}
	}
	return 0;
}

static int adrf6755_write_frac_word(struct adrf6755_state *chip, int frac_part,
				    int rfdiv, int range)
{
	int ret;

	ret = regmap_write(chip->regmap, ADRF6755_REG_CR1,
			   (frac_part >> 8) & 0xFF);
	if (ret)
		return ret;

	ret = regmap_write(chip->regmap, ADRF6755_REG_CR2,
			   (frac_part >> 16) & 0xFF);
	if (ret)
		return ret;

	ret = regmap_field_write(chip->reg_fields[ADRF6755_FRAC_WORD_1],
				 (frac_part >> 24) & 0x1);
	if (ret)
		return ret;

	ret = regmap_field_write(chip->reg_fields[ADRF6755_RFDIVIDER], rfdiv);
	if (ret)
		return ret;

	ret = regmap_field_write(chip->reg_fields[ADRF6755_FREQ_RANGE], range);
	if (ret)
		return ret;

	return regmap_write(chip->regmap, ADRF6755_REG_CR0, frac_part & 0xFF);
}

static int adrf6755_write_int_word(struct adrf6755_state *chip, int int_part)
{
	int ret;
	ret = regmap_write(chip->regmap, ADRF6755_REG_CR6, int_part & 0xFF);
	if (ret)
		return ret;

	return regmap_field_write(chip->reg_fields[ADRF6755_INT_WORD_1],
				  (int_part >> 8) & 0xF);
}

static int adrf6755_set_lo_frequnecy(struct adrf6755_state *chip, u64 lo)
{
	int ret, rfdiv, range;
	u32 ndiv_int, ndiv_frac;
	u64 numerator, pfd_freq;
	u64 remainder;

	if ((lo < ADRF675_SYNTHESIZER_MIN_LO) ||
	    (lo > ADRF675_SYNTHESIZER_MAX_LO))
		return -EINVAL;

	ret = adrf6755_get_range_rfdiv_from_lo_frequnecy(lo, &range, &rfdiv);
	if (ret)
		return ret;

	ret = adrf6755_get_pfd_frequency(chip, &pfd_freq);
	if (ret)
		return ret;

	if (!pfd_freq)
		return -EINVAL;

	numerator = lo << rfdiv;
	ndiv_int = div64_u64_rem(numerator, pfd_freq, &remainder);
	ndiv_frac = div64_u64((remainder << 25) + (pfd_freq / 2), pfd_freq);

	ret = adrf6755_write_int_word(chip, ndiv_int);
	if (ret)
		return ret;

	ret = adrf6755_write_frac_word(chip, ndiv_frac, rfdiv, range);
	if (ret)
		return ret;

	chip->lo_frequency = lo;

	fsleep(1700);

	return ret;
}
struct adrf6755_iio_chan_spec_ext_info_dev_attribute {
	enum adrf6755_dev_parameter dev_parameter;
} __aligned(IIO_DMA_MINALIGN);

static ssize_t adrf6755_read_dev_attribute(struct iio_dev *indio_dev,
					   uintptr_t private,
					   const struct iio_chan_spec *chan,
					   char *buf)
{
	int ret, value;

	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	struct adrf6755_iio_chan_spec_ext_info_dev_attribute *ext =
		(struct adrf6755_iio_chan_spec_ext_info_dev_attribute *)private;
	struct regmap_field *field = chip->reg_fields[ext->dev_parameter];

	ret = regmap_field_read(field, &value);
	if (ret)
		return ret;

	return sysfs_emit(buf, "%d\n", value);
}

static ssize_t adrf6755_write_dev_attribute(struct iio_dev *indio_dev,
					    uintptr_t private,
					    const struct iio_chan_spec *chan,
					    const char *buf, size_t len)
{
	int ret, value;
	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	struct adrf6755_iio_chan_spec_ext_info_dev_attribute *ext =
		(struct adrf6755_iio_chan_spec_ext_info_dev_attribute *)private;
	struct regmap_field *field = chip->reg_fields[ext->dev_parameter];
	ret = kstrtoint(buf, 10, &value);
	if (ret)
		return ret;

	ret = regmap_field_write(field, value);
	if (ret)
		return ret;

	return len;
}

static ssize_t adrf6755_read_refclk_frequency(struct iio_dev *indio_dev,
					      uintptr_t private,
					      const struct iio_chan_spec *chan,
					      char *buf)
{
	int value;
	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	value = clk_get_rate(chip->refclk);
	if (!value) {
		return -ENODEV;
	}
	return sysfs_emit(buf, "%d\n", value);
}

static ssize_t adrf6755_read_pfd_frequency(struct iio_dev *indio_dev,
					   uintptr_t private,
					   const struct iio_chan_spec *chan,
					   char *buf)
{
	int ret;
	u64 value;
	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	ret = adrf6755_get_pfd_frequency(chip, &value);
	if (ret)
		return ret;

	return sysfs_emit(buf, "%d\n", (int)value);
}

static int adrf6755_set_autocalibration_timer_value(struct adrf6755_state *chip,
						    int value)
{
	int ret, bscdiv;
	u64 pfd, numerator;

	if (value < 0 || value > 255) {
		return -EINVAL;
	}

	ret = adrf6755_get_pfd_frequency(chip, &pfd);
	if (ret)
		return ret;

	numerator = pfd * (u64)value;
	bscdiv = DIV_ROUND_CLOSEST_ULL(numerator, 28000000U);
	bscdiv = min(bscdiv, 255);

	ret = regmap_field_write(chip->reg_fields[ADRF6755_AUTOCAL_TIMER],
				 bscdiv);
	return ret;
}

static const char *const adrf6755_monitor_output_power[] = { "-24", "-18",
							     "-12", "-6" };

static int adrf6755_get_monitor_output_power(struct iio_dev *indio_dev,
					     const struct iio_chan_spec *chan)
{
	int value, ret;

	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	ret = regmap_field_read(chip->reg_fields[ADRF6755_MON_OUTPUT_PWR],
				&value);
	if (ret)
		return ret;

	if (value >= ARRAY_SIZE(adrf6755_monitor_output_power) || value < 0) {
		return -EINVAL;
	}
	return value;
}

static int adrf6755_set_monitor_output_power(struct iio_dev *indio_dev,
					     const struct iio_chan_spec *chan,
					     unsigned int power)
{
	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	if (power >= ARRAY_SIZE(adrf6755_monitor_output_power) || power < 0) {
		return -EINVAL;
	}
	return regmap_field_write(chip->reg_fields[ADRF6755_MON_OUTPUT_PWR],
				  power);
}

static const struct iio_enum adrf6755_monitor_output_power_enum = {
	.items = adrf6755_monitor_output_power,
	.num_items = ARRAY_SIZE(adrf6755_monitor_output_power),
	.get = adrf6755_get_monitor_output_power,
	.set = adrf6755_set_monitor_output_power,
};

static const char *const adrf6755_lock_detect_count[] = { "2048", "3072",
							  "4096", "16384" };

static int adrf6755_get_lock_detect_count(struct iio_dev *indio_dev,
					  const struct iio_chan_spec *chan)
{
	int value[2], ldc_count, ret;

	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	ret = regmap_field_read(chip->reg_fields[ADRF6755_LD_COUNT_0],
				&value[0]);
	if (ret)
		return ret;

	ret = regmap_field_read(chip->reg_fields[ADRF6755_LD_COUNT_1],
				&value[1]);
	if (ret)
		return ret;

	ldc_count = ((value[1] << 1) | value[0]) & GENMASK(1, 0);

	if (ldc_count >= ARRAY_SIZE(adrf6755_lock_detect_count) ||
	    ldc_count < 0) {
		return -EINVAL;
	}
	return ldc_count;
}

static int adrf6755_set_lock_detect_count(struct iio_dev *indio_dev,
					  const struct iio_chan_spec *chan,
					  unsigned int ldc)
{
	int ret, value[2];
	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	if (ldc >= ARRAY_SIZE(adrf6755_lock_detect_count) || ldc < 0) {
		return -EINVAL;
	}
	value[0] = ldc & 0x1;
	value[1] = (ldc >> 1) & 0x1;

	ret = regmap_field_write(chip->reg_fields[ADRF6755_LD_COUNT_0],
				 value[0]);
	if (ret)
		return ret;

	return regmap_field_write(chip->reg_fields[ADRF6755_LD_COUNT_1],
				  value[1]);
}

static const struct iio_enum adrf6755_lock_detect_count_enum = {
	.items = adrf6755_lock_detect_count,
	.num_items = ARRAY_SIZE(adrf6755_lock_detect_count),
	.get = adrf6755_get_lock_detect_count,
	.set = adrf6755_set_lock_detect_count,
};

static const char *const adrf6755_muxout_control[] = { "tristate", "high",
						       "low", "refclk/2",
						       "rf_ndiv_clk/2" };

static int adrf6755_get_muxout_control(struct iio_dev *indio_dev,
				       const struct iio_chan_spec *chan)
{
	int value, ret;

	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	ret = regmap_field_read(chip->reg_fields[ADRF6755_MUXOUT_CTRL], &value);
	if (ret)
		return ret;

	if (value >= ARRAY_SIZE(adrf6755_muxout_control) || value < 0) {
		return -EINVAL;
	}
	return value;
}

static int adrf6755_set_muxout_control(struct iio_dev *indio_dev,
				       const struct iio_chan_spec *chan,
				       unsigned int muxout)
{
	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	if (muxout >= ARRAY_SIZE(adrf6755_muxout_control) || muxout < 0) {
		return -EINVAL;
	}
	return regmap_field_write(chip->reg_fields[ADRF6755_MUXOUT_CTRL],
				  muxout);
}

static const struct iio_enum adrf6755_muxout_control_enum = {
	.items = adrf6755_muxout_control,
	.num_items = ARRAY_SIZE(adrf6755_muxout_control),
	.get = adrf6755_get_muxout_control,
	.set = adrf6755_set_muxout_control,
};

static ssize_t adrf6755_get_lock_detect_gpio(struct iio_dev *indio_dev,
					     uintptr_t private,
					     const struct iio_chan_spec *chan,
					     char *buf)
{
	int value;

	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	if (!chip->gpio_ldet)
		return -ENODEV;

	value = gpiod_get_value(chip->gpio_ldet);
	if (value < 0) {
		return value;
	}
	return sysfs_emit(buf, "%d\n", value);
}

static ssize_t adrf6755_get_tx_disable_gpio(struct iio_dev *indio_dev,
					    uintptr_t private,
					    const struct iio_chan_spec *chan,
					    char *buf)
{
	int value;

	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	if (!chip->gpio_txdis)
		return -ENODEV;

	value = gpiod_get_value(chip->gpio_txdis);
	if (value < 0) {
		return value;
	}
	return sysfs_emit(buf, "%d\n", value);
}

static ssize_t adrf6755_set_tx_disable_gpio(struct iio_dev *inio_dev,
					    uintptr_t private,
					    const struct iio_chan_spec *chan,
					    const char *buf, size_t len)
{
	int value, ret;

	struct adrf6755_state *chip = iio_priv(inio_dev);
	guard(mutex)(&chip->lock);

	if (!chip->gpio_txdis)
		return -ENODEV;

	ret = kstrtoint(buf, 10, &value);
	if (ret < 0)
		return ret;

	if (value != 0 && value != 1) {
		return -EINVAL;
	}

	ret = gpiod_set_value(chip->gpio_txdis, value);
	if (ret < 0) {
		return ret;
	}

	return len;
}

static const struct reg_sequence adrf6755_init_regs[] = {
	{ ADRF6755_REG_CR30, 0x00 }, { ADRF6755_REG_CR29, 0x80 },
	{ ADRF6755_REG_CR28, 0x08 }, { ADRF6755_REG_CR27, 0x00 },
	{ ADRF6755_REG_CR26, 0x00 }, { ADRF6755_REG_CR24, 0x18 },
	{ ADRF6755_REG_CR23, 0x70 }, { ADRF6755_REG_CR22, 0x80 },
	{ ADRF6755_REG_CR21, 0x00 }, { ADRF6755_REG_CR20, 0x00 },
	{ ADRF6755_REG_CR19, 0x80 }, { ADRF6755_REG_CR18, 0x60 },
	{ ADRF6755_REG_CR17, 0x00 }, { ADRF6755_REG_CR16, 0x00 },
	{ ADRF6755_REG_CR15, 0x00 }, { ADRF6755_REG_CR14, 0x80 },
	{ ADRF6755_REG_CR13, 0xE8 }, { ADRF6755_REG_CR12, 0x18 },
	{ ADRF6755_REG_CR11, 0x00 }, { ADRF6755_REG_CR10, 0x00 },
	{ ADRF6755_REG_CR9, 0x00 },  { ADRF6755_REG_CR8, 0x00 },
	{ ADRF6755_REG_CR7, 0x00 },  { ADRF6755_REG_CR5, 0x00 },
	{ ADRF6755_REG_CR4, 0x01 },  { ADRF6755_REG_CR3, 0x04 },
	{ ADRF6755_REG_CR29, 0x80 },
};

int adrf6755_chip_init(struct adrf6755_state *chip)
{
	u32 r_div, autocal_time;
	bool r_div2, r_x2, tx_enable, autocal_disable, txdis_lo_clk,
		ldet_high_precision;
	u64 lo_freq, pfd_freq;

	int ret, charge_pump_current_index, chip_rev;

	static const u32 adrf6755_charge_pump_current_values[] = {
		313,  630,  940,  1250, 1570, 1880, 2190, 2500,
		2810, 3130, 3440, 3750, 4060, 4380, 4690, 5000
	};

	ret = regmap_field_read(chip->reg_fields[ADRF6755_REV_CODE], &chip_rev);
	if (ret) {
		dev_err(chip->dev, "Failed to read revision: %d\n", ret);
		return ret;
	}
	dev_info(chip->dev, "Found Analog Devices ADRF6755 rev.%d\n", chip_rev);

	ret = regmap_multi_reg_write(chip->regmap, adrf6755_init_regs,
				     ARRAY_SIZE(adrf6755_init_regs));
	if (ret) {
		dev_err(chip->dev, "Failed to set default reg values: %d\n",
			ret);
		return ret;
	}

	if (device_property_present(chip->dev, "adi,r-div")) {
		ret = device_property_read_u32(chip->dev, "adi,r-div", &r_div);
		if (r_div > 32 || r_div < 1) {
			return -EINVAL;
		}
	} else {
		r_div = 32;
	}

	r_div2 = device_property_read_bool(chip->dev, "adi,r-div2");
	r_x2 = device_property_read_bool(chip->dev, "adi,r-x2");
	tx_enable = device_property_read_bool(chip->dev, "adi,tx-enable");
	txdis_lo_clk =
		device_property_read_bool(chip->dev, "adi,tx-disable-loclk");
	autocal_disable =
		device_property_read_bool(chip->dev, "adi,autocal-disable");
	ldet_high_precision =
		device_property_read_bool(chip->dev, "adi,ldet-high-precision");

	chip->refclk = devm_clk_get_enabled(chip->dev, NULL);
	if (IS_ERR(chip->refclk)) {
		dev_err(chip->dev, "Can't get refclk\n");
		return PTR_ERR(chip->refclk);
	}

	if ((clk_get_rate(chip->refclk) < ADRF675_REFIN_MIN) ||
	    (clk_get_rate(chip->refclk) >
	     adrf6755_get_max_refin(r_x2, r_div2))) {
		dev_err(chip->dev, "Invalid refclk value\n");
		return -EINVAL;
	}
	dev_info(chip->dev, "Got refin clock %ld Hz\n",
		 clk_get_rate(chip->refclk));

	chip->gpio_ldet =
		devm_gpiod_get_optional(chip->dev, "adi,ldet", GPIOD_IN);
	if (IS_ERR(chip->gpio_ldet)) {
		return PTR_ERR(chip->gpio_ldet);
	}

	chip->gpio_txdis =
		devm_gpiod_get_optional(chip->dev, "adi,txdis", GPIOD_OUT_HIGH);
	if (IS_ERR(chip->gpio_txdis)) {
		return PTR_ERR(chip->gpio_txdis);
	}
	if (chip->gpio_txdis) {
		gpiod_set_value(chip->gpio_txdis,
				!device_property_read_bool(chip->dev,
							   "adi,tx-enable"));
	}

	if (device_property_present(chip->dev, "adi,charge-pump-current-ua")) {
		u32 charge_pump_current;
		ret = device_property_read_u32(chip->dev,
					       "adi,charge-pump-current-ua",
					       &charge_pump_current);
		if (ret) {
			pr_emerg("faield read charge pcurrent\n");
			return ret;
		}

		charge_pump_current_index = -EINVAL;
		for (int i = 0;
		     i < ARRAY_SIZE(adrf6755_charge_pump_current_values); i++) {
			if (adrf6755_charge_pump_current_values[i] ==
			    charge_pump_current) {
				charge_pump_current_index = i;
				break;
			}
		}
		if (charge_pump_current_index == -EINVAL) {
			dev_err(chip->dev,
				"Invalid charge pump current value: %d\n",
				charge_pump_current);
			return -EINVAL;
		}
	} else {
		charge_pump_current_index = 0;
	}

	if (device_property_present(chip->dev, "adi,lo-frequency")) {
		ret = device_property_read_u64(chip->dev, "adi,lo-frequency",
					       (u64 *)&lo_freq);
		if (ret)
			return ret;
	} else {
		lo_freq = ADRF675_SYNTHESIZER_MIN_LO;
	}
	if ((lo_freq < ADRF675_SYNTHESIZER_MIN_LO) ||
	    (lo_freq > ADRF675_SYNTHESIZER_MAX_LO)) {
		return -EINVAL;
	}

	if (device_property_present(chip->dev, "adi,autocalibration-time")) {
		ret = device_property_read_u32(chip->dev,
					       "adi,autocalibration-time",
					       (u32 *)&autocal_time);
		if (ret)
			return ret;
	} else {
		autocal_time = ADRF6755_AUTOCAL_PREFERRED_TIME_US;
	}

	if ((r_div > 1) || (r_div2)) {
		ret = regmap_field_write(
			chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_ENA], 1);
		if (ret) {
			dev_err(chip->dev,
				"Failed to set refclk divider enable: %d\n",
				ret);
			return ret;
		}

		ret = regmap_field_write(
			chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_VALUE],
			(r_div == 32) ? 0 : r_div);
		if (ret) {
			dev_err(chip->dev,
				"Failed to set refclk divider value: %d\n",
				ret);

			return ret;
		}

		ret = regmap_field_write(
			chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_X2_ENA],
			r_div2);
		if (ret) {
			dev_err(chip->dev,
				"Failed to set refclk divider by 2: %d\n", ret);
			return ret;
		}
	} else {
		ret = regmap_field_write(
			chip->reg_fields[ADRF6755_REF_FREQ_R_DIVIDER_ENA], 0);
		if (ret) {
			dev_err(chip->dev,
				"Failed to set refclk divider disable: %d\n",
				ret);
			return ret;
		}
	}

	ret = regmap_field_write(
		chip->reg_fields[ADRF6755_REF_FREQ_R_DOUBLER_ENA], r_x2);
	if (ret) {
		dev_err(chip->dev, "Failed to set refclk x2: %d\n", ret);
		return ret;
	}

	ret = regmap_field_write(chip->reg_fields[ADRF6755_CHARGE_PUMP_CURRENT],
				 charge_pump_current_index);
	if (ret) {
		dev_err(chip->dev, "Failed to set charge pump current: %d\n",
			ret);
		return ret;
	}
	dev_info(
		chip->dev, "Set charge pump current %d uA\n",
		adrf6755_charge_pump_current_values[charge_pump_current_index]);

	ret = regmap_field_write(chip->reg_fields[ADRF6755_AUTOCAL_DIS],
				 autocal_disable);
	if (ret) {
		dev_err(chip->dev,
			"Failed to set autocalibration disable: %d\n", ret);
		return ret;
	}

	ret = adrf6755_set_autocalibration_timer_value(chip, autocal_time);
	if (ret) {
		dev_err(chip->dev, "Failed to set autocalibration time: %d\n",
			ret);
		return ret;
	}

	ret = regmap_field_write(chip->reg_fields[ADRF6755_RFDIVIDER_PWRDWN],
				 0);
	if (ret) {
		return ret;
	}
	ret = regmap_field_write(chip->reg_fields[ADRF6755_PLL_PWR_DOWN], 0);
	if (ret) {
		return ret;
	}

	ret = regmap_field_write(chip->reg_fields[ADRF6755_TXDIS_LO_CLK],
				 txdis_lo_clk);
	if (ret) {
		dev_err(chip->dev, "Failed to set txdis_lo_clk: %d\n", ret);
		return ret;
	}

	ret = regmap_field_write(
		chip->reg_fields[ADRF6755_LD_PRECISION_HIGH_ENA],
		ldet_high_precision);
	if (ret) {
		dev_err(chip->dev, "Failed to enable ldet high precision: %d\n",
			ret);
		return ret;
	}

	ret = adrf6755_get_pfd_frequency(chip, &pfd_freq);
	if (ret)
		return ret;
	dev_info(chip->dev, "Got PFD frequency %llu Hz\n", pfd_freq);

	ret = adrf6755_set_lo_frequnecy(chip, lo_freq);
	if (ret) {
		dev_err(chip->dev, "Failed to set LO frequency: %d\n", ret);
		return ret;
	}
	dev_info(chip->dev, "Set LO frequency %llu Hz\n", lo_freq);

	ret = regmap_field_write(chip->reg_fields[ADRF6755_MODULATOR_ENA],
				 tx_enable);
	if (ret) {
		dev_err(chip->dev, "Failed to set enable: %d\n", ret);
		return ret;
	}

	return 0;
}
EXPORT_SYMBOL_NS_GPL(adrf6755_chip_init, "IIO_ADRF6755");

static u8 adrf6755_db_to_reg(int db)
{
	if (db <= 31)
		return (u8)db;

	return (u8)(db + 16);
}

static int adrf6755_reg_to_db(u8 reg)
{
	reg &= GENMASK(5, 0);
	if (reg <= 31)
		return reg;

	return (int)reg - 16;
}

static int adrf6755_read_raw(struct iio_dev *indio_dev,
			     const struct iio_chan_spec *chan, int *val,
			     int *val2, long mask)
{
	struct adrf6755_state *chip = iio_priv(indio_dev);
	int ret;
	int reg_val;

	guard(mutex)(&chip->lock);

	switch (mask) {
	case IIO_CHAN_INFO_ENABLE:
		ret = regmap_field_read(
			chip->reg_fields[ADRF6755_MODULATOR_ENA], val);
		if (ret)
			return ret;

		ret = IIO_VAL_INT;

		break;
	case IIO_CHAN_INFO_FREQUENCY:

		*val = lower_32_bits(chip->lo_frequency);
		*val2 = upper_32_bits(chip->lo_frequency);

		ret = IIO_VAL_INT_64;
		break;

	case IIO_CHAN_INFO_HARDWAREGAIN:

		ret = regmap_field_read(chip->reg_fields[ADRF6755_ATTENUATOR],
					&reg_val);
		if (ret)
			return ret;
		*val = adrf6755_reg_to_db(reg_val);
		ret = IIO_VAL_INT;

		break;

	default:
		ret = -EINVAL;
		break;
	}
	return ret;
}

static int adrf6755_write_raw(struct iio_dev *indio_dev,
			      struct iio_chan_spec const *chan, int val,
			      int val2, long mask)
{
	int ret;
	int reg_val;
	struct adrf6755_state *chip = iio_priv(indio_dev);
	guard(mutex)(&chip->lock);

	switch (mask) {
	case IIO_CHAN_INFO_ENABLE:
		ret = regmap_field_write(
			chip->reg_fields[ADRF6755_MODULATOR_ENA], val);
		break;

	case IIO_CHAN_INFO_FREQUENCY:
		u64 freq = ((u64)val2 << 32) | (u32)val;
		ret = adrf6755_set_lo_frequnecy(chip, freq);
		break;

	case IIO_CHAN_INFO_HARDWAREGAIN:

		if (val < 0 || val > 47)
			return -EINVAL;

		reg_val = adrf6755_db_to_reg(val);
		ret = regmap_field_write(chip->reg_fields[ADRF6755_ATTENUATOR],
					 reg_val);
		break;

	default:
		ret = -EINVAL;
		break;
	}
	return ret;
}

const struct iio_info adrf6755_info = {
	.read_raw = adrf6755_read_raw,
	.write_raw = adrf6755_write_raw,
};
EXPORT_SYMBOL_NS(adrf6755_info, "IIO_ADRF6755");

static struct adrf6755_iio_chan_spec_ext_info_dev_attribute
	ext_dev_attributes[] = {
		[ADRF6755_REV_CODE] = { ADRF6755_REV_CODE },
		[ADRF6755_LD_ENA] = { ADRF6755_LD_ENA },
		[ADRF6755_PWRUP_LO_MON_OUTPUT] = { ADRF6755_PWRUP_LO_MON_OUTPUT },
	};

#define _ADRF6755_EXT_INFO(_name, _read, _write, _priv, _shared) \
	{                                                        \
		.name = (_name),                                 \
		.read = (_read),                                 \
		.write = (_write),                               \
		.private = (_priv),                              \
		.shared = (_shared),                             \
	}

static const struct iio_chan_spec_ext_info adrf6755_ext_info[] = {
	_ADRF6755_EXT_INFO("refclk_frequency", adrf6755_read_refclk_frequency,
			   NULL, (uintptr_t)NULL, IIO_SHARED_BY_ALL),
	_ADRF6755_EXT_INFO("pfd_frequency", adrf6755_read_pfd_frequency, NULL,
			   (uintptr_t)NULL, IIO_SHARED_BY_ALL),
	_ADRF6755_EXT_INFO("lock_detector_en", adrf6755_read_dev_attribute,
			   adrf6755_write_dev_attribute,
			   (uintptr_t)&ext_dev_attributes[ADRF6755_LD_ENA],
			   IIO_SHARED_BY_ALL),
	_ADRF6755_EXT_INFO(
		"lo_monitor_output_en", adrf6755_read_dev_attribute,
		adrf6755_write_dev_attribute,
		(uintptr_t)&ext_dev_attributes[ADRF6755_PWRUP_LO_MON_OUTPUT],
		IIO_SHARED_BY_ALL),
	_ADRF6755_EXT_INFO("revision", adrf6755_read_dev_attribute, NULL,
			   (uintptr_t)&ext_dev_attributes[ADRF6755_REV_CODE],
			   IIO_SHARED_BY_ALL),
	_ADRF6755_EXT_INFO("gpio_lock_detect", adrf6755_get_lock_detect_gpio,
			   NULL, (uintptr_t)NULL, IIO_SHARED_BY_ALL),
	_ADRF6755_EXT_INFO("gpio_tx_disable", adrf6755_get_tx_disable_gpio,
			   adrf6755_set_tx_disable_gpio, (uintptr_t)NULL,
			   IIO_SHARED_BY_ALL),

	IIO_ENUM("muxout_control", IIO_SHARED_BY_ALL,
		 &adrf6755_muxout_control_enum),
	IIO_ENUM_AVAILABLE("muxout_control", IIO_SHARED_BY_ALL,
			   &adrf6755_muxout_control_enum),
	IIO_ENUM("lo_monitor_output_power", IIO_SHARED_BY_ALL,
		 &adrf6755_monitor_output_power_enum),
	IIO_ENUM_AVAILABLE("lo_monitor_output_power", IIO_SHARED_BY_ALL,
			   &adrf6755_monitor_output_power_enum),

	IIO_ENUM("lock_detect_count", IIO_SHARED_BY_ALL,
		 &adrf6755_lock_detect_count_enum),
	IIO_ENUM_AVAILABLE("lock_detect_count", IIO_SHARED_BY_ALL,
			   &adrf6755_lock_detect_count_enum),
	{},
};

const struct iio_chan_spec adrf6755_chan[] = {
	{
		.type = IIO_ALTVOLTAGE,
		.indexed = 0,
		.channel = 0,
		.output = 1,
		.info_mask_separate = BIT(IIO_CHAN_INFO_ENABLE) |
				      BIT(IIO_CHAN_INFO_FREQUENCY) |
				      BIT(IIO_CHAN_INFO_HARDWAREGAIN),
		.ext_info = adrf6755_ext_info,
	},
};
EXPORT_SYMBOL_NS(adrf6755_chan, "IIO_ADRF6755");

static int __init adrf6755_core_init_stub(void)
{
	return 0;
}
static void __exit adrf6755_core_exit_stub(void)
{
}
module_init(adrf6755_core_init_stub);
module_exit(adrf6755_core_exit_stub);

MODULE_AUTHOR("Alexey Tugeev <alx.tugeev@gmail.com>");
MODULE_DESCRIPTION("Analog Devices ADRF6755 I/Q modulator driver");
MODULE_LICENSE("GPL v2");
