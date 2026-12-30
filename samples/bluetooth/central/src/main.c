/* main.c - Application main entry point */

/*
 * Copyright (c) 2015-2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/types.h>
#include <stddef.h>
#include <errno.h>
#include <inttypes.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/sys/byteorder.h>

static void start_scan(void);

static struct bt_conn *default_conn;

#define BT_ADDR_SIZE 6
#define NUM_ADDR 32
static unsigned long long addr_list[NUM_ADDR] = {0};
static uint8_t rssid_known = 0;

static unsigned long long inline addr_to_ull_le(const unsigned char val[6]) {
    return ((unsigned long long)val[5] << 40) | ((unsigned long long)val[4] << 32) | ((unsigned long long)val[3] << 24) | ((unsigned long long)val[2] << 16) | ((unsigned long long)val[1] << 8) | (unsigned long long)val[0];
}

static void inline ull_to_addr_le(unsigned long long v, unsigned char val[6]) {
    val[0] = (unsigned char)(v & 0xFFULL);
    val[1] = (unsigned char)((v >> 8) & 0xFFULL);
    val[2] = (unsigned char)((v >> 16) & 0xFFULL);
    val[3] = (unsigned char)((v >> 24) & 0xFFULL);
    val[4] = (unsigned char)((v >> 32) & 0xFFULL);
    val[5] = (unsigned char)((v >> 40) & 0xFFULL);
}
#if 0
unsigned long long addr_to_ull_host(const unsigned char val[6]) { unsigned long long v = 0; memcpy(&v, val, 6); return v; }

void ull_to_addr_host(unsigned long long v, unsigned char val[6]) { memcpy(val, &v, 6); }
#endif

static void inline insert_addr(bt_addr_le_t *addr)
{
	char addr_str[BT_ADDR_LE_STR_LEN];
    bt_addr_le_to_str(addr, addr_str, sizeof(addr_str));
    printk("%d: %s ", (int)rssid_known, addr_str);
    if (rssid_known == 0)
    {
        //memcpy((char *)&addr_list[rssid_known++], addr->a.val, BT_ADDR_SIZE);
        addr_list[rssid_known++] = addr_to_ull_le(addr->a.val);
        printk("inserted %llu on position %" PRIu8 " with origin value %s\n", addr_list[rssid_known-1], rssid_known-1, addr_str);
        //memcpy(addr->a.val, (char *)&addr_list[rssid_known], BT_ADDR_SIZE);
        ull_to_addr_le(addr_list[rssid_known], addr->a.val);
        bt_addr_le_to_str(addr, addr_str, sizeof(addr_str));
        printk("back conversion doesn't change %s\n", addr_str);
    }
    else
    {
        uint8_t tmp_rssid_known = rssid_known;
        uint8_t curr_index = tmp_rssid_known / 2;
        if (NUM_ADDR <= rssid_known)
        {
            printk("limit exceeded: %d", (int)rssid_known);
            for (int j = 0; j < rssid_known; j++)
                printk("limit exceeded: %lld ", addr_list[j]);
            return;
        }
        addr_list[rssid_known++] = addr_to_ull_le(addr->a.val);
        printk("inserted %llu on position %" PRIu8 " with origin value %s\n", addr_list[rssid_known], rssid_known, addr_str);

//        do
//        {
//            if (rssid_known == 0)
//            {
//                memcpy((char *)&addr_list[curr_index], addr->a.val, BT_ADDR_SIZE);
//            }
//            else if (addr_list[curr_index] < addr->a.val)
//            {
//                memcpy((char *)&addr_list[curr_index+1], addr->a.val, BT_ADDR_SIZE);
//            }
//            else if (addr_list[curr_index] > addr->a.val)
//            {
//                memcpy((char *)&addr_list[curr_index+1], addr->a.val, BT_ADDR_SIZE);
//                memcpy((char *)&addr_list[curr_index+1], addr->a.val, BT_ADDR_SIZE);
//            }
//            tmp_rssid_known = tmp_rssid_known / 2;
//        } while (tmp_rssid_known / 2 > 0);
    }
}

static bool inline in_addr_list(bt_addr_le_t *addr)
{
    unsigned long long tmp = 0;
    for (int i = 0; i < rssid_known; i++)
    {
        tmp = addr_to_ull_le(addr->a.val);
        memcpy((char *)&tmp, addr->a.val, BT_ADDR_SIZE);
        if (addr_list[i] == tmp)
            return true;
//        printk("to insert %llu is not %llu\n", tmp, addr_list[i]);
    }
    return false;
}

static void device_found(const bt_addr_le_t *addr, int8_t rssi, uint8_t type,
			 struct net_buf_simple *ad)
{
	int err;
	char addr_str[BT_ADDR_LE_STR_LEN];
    static int mutex = 0;
    bt_addr_le_t tmp;
    tmp.type=0;

    if (mutex == 0)
    {
        ++mutex;
        if (default_conn) {
            goto free_resources;
        }

        /* We're only interested in connectable events */
        if (type != BT_GAP_ADV_TYPE_ADV_IND &&
            type != BT_GAP_ADV_TYPE_ADV_DIRECT_IND) {
            goto free_resources;
        }

        bt_addr_le_to_str(addr, addr_str, sizeof(addr_str));

        if (!in_addr_list(addr))
        {
            printk("Device found: %s (RSSI %d) %" PRIu8 "\n", addr_str, rssi, addr->type);
            for (int j = 0; j < rssid_known; j++)
            {
                ull_to_addr_le(addr_list[j], tmp.a.val);
                bt_addr_le_to_str(&tmp, addr_str, sizeof(addr_str));
                printk("known: %lld: %s\n", addr_list[j], addr_str);
            }
            insert_addr(addr);
        }
        else
        {
            //printk("Device updated: %s (RSSI %d)\n", addr_str, rssi);
        }

        /* connect only to devices in close proximity */
        if (rssi < -50) {
            //printk("Device with too low rssi: %s (RSSI %d)\n", addr_str, rssi);
            goto free_resources;
        }

        if (bt_le_scan_stop()) {
            printk("stopping\n");
            goto free_resources;
        }

        err = bt_conn_le_create(addr, BT_CONN_LE_CREATE_CONN,
                    BT_LE_CONN_PARAM_DEFAULT, &default_conn);
        if (err) {
            printk("Create conn to %s failed (%d)\n", addr_str, err);
            start_scan();
        }
free_resources:
        --mutex;
    }
    else
    {
        while (mutex != 0)
        {
            printk("mutex wait\n");
            k_sleep(K_MSEC(1000));
        }
    }
}

static void start_scan(void)
{
	int err;

	/* This demo doesn't require active scan */
	err = bt_le_scan_start(BT_LE_SCAN_PASSIVE, device_found);
	if (err) {
		printk("Scanning failed to start (err %d)\n", err);
		return;
	}

	printk("Scanning successfully started\n");
}

static void connected(struct bt_conn *conn, uint8_t err)
{
	char addr[BT_ADDR_LE_STR_LEN];

	bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));

	if (err) {
		printk("Failed to connect to %s %u %s\n", addr, err, bt_hci_err_to_str(err));

		bt_conn_unref(default_conn);
		default_conn = NULL;

		start_scan();
		return;
	}

	if (conn != default_conn) {
		return;
	}

	printk("Connected: %s\n", addr);

	bt_conn_disconnect(conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
	char addr[BT_ADDR_LE_STR_LEN];

	if (conn != default_conn) {
		return;
	}

	bt_addr_le_to_str(bt_conn_get_dst(conn), addr, sizeof(addr));

	printk("Disconnected: %s, reason 0x%02x %s\n", addr, reason, bt_hci_err_to_str(reason));

	bt_conn_unref(default_conn);
	default_conn = NULL;

	start_scan();
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.connected = connected,
	.disconnected = disconnected,
};

int main(void)
{
	int err;

	err = bt_enable(NULL);
	if (err) {
		printk("Bluetooth init failed (err %d)\n", err);
		return 0;
	}

	printk("Bluetooth initialized\n");

	start_scan();
	return 0;
}
