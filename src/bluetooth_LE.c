#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/uuid.h>

/* Nordic UART Service UUIDs: RX = laptop -> ESP32, TX = ESP32 -> laptop */
#define NUS_UUID(n) BT_UUID_128_ENCODE(n, 0xb5a3, 0xf393, 0xe0a9, 0xe50e24dcca9e)
static const struct bt_uuid_128 svc_uuid = BT_UUID_INIT_128(NUS_UUID(0x6e400001));
static const struct bt_uuid_128 rx_uuid  = BT_UUID_INIT_128(NUS_UUID(0x6e400002));
static const struct bt_uuid_128 tx_uuid  = BT_UUID_INIT_128(NUS_UUID(0x6e400003));

static ssize_t on_rx(struct bt_conn *conn, const struct bt_gatt_attr *attr,
		     const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
	printk("RX: %.*s\n", (int)len, (const char *)buf);
	return len;
}

static void on_ccc(const struct bt_gatt_attr *attr, uint16_t value)
{
	printk("Notifications %s\n", value == BT_GATT_CCC_NOTIFY ? "on" : "off");
}

BT_GATT_SERVICE_DEFINE(nus_svc,
	BT_GATT_PRIMARY_SERVICE(&svc_uuid),
	BT_GATT_CHARACTERISTIC(&rx_uuid.uuid,
			       BT_GATT_CHRC_WRITE | BT_GATT_CHRC_WRITE_WITHOUT_RESP,
			       BT_GATT_PERM_WRITE, NULL, on_rx, NULL),
	BT_GATT_CHARACTERISTIC(&tx_uuid.uuid, BT_GATT_CHRC_NOTIFY,
			       BT_GATT_PERM_NONE, NULL, NULL, NULL),
	BT_GATT_CCC(on_ccc, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
);

static const struct bt_data ad[] = {
	BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
	BT_DATA_BYTES(BT_DATA_UUID128_ALL, NUS_UUID(0x6e400001)),
};

static const struct bt_data sd[] = {
	BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME,
		sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static void adv_start(struct k_work *work)
{
	int err = bt_le_adv_start(BT_LE_ADV_PARAM(BT_LE_ADV_OPT_CONNECTABLE |
						  BT_LE_ADV_OPT_ONE_TIME,
						  BT_GAP_ADV_FAST_INT_MIN_2,
						  BT_GAP_ADV_FAST_INT_MAX_2,
						  NULL),
				  ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));

	printk(err ? "Advertising failed (%d)\n" : "Advertising\n", err);
}
static K_WORK_DEFINE(adv_work, adv_start);

static void connected(struct bt_conn *conn, uint8_t err)
{
	printk("Connected (err %u)\n", err);
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	printk("Disconnected (reason %u)\n", reason);
}

/* Connection object is free again, safe to advertise */
static void recycled(void)
{
	k_work_submit(&adv_work);
}

BT_CONN_CB_DEFINE(conn_cbs) = {
	.connected = connected,
	.disconnected = disconnected,
	.recycled = recycled,
};

int main(void)
{
	int err = bt_enable(NULL);
	int count = 0;

	if (err) {
		printk("bt_enable failed (%d)\n", err);
		return 0;
	}
	k_work_submit(&adv_work);

	while (1) {
		char msg[20];
		int len = snprintk(msg, sizeof(msg), "count %d", count++);

		/* Fails harmlessly until the laptop subscribes */
		bt_gatt_notify(NULL, &nus_svc.attrs[4], msg, len);
		k_sleep(K_SECONDS(2));
	}
	return 0;
}