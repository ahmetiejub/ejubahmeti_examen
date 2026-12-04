#include <linux/module.h>
#include <linux/i2c.h>
#include <linux/of.h>
#include <linux/miscdevice.h>
#include <linux/fs.h>
#include <linux/slab.h>
#include <linux/delay.h>

#define REG_WHO_AM_I	0x0F
#define REG_CTRL1	0x20
#define REG_TEMP_OUT_L	0x2B
#define WHO_AM_I_ID	0xBD
#define CTRL1_PD	0x80
#define CTRL1_ODR_1HZ	0x10
#define CTRL1_BDU	0x04

struct lps {
	struct i2c_client *client;
	struct miscdevice misc;
};

static int lps_read_mdegc(struct lps *l, int *mdegc)
{
	u8 buf[2];
	s16 raw;
	int ret;

	ret = i2c_smbus_read_i2c_block_data(l->client, REG_TEMP_OUT_L | 0x80, 2, buf);
	if (ret != 2)
		return ret < 0 ? ret : -EIO;
	raw = (s16)((buf[1] << 8) | buf[0]);
	/* T(C) = 42.5 + raw / 480 */
	*mdegc = 42500 + ((int)raw * 1000) / 480;
	return 0;
}

static ssize_t lps_read(struct file *f, char __user *ubuf, size_t len, loff_t *off)
{
	struct miscdevice *m = f->private_data;
	struct lps *l = container_of(m, struct lps, misc);
	char tmp[32];
	int mdegc, n, ret;

	ret = lps_read_mdegc(l, &mdegc);
	if (ret)
		return ret;
	n = scnprintf(tmp, sizeof(tmp), "%d\n", mdegc);
	return simple_read_from_buffer(ubuf, len, off, tmp, n);
}

static const struct file_operations lps_fops = {
	.owner = THIS_MODULE,
	.read  = lps_read,
};

static int lps_probe(struct i2c_client *client)
{
	struct lps *l;
	int id, ret;

	id = i2c_smbus_read_byte_data(client, REG_WHO_AM_I);
	if (id < 0)
		return id;
	if (id != WHO_AM_I_ID) {
		dev_err(&client->dev, "bad WHO_AM_I: 0x%02x\n", id);
		return -ENODEV;
	}

	l = devm_kzalloc(&client->dev, sizeof(*l), GFP_KERNEL);
	if (!l)
		return -ENOMEM;
	l->client = client;

	ret = i2c_smbus_write_byte_data(client, REG_CTRL1,
					CTRL1_PD | CTRL1_ODR_1HZ | CTRL1_BDU);
	if (ret)
		return ret;
	msleep(1100);

	l->misc.minor = MISC_DYNAMIC_MINOR;
	l->misc.name  = "lps25h_temp";
	l->misc.fops  = &lps_fops;
	l->misc.mode  = 0444;
	i2c_set_clientdata(client, l);

	dev_info(&client->dev, "LPS25H found, /dev/lps25h_temp (millidegrees C)\n");
	return misc_register(&l->misc);
}

static void lps_remove(struct i2c_client *client)
{
	struct lps *l = i2c_get_clientdata(client);

	i2c_smbus_write_byte_data(client, REG_CTRL1, 0);
	misc_deregister(&l->misc);
}

static const struct of_device_id lps_of_match[] = {
	{ .compatible = "training,lps25h" },
	{ }
};
MODULE_DEVICE_TABLE(of, lps_of_match);

static const struct i2c_device_id lps_id[] = {
	{ "lps25h_training" },
	{ }
};
MODULE_DEVICE_TABLE(i2c, lps_id);

static struct i2c_driver lps_driver = {
	.driver = {
		.name = "lps25h_training",
		.of_match_table = lps_of_match,
	},
	.probe    = lps_probe,
	.remove   = lps_remove,
	.id_table = lps_id,
};
module_i2c_driver(lps_driver);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("Ejub Ahmeti");
MODULE_DESCRIPTION("LPS25H temperature driver");
