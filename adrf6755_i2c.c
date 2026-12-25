#include <linux/iio/frequency/adrf6755.h>

static int adrf6755_i2c_probe(struct i2c_client *i2c)
{
	struct iio_dev *iio_dev;
	struct adrf6755_state *chip;
	int ret;

	iio_dev = devm_iio_device_alloc(&i2c->dev, sizeof(*chip));
	if (!iio_dev) {
		return -ENOMEM;
	}

	chip = iio_priv(iio_dev);
	chip->dev = &i2c->dev;
	ret = devm_mutex_init(chip->dev, &chip->lock);
	if (ret)
		return ret;

	i2c_set_clientdata(i2c, iio_dev);

	chip->regmap = devm_regmap_init_i2c(i2c, &adrf6755_regmap_config);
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
	iio_dev->name = i2c->name;

	ret = devm_iio_device_register(chip->dev, iio_dev);
	if (ret) {
		return ret;
	}
	dev_info(chip->dev, "Device registered\n");

	return ret;
}

static void adrf6755_i2c_remove(struct i2c_client *i2c)
{
	struct iio_dev *iio_dev = i2c_get_clientdata(i2c);
	struct adrf6755_state *chip = iio_priv(iio_dev);
	regmap_write_bits(chip->regmap, ADRF6755_REG_CR14, 0xFF, 0x80);

	gpiod_set_value(chip->gpio_txdis, 1);
}

static const struct of_device_id adrf6755_of_i2c_match[] = {
	{ .compatible = "adi,adrf6755" },
	{}
};
MODULE_DEVICE_TABLE(of, adrf6755_of_i2c_match);

static const struct i2c_device_id adrf6755_i2c_id[] = { { .name = "adrf6755" },
							{} };
MODULE_DEVICE_TABLE(i2c, adrf6755_i2c_id);
static struct i2c_driver adrf6755_i2c_driver = {
	.driver = {
		.name		= "adrf6755",
		.of_match_table	= adrf6755_of_i2c_match,
	},
	.probe	  = adrf6755_i2c_probe,
	.remove   = adrf6755_i2c_remove,
	.id_table = adrf6755_i2c_id,
};
module_i2c_driver(adrf6755_i2c_driver);

MODULE_AUTHOR("Alexey Tugeev <alx.tugeev@gmail.com>");
MODULE_DESCRIPTION("Analog Devices ADRF6755 I/Q moduadrflator driver (I2C)");
MODULE_LICENSE("GPL v2");
MODULE_IMPORT_NS("IIO_ADRF6755");
