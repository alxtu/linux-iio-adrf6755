#include <linux/iio/frequency/adrf6755.h>

#define ADRF6755_MIN_ALLOWED_SPI_FREQ 100000
#define ADRF6755_MAX_ALLOWED_SPI_FREQ 20000000

static int adrf6755_spi_probe(struct spi_device *spi)
{
	struct iio_dev *iio_dev;
	struct adrf6755_state *chip;
	int ret;

	iio_dev = devm_iio_device_alloc(&spi->dev, sizeof(*chip));
	if (!iio_dev) {
		return -ENOMEM;
	}

	if (spi->max_speed_hz < ADRF6755_MIN_ALLOWED_SPI_FREQ ||
	    spi->max_speed_hz > ADRF6755_MAX_ALLOWED_SPI_FREQ) {
		dev_err(chip->dev,
			"spi frequency must be within range [%d , %d]\n",
			ADRF6755_MIN_ALLOWED_SPI_FREQ,
			ADRF6755_MAX_ALLOWED_SPI_FREQ);
		return -EINVAL;
	}

	chip = iio_priv(iio_dev);
	chip->dev = &spi->dev;
	ret = devm_mutex_init(chip->dev, &chip->lock);
	if (ret)
		return ret;

	spi_set_drvdata(spi, iio_dev);

	chip->regmap = devm_regmap_init_spi(spi, &adrf6755_regmap_config);
	if (IS_ERR(chip->regmap)) {
		dev_err(chip->dev, "Failed to initialize regmap: %ld\n",
			PTR_ERR(chip->regmap));
		return PTR_ERR(chip->regmap);
	}
	ret = adrf6755_init_regmap_fields(chip);
	if (ret) {
		dev_err(chip->dev, "Failed to initialaize regmap fields: %d\n",
			ret);
		return ret;
	}

	ret = adrf6755_chip_init(chip);
	if (ret) {
		dev_err(chip->dev, "Failed to initialaize adrf6755 chip: %d\n",
			ret);
		return ret;
	}

	iio_dev->info = &adrf6755_info;
	iio_dev->modes = INDIO_DIRECT_MODE;
	iio_dev->channels = adrf6755_chan;
	iio_dev->num_channels = 1;
	iio_dev->name = spi_get_device_id(spi)->name;

	ret = devm_iio_device_register(chip->dev, iio_dev);
	if (ret) {
		return ret;
	}
	dev_info(chip->dev, "Device registered\n");

	return ret;
}

static void adrf6755_spi_remove(struct spi_device *spi)
{
	struct iio_dev *iio_dev = spi_get_drvdata(spi);
	struct adrf6755_state *chip = iio_priv(iio_dev);
	regmap_write_bits(chip->regmap, ADRF6755_REG_CR14, 0xFF, 0x80);
	gpiod_set_value(chip->gpio_txdis, 1);
}

static const struct of_device_id adrf6755_of_spi_match[] = {
	{ .compatible = "adi,adrf6755" },
	{}
};
MODULE_DEVICE_TABLE(of, adrf6755_of_spi_match);

static const struct spi_device_id adrf6755_spi_id[] = { { .name = "adrf6755" },
							{} };
MODULE_DEVICE_TABLE(spi, adrf6755_spi_id);

static struct spi_driver adrf6755_spi_driver = {
	.driver = {
		.name		= "adrf6755",
		.of_match_table	= adrf6755_of_spi_match,
	},
	.probe	  = adrf6755_spi_probe,
	.remove   = adrf6755_spi_remove,
	.id_table = adrf6755_spi_id,
};
module_spi_driver(adrf6755_spi_driver);

MODULE_AUTHOR("Alexey Tugeev <alx.tugeev@gmail.com>");
MODULE_DESCRIPTION("Analog Devices ADRF6755 I/Q modulator driver (SPI)");
MODULE_LICENSE("GPL v2");
MODULE_IMPORT_NS("IIO_ADRF6755");
