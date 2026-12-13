// SPDX-License-Identifier: GPL-2.0-only
/*
 * Lion Semiconductor LN8000 switched-capacitor charger: input OVP setup
 *
 * The LN8000 is a 2:1 charge pump that also carries an input over-voltage
 * protection on VAC. It powers up with that threshold at 6.5 V, which cuts
 * the input off as soon as a USB PD source ramps VBUS towards 9 V. This
 * driver only identifies the chip and programs the VAC OVP threshold; the
 * charge pump itself is left in its power-on (standby) state.
 */

#include <linux/bitfield.h>
#include <linux/err.h>
#include <linux/i2c.h>
#include <linux/kernel.h>
#include <linux/mod_devicetable.h>
#include <linux/module.h>
#include <linux/property.h>
#include <linux/regmap.h>

#define LN8000_REG_DEVICE_ID		0x00
#define LN8000_DEVICE_ID		0x42

#define LN8000_REG_GLITCH_CTRL		0x20
#define LN8000_VAC_OVP_MASK		GENMASK(3, 2)

#define LN8000_REG_MAX			0x4d

/* VAC OVP thresholds selectable in GLITCH_CTRL[3:2], in microvolts */
static const u32 ln8000_vac_ovp_uv[] = {
	6500000, 11000000, 12000000, 13000000,
};

#define LN8000_VAC_OVP_DEFAULT_UV	11000000

static const struct regmap_config ln8000_regmap_config = {
	.reg_bits = 8,
	.val_bits = 8,
	.max_register = LN8000_REG_MAX,
};

static int ln8000_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct regmap *regmap;
	u32 ovp_uv = LN8000_VAC_OVP_DEFAULT_UV;
	unsigned int id, val, sel;
	int ret;

	regmap = devm_regmap_init_i2c(client, &ln8000_regmap_config);
	if (IS_ERR(regmap))
		return dev_err_probe(dev, PTR_ERR(regmap),
				     "failed to init regmap\n");

	ret = regmap_read(regmap, LN8000_REG_DEVICE_ID, &id);
	if (ret)
		return dev_err_probe(dev, ret, "failed to read device id\n");
	if (id != LN8000_DEVICE_ID)
		return dev_err_probe(dev, -ENODEV,
				     "unexpected device id 0x%02x\n", id);

	device_property_read_u32(dev, "lionsemi,vac-ovp-microvolt", &ovp_uv);
	for (sel = 0; sel < ARRAY_SIZE(ln8000_vac_ovp_uv); sel++)
		if (ln8000_vac_ovp_uv[sel] == ovp_uv)
			break;
	if (sel == ARRAY_SIZE(ln8000_vac_ovp_uv))
		return dev_err_probe(dev, -EINVAL,
				     "unsupported VAC OVP %u uV\n", ovp_uv);

	ret = regmap_update_bits(regmap, LN8000_REG_GLITCH_CTRL,
				 LN8000_VAC_OVP_MASK,
				 FIELD_PREP(LN8000_VAC_OVP_MASK, sel));
	if (ret)
		return dev_err_probe(dev, ret, "failed to set VAC OVP\n");

	ret = regmap_read(regmap, LN8000_REG_GLITCH_CTRL, &val);
	if (ret)
		return dev_err_probe(dev, ret, "failed to read back VAC OVP\n");

	dev_info(dev, "VAC OVP %u mV (GLITCH_CTRL 0x%02x)\n",
		 ln8000_vac_ovp_uv[FIELD_GET(LN8000_VAC_OVP_MASK, val)] / 1000,
		 val);

	return 0;
}

static const struct of_device_id ln8000_of_match[] = {
	{ .compatible = "lionsemi,ln8000" },
	{ }
};
MODULE_DEVICE_TABLE(of, ln8000_of_match);

static const struct i2c_device_id ln8000_i2c_id[] = {
	{ "ln8000" },
	{ }
};
MODULE_DEVICE_TABLE(i2c, ln8000_i2c_id);

static struct i2c_driver ln8000_driver = {
	.driver = {
		.name = "ln8000",
		.of_match_table = ln8000_of_match,
	},
	.probe = ln8000_probe,
	.id_table = ln8000_i2c_id,
};
module_i2c_driver(ln8000_driver);

MODULE_DESCRIPTION("Lion Semiconductor LN8000 charge pump input OVP driver");
MODULE_LICENSE("GPL");
