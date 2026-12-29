// main/lc_net.h — Wi-Fi time sync, almanac updates and Bluetooth (BLUFI)
// provisioning. All radio work runs in one worker task; the app sends commands
// and reads a status snapshot. Never blocks the caller.
#pragma once

#include "esp_err.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    LC_WIFI_STATE_NOT_SET = 0,
    LC_WIFI_STATE_SAVED,
    LC_WIFI_STATE_CONNECTING,
    LC_WIFI_STATE_CONNECTED,
    LC_WIFI_STATE_FAILED,
} lc_wifi_state_t;

typedef enum {
    LC_UPD_IDLE = 0,
    LC_UPD_CHECKING,
    LC_UPD_UPDATED,
    LC_UPD_LATEST,
    LC_UPD_NO_WIFI,
    LC_UPD_FAILED,
} lc_update_state_t;

typedef enum {
    LC_PROV_OFF = 0,
    LC_PROV_STARTING,
    LC_PROV_WAITING,
    LC_PROV_PHONE,
    LC_PROV_CONNECTING,
    LC_PROV_DONE,
    LC_PROV_FAILED,
} lc_prov_state_t;

typedef enum {
    LC_NET_MSG_NONE = 0,
    LC_NET_MSG_SYNCING,
    LC_NET_MSG_SYNC_OK,
    LC_NET_MSG_SYNC_FAILED,
    LC_NET_MSG_FORGOTTEN,
} lc_net_msg_t;

typedef struct {
    lc_wifi_state_t wifi;
    lc_update_state_t update;
    lc_prov_state_t prov;
    lc_net_msg_t msg;
    char ssid[33];       // printable ASCII only; empty when unknown or not displayable
    bool busy;           // radio in use: keep the device awake
} lc_net_status_t;

// Called from the worker task whenever the status changes, and with a newly
// downloaded, validated almanac file. The data callback takes ownership of
// `file` (free() it or keep it) and returns true when it installed newer data.
typedef void (*lc_net_status_cb_t)(void);
typedef bool (*lc_net_data_cb_t)(uint8_t *file, size_t size);

esp_err_t lc_net_init(lc_net_status_cb_t on_status, lc_net_data_cb_t on_data);
void lc_net_get_status(lc_net_status_t *out);

// Connects with the saved network, syncs the clock (SNTP) and downloads the
// almanac for year_a and year_b. `manual` reports the outcome on the Wi-Fi page.
void lc_net_sync(bool manual, int year_a, int year_b);
void lc_net_update(int year_a, int year_b);
void lc_net_provision_start(void);
void lc_net_provision_stop(void);
void lc_net_forget(void);
