// main/lc_net.c — one worker task owns Wi-Fi, SNTP, HTTPS downloads and BLUFI.
// BLUFI handling is adapted from the demo/blufi-provisioning branch (c5fd015).
// Event handlers only flip flags, set event bits and post status; slow work
// stays in the worker. Wi-Fi passwords are never logged.
#include "lc_net.h"

#include "lc_almanac.h"
#include "lc_blufi_security.h"
#include "lc_store.h"
#include "lc_time.h"

#include "esp_blufi.h"
#include "esp_blufi_api.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *TAG = "lc_net";

// Yearly almanac files published with this application. Earlier releases used
// the pre-rename branch path, which GitHub redirects to main.
#define UPDATE_URL_FMT \
    "https://raw.githubusercontent.com/chryw/folotoy-lucky-calendar/main/data/almanac/%d.bin"
// The FoloToy provisioning mini program lists devices whose name starts with "BLUFI".
static const char *DEVICE_NAME = "BLUFI_FoloPassport";

#define CONNECT_TIMEOUT_MS 20000
#define SNTP_TIMEOUT_MS 10000
#define CONNECT_RETRIES 3
#define BLUFI_AP_LIST_COUNT 16
#define BIT_GOT_IP BIT0
#define BIT_FAIL BIT1

typedef enum {
    CMD_SYNC = 0,
    CMD_UPDATE,
    CMD_PROV_START,
    CMD_PROV_STOP,
    CMD_PROV_ONLINE,
    CMD_FORGET,
} cmd_type_t;

typedef struct {
    cmd_type_t type;
    bool manual;
    int16_t year_a;
    int16_t year_b;
} cmd_t;

static QueueHandle_t s_queue;
static EventGroupHandle_t s_events;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static lc_net_status_t s_status;
static lc_net_status_cb_t s_on_status;
static lc_net_data_cb_t s_on_data;

static esp_netif_t *s_netif;
static wifi_config_t s_sta_config;
static bool s_wifi_ready;
static bool s_wifi_started;
static volatile bool s_want_connect;
static volatile int s_retries;
static volatile bool s_got_ip;
static volatile bool s_provisioning;
static volatile bool s_reconnect_after_disconnect;
static volatile bool s_ble_connected;
static bool s_host_initialized;
static bool s_host_running;
static bool s_gatt_initialized;
static bool s_btc_initialized;
static bool s_profile_initialized;
static SemaphoreHandle_t s_host_stopped;

// ---------------------------------------------------------------- status

static void notify(void)
{
    if (s_on_status) s_on_status();
}

#define SET_STATUS(field, value)        \
    do {                                \
        taskENTER_CRITICAL(&s_lock);    \
        s_status.field = (value);       \
        taskEXIT_CRITICAL(&s_lock);     \
        notify();                       \
    } while (0)

void lc_net_get_status(lc_net_status_t *out)
{
    taskENTER_CRITICAL(&s_lock);
    *out = s_status;
    taskEXIT_CRITICAL(&s_lock);
}

static bool has_ssid(void)
{
    return s_sta_config.sta.ssid[0] != '\0';
}

static void publish_ssid(void)
{
    char shown[33] = { 0 };
    size_t len = strnlen((const char *)s_sta_config.sta.ssid, sizeof(s_sta_config.sta.ssid));
    bool printable = len < sizeof(shown);
    for (size_t i = 0; i < len && printable; i++) {
        uint8_t c = s_sta_config.sta.ssid[i];
        printable = c >= 0x20 && c <= 0x7E;
    }
    // Only ASCII names are shown; the fonts do not cover arbitrary network text.
    if (printable) memcpy(shown, s_sta_config.sta.ssid, len);
    taskENTER_CRITICAL(&s_lock);
    memcpy(s_status.ssid, shown, sizeof(shown));
    taskEXIT_CRITICAL(&s_lock);
}

static lc_wifi_state_t idle_wifi_state(void)
{
    return has_ssid() ? LC_WIFI_STATE_SAVED : LC_WIFI_STATE_NOT_SET;
}

// ---------------------------------------------------------------- BLUFI

static void send_wifi_report(esp_blufi_sta_conn_state_t state)
{
    wifi_mode_t mode = WIFI_MODE_STA;
    esp_wifi_get_mode(&mode);
    esp_blufi_extra_info_t info = { 0 };
    size_t ssid_len = strnlen((const char *)s_sta_config.sta.ssid, sizeof(s_sta_config.sta.ssid));
    if (ssid_len > 0) {
        info.sta_ssid = s_sta_config.sta.ssid;
        info.sta_ssid_len = ssid_len;
    }
    esp_blufi_send_wifi_conn_report(mode, state, 0, &info);
}

static void send_wifi_list(void)
{
    uint16_t count = BLUFI_AP_LIST_COUNT;
    wifi_ap_record_t *records = calloc(BLUFI_AP_LIST_COUNT, sizeof(*records));
    esp_blufi_ap_record_t *list = calloc(BLUFI_AP_LIST_COUNT, sizeof(*list));
    if (!records || !list || esp_wifi_scan_get_ap_records(&count, records) != ESP_OK) {
        esp_blufi_send_error_info(ESP_BLUFI_WIFI_SCAN_FAIL);
    } else {
        for (uint16_t i = 0; i < count; i++) {
            list[i].rssi = records[i].rssi;
            memcpy(list[i].ssid, records[i].ssid, sizeof(list[i].ssid));
        }
        if (s_ble_connected) esp_blufi_send_wifi_list(count, list);
    }
    free(records);
    free(list);
}

static void request_wifi_connect(void)
{
    bool was_connected = s_got_ip;
    s_want_connect = true;
    s_retries = 0;
    s_got_ip = false;
    SET_STATUS(prov, LC_PROV_CONNECTING);
    SET_STATUS(wifi, LC_WIFI_STATE_CONNECTING);
    if (was_connected) {
        s_reconnect_after_disconnect = true;
        if (esp_wifi_disconnect() == ESP_OK) return;
        s_reconnect_after_disconnect = false;
    }
    if (esp_wifi_connect() != ESP_OK) {
        SET_STATUS(prov, LC_PROV_FAILED);
        SET_STATUS(wifi, LC_WIFI_STATE_FAILED);
    }
}

static void blufi_event(esp_blufi_cb_event_t event, esp_blufi_cb_param_t *param)
{
    switch (event) {
    case ESP_BLUFI_EVENT_INIT_FINISH:
        esp_blufi_adv_start_with_name(DEVICE_NAME);
        SET_STATUS(prov, s_got_ip ? LC_PROV_DONE : LC_PROV_WAITING);
        break;
    case ESP_BLUFI_EVENT_BLE_CONNECT:
        s_ble_connected = true;
        esp_blufi_adv_stop();
        if (lc_blufi_security_init() != 0) {
            SET_STATUS(prov, LC_PROV_FAILED);
        } else if (!s_got_ip) {
            SET_STATUS(prov, LC_PROV_PHONE);
        }
        break;
    case ESP_BLUFI_EVENT_BLE_DISCONNECT:
        s_ble_connected = false;
        lc_blufi_security_deinit();
        esp_blufi_adv_start_with_name(DEVICE_NAME);
        SET_STATUS(prov, s_got_ip ? LC_PROV_DONE : LC_PROV_WAITING);
        break;
    case ESP_BLUFI_EVENT_SET_WIFI_OPMODE:
        esp_wifi_set_mode(WIFI_MODE_STA);
        break;
    case ESP_BLUFI_EVENT_RECV_STA_BSSID:
        memcpy(s_sta_config.sta.bssid, param->sta_bssid.bssid, 6);
        s_sta_config.sta.bssid_set = true;
        break;
    case ESP_BLUFI_EVENT_RECV_STA_SSID:
        if (param->sta_ssid.ssid_len >= (int)sizeof(s_sta_config.sta.ssid)) {
            esp_blufi_send_error_info(ESP_BLUFI_DATA_FORMAT_ERROR);
            break;
        }
        memset(&s_sta_config, 0, sizeof(s_sta_config));
        s_sta_config.sta.threshold.authmode = WIFI_AUTH_OPEN;
        memcpy(s_sta_config.sta.ssid, param->sta_ssid.ssid, param->sta_ssid.ssid_len);
        publish_ssid();
        break;
    case ESP_BLUFI_EVENT_RECV_STA_PASSWD:
        if (param->sta_passwd.passwd_len >= (int)sizeof(s_sta_config.sta.password)) {
            esp_blufi_send_error_info(ESP_BLUFI_DATA_FORMAT_ERROR);
            break;
        }
        memset(s_sta_config.sta.password, 0, sizeof(s_sta_config.sta.password));
        memcpy(s_sta_config.sta.password, param->sta_passwd.passwd, param->sta_passwd.passwd_len);
        break;
    case ESP_BLUFI_EVENT_REQ_CONNECT_TO_AP:
        // Credentials are applied here, not as they arrive: set_config fails while a
        // retry with the previously saved network is still connecting.
        s_want_connect = false;
        esp_wifi_disconnect();
        if (esp_wifi_set_config(WIFI_IF_STA, &s_sta_config) != ESP_OK) {
            send_wifi_report(ESP_BLUFI_STA_CONN_FAIL);
            SET_STATUS(prov, LC_PROV_FAILED);
            break;
        }
        request_wifi_connect();
        break;
    case ESP_BLUFI_EVENT_REQ_DISCONNECT_FROM_AP:
    case ESP_BLUFI_EVENT_DEAUTHENTICATE_STA:
        s_want_connect = false;
        esp_wifi_disconnect();
        break;
    case ESP_BLUFI_EVENT_GET_WIFI_STATUS:
        send_wifi_report(s_got_ip ? ESP_BLUFI_STA_CONN_SUCCESS
                                  : s_want_connect ? ESP_BLUFI_STA_CONNECTING
                                                   : ESP_BLUFI_STA_CONN_FAIL);
        break;
    case ESP_BLUFI_EVENT_GET_WIFI_LIST: {
        wifi_scan_config_t config = { 0 };
        if (esp_wifi_scan_start(&config, false) != ESP_OK) {
            esp_blufi_send_error_info(ESP_BLUFI_WIFI_SCAN_FAIL);
        }
        break;
    }
    case ESP_BLUFI_EVENT_RECV_SLAVE_DISCONNECT_BLE:
        esp_blufi_disconnect();
        break;
    case ESP_BLUFI_EVENT_REPORT_ERROR:
        esp_blufi_send_error_info(param->report_error.state);
        break;
    default:
        break;
    }
}

static esp_blufi_callbacks_t s_callbacks = {
    .event_cb = blufi_event,
    .negotiate_data_handler = lc_blufi_negotiate,
    .encrypt_func = lc_blufi_encrypt,
    .decrypt_func = lc_blufi_decrypt,
    .checksum_func = lc_blufi_checksum,
};

static void blufi_reset(int reason)
{
    ESP_LOGE(TAG, "NimBLE reset: %d", reason);
    SET_STATUS(prov, LC_PROV_FAILED);
}

static void blufi_sync(void)
{
    if (esp_blufi_profile_init() == 0) {
        s_profile_initialized = true;
    } else {
        SET_STATUS(prov, LC_PROV_FAILED);
    }
}

static void host_task(void *arg)
{
    (void)arg;
    nimble_port_run();
    if (s_host_stopped) xSemaphoreGive(s_host_stopped);
    nimble_port_freertos_deinit();
}

static esp_err_t host_start(void)
{
    esp_err_t err = esp_blufi_register_callbacks(&s_callbacks);
    if (err != ESP_OK) return err;
    err = nimble_port_init();
    if (err != ESP_OK) return err;
    s_host_initialized = true;
    s_host_stopped = xSemaphoreCreateBinary();
    if (!s_host_stopped) return ESP_ERR_NO_MEM;
    ble_hs_cfg.reset_cb = blufi_reset;
    ble_hs_cfg.sync_cb = blufi_sync;
    ble_hs_cfg.gatts_register_cb = esp_blufi_gatt_svr_register_cb;
    if (esp_blufi_gatt_svr_init() != 0) return ESP_FAIL;
    s_gatt_initialized = true;
    if (ble_svc_gap_device_name_set(DEVICE_NAME) != 0) return ESP_FAIL;
    esp_blufi_btc_init();
    s_btc_initialized = true;
    err = esp_nimble_enable(host_task);
    if (err == ESP_OK) s_host_running = true;
    return err;
}

static void host_stop(void)
{
    s_ble_connected = false;
    if (s_host_initialized) {
        if (s_profile_initialized) esp_blufi_adv_stop();
        if (s_gatt_initialized) {
            esp_blufi_gatt_svr_deinit();
            s_gatt_initialized = false;
        }
        bool stopped = !s_host_running;
        if (s_host_running && nimble_port_stop() == 0) {
            xSemaphoreTake(s_host_stopped, portMAX_DELAY);
            stopped = true;
        }
        if (stopped) nimble_port_deinit();
        s_host_running = false;
        if (s_profile_initialized) {
            esp_blufi_profile_deinit();
            s_profile_initialized = false;
        }
        if (s_btc_initialized) {
            esp_blufi_btc_deinit();
            s_btc_initialized = false;
        }
        s_host_initialized = false;
    }
    // Only after BTC is gone can no encrypt/decrypt/negotiate callback still use it.
    lc_blufi_security_deinit();
    if (s_host_stopped) {
        vSemaphoreDelete(s_host_stopped);
        s_host_stopped = NULL;
    }
}

// ---------------------------------------------------------------- Wi-Fi

static void wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    if (id == WIFI_EVENT_STA_START) {
        if (s_want_connect) esp_wifi_connect();
    } else if (id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *event = data;
        ESP_LOGW(TAG, "Wi-Fi disconnected, reason=%u", event->reason);
        s_got_ip = false;
        if (s_reconnect_after_disconnect) {
            s_reconnect_after_disconnect = false;
            esp_wifi_connect();
            return;
        }
        if (s_want_connect && s_retries < CONNECT_RETRIES) {
            s_retries++;
            esp_wifi_connect();
            return;
        }
        bool was_connecting = s_want_connect;
        s_want_connect = false;
        xEventGroupSetBits(s_events, BIT_FAIL);
        if (s_provisioning && s_ble_connected && was_connecting) {
            send_wifi_report(ESP_BLUFI_STA_CONN_FAIL);
        }
        if (s_provisioning) SET_STATUS(prov, s_ble_connected ? LC_PROV_PHONE : LC_PROV_WAITING);
        SET_STATUS(wifi, was_connecting ? LC_WIFI_STATE_FAILED : idle_wifi_state());
    } else if (id == WIFI_EVENT_SCAN_DONE) {
        if (s_provisioning) send_wifi_list();
    }
}

static void ip_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    (void)data;
    if (id != IP_EVENT_STA_GOT_IP) return;
    s_got_ip = true;
    s_want_connect = false;
    xEventGroupSetBits(s_events, BIT_GOT_IP);
    SET_STATUS(wifi, LC_WIFI_STATE_CONNECTED);
    if (s_provisioning) {
        if (s_ble_connected) send_wifi_report(ESP_BLUFI_STA_CONN_SUCCESS);
        SET_STATUS(prov, LC_PROV_DONE);
        cmd_t cmd = { .type = CMD_PROV_ONLINE };
        xQueueSend(s_queue, &cmd, 0);
    }
}

static esp_err_t wifi_prepare(void)
{
    if (s_wifi_ready) return ESP_OK;
    esp_err_t err = lc_store_init();
    if (err == ESP_OK) err = esp_netif_init();
    if (err == ESP_OK) {
        err = esp_event_loop_create_default();
        if (err == ESP_ERR_INVALID_STATE) err = ESP_OK;
    }
    if (err != ESP_OK) return err;
    s_netif = esp_netif_create_default_wifi_sta();
    if (!s_netif) return ESP_ERR_NO_MEM;
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&config);
    if (err == ESP_OK) {
        err = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, NULL, NULL);
    }
    if (err == ESP_OK) {
        err = esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, ip_event, NULL, NULL);
    }
    if (err == ESP_OK) err = esp_wifi_set_storage(WIFI_STORAGE_FLASH);
    if (err == ESP_OK) err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err == ESP_OK) err = esp_wifi_get_config(WIFI_IF_STA, &s_sta_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi init failed: %s", esp_err_to_name(err));
        return err;
    }
    s_wifi_ready = true;
    publish_ssid();
    SET_STATUS(wifi, idle_wifi_state());
    return ESP_OK;
}

static bool wifi_connect(void)
{
    if (!has_ssid()) return false;
    if (s_got_ip) return true;
    xEventGroupClearBits(s_events, BIT_GOT_IP | BIT_FAIL);
    s_want_connect = true;
    s_retries = 0;
    SET_STATUS(wifi, LC_WIFI_STATE_CONNECTING);
    esp_err_t err;
    if (!s_wifi_started) {
        err = esp_wifi_start();  // STA_START connects
        s_wifi_started = err == ESP_OK;
    } else {
        err = esp_wifi_connect();
    }
    if (err != ESP_OK) {
        s_want_connect = false;
        SET_STATUS(wifi, LC_WIFI_STATE_FAILED);
        return false;
    }
    EventBits_t bits = xEventGroupWaitBits(s_events, BIT_GOT_IP | BIT_FAIL, pdFALSE, pdFALSE,
                                           pdMS_TO_TICKS(CONNECT_TIMEOUT_MS));
    if (bits & BIT_GOT_IP) return true;
    s_want_connect = false;
    SET_STATUS(wifi, LC_WIFI_STATE_FAILED);
    return false;
}

// Turns the radio off unless Bluetooth provisioning still needs it.
static void wifi_idle(void)
{
    if (s_provisioning || !s_wifi_started) return;
    s_want_connect = false;
    esp_wifi_disconnect();
    esp_wifi_stop();
    s_wifi_started = false;
    s_got_ip = false;
    SET_STATUS(wifi, idle_wifi_state());
}

// ---------------------------------------------------------------- sync and update

static bool sntp_sync(void)
{
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    if (esp_netif_sntp_init(&config) != ESP_OK) return false;
    bool ok = esp_netif_sntp_sync_wait(pdMS_TO_TICKS(SNTP_TIMEOUT_MS)) == ESP_OK;
    esp_netif_sntp_deinit();
    if (ok) {
        lc_time_save();
        lc_store_save_i64("synced", (int64_t)time(NULL));
    }
    return ok;
}

typedef enum { DL_INSTALLED, DL_SAME, DL_MISSING, DL_FAILED } download_t;

static download_t download_year(int year)
{
    char url[160];
    snprintf(url, sizeof(url), UPDATE_URL_FMT, year);
    esp_http_client_config_t config = {
        .url = url,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 10000,
        .buffer_size = 1024,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return DL_FAILED;
    download_t result = DL_FAILED;
    uint8_t *buf = NULL;
    if (esp_http_client_open(client, 0) != ESP_OK) goto done;
    esp_http_client_fetch_headers(client);
    int status = esp_http_client_get_status_code(client);
    if (status == 404) {
        result = DL_MISSING;
        goto done;
    }
    if (status != 200) {
        ESP_LOGW(TAG, "almanac %d: HTTP %d", year, status);
        goto done;
    }
    buf = malloc(LC_ALMANAC_MAX_FILE_SIZE + 1);
    if (!buf) goto done;
    int total = 0;
    for (;;) {
        int n = esp_http_client_read(client, (char *)buf + total, LC_ALMANAC_MAX_FILE_SIZE + 1 - total);
        if (n < 0) goto done;
        if (n == 0) break;
        total += n;
        if (total > LC_ALMANAC_MAX_FILE_SIZE) goto done;
    }
    lc_year_t parsed;
    lc_almanac_err_t err = lc_almanac_parse(buf, (size_t)total, &parsed);
    if (err != LC_ALMANAC_OK || parsed.year != year) {
        ESP_LOGW(TAG, "almanac %d: rejected (%d)", year, err);
        goto done;
    }
    result = s_on_data(buf, (size_t)total) ? DL_INSTALLED : DL_SAME;
    buf = NULL;  // ownership passed to the callback
done:
    free(buf);
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    return result;
}

static lc_update_state_t update_years(int year_a, int year_b)
{
    bool installed = false, failed = false;
    int years[2] = { year_a, year_b };
    for (int i = 0; i < 2; i++) {
        if (years[i] <= 0 || (i == 1 && years[1] == years[0])) continue;
        download_t r = download_year(years[i]);
        installed |= r == DL_INSTALLED;
        failed |= r == DL_FAILED;
    }
    if (installed) return LC_UPD_UPDATED;
    return failed ? LC_UPD_FAILED : LC_UPD_LATEST;
}

static void do_sync(const cmd_t *cmd, bool with_time)
{
    if (!cmd->manual && (wifi_prepare() != ESP_OK || !has_ssid())) return;
    SET_STATUS(busy, true);
    if (cmd->manual) SET_STATUS(msg, LC_NET_MSG_SYNCING);
    SET_STATUS(update, LC_UPD_CHECKING);
    bool ok = false;
    if (wifi_prepare() == ESP_OK && wifi_connect()) {
        bool time_ok = !with_time || sntp_sync();
        lc_update_state_t update = update_years(cmd->year_a, cmd->year_b);
        SET_STATUS(update, update);
        ok = time_ok && update != LC_UPD_FAILED;
        lc_store_save_i64("checked", (int64_t)time(NULL));
    } else {
        SET_STATUS(update, LC_UPD_NO_WIFI);
    }
    wifi_idle();
    if (cmd->manual) SET_STATUS(msg, ok ? LC_NET_MSG_SYNC_OK : LC_NET_MSG_SYNC_FAILED);
    SET_STATUS(busy, s_provisioning);
}

static void provision_start(void)
{
    if (s_provisioning) return;
    SET_STATUS(prov, LC_PROV_STARTING);
    SET_STATUS(busy, true);
    s_provisioning = true;
    esp_err_t err = wifi_prepare();
    if (err == ESP_OK && !s_wifi_started) {
        s_want_connect = has_ssid() && !s_got_ip;
        err = esp_wifi_start();
        s_wifi_started = err == ESP_OK;
    }
    if (err == ESP_OK) err = host_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "BLUFI start failed: %s", esp_err_to_name(err));
        SET_STATUS(prov, LC_PROV_FAILED);
    }
}

static void provision_stop(void)
{
    if (!s_provisioning) return;
    host_stop();
    s_provisioning = false;
    if (s_wifi_started) esp_wifi_scan_stop();
    wifi_idle();
    SET_STATUS(prov, LC_PROV_OFF);
    SET_STATUS(busy, false);
}

static void forget(void)
{
    if (wifi_prepare() != ESP_OK) return;
    s_want_connect = false;
    s_reconnect_after_disconnect = false;
    if (s_wifi_started) esp_wifi_disconnect();
    wifi_config_t empty = { 0 };
    esp_wifi_set_config(WIFI_IF_STA, &empty);
    memset(&s_sta_config, 0, sizeof(s_sta_config));
    s_got_ip = false;
    publish_ssid();
    SET_STATUS(wifi, LC_WIFI_STATE_NOT_SET);
    SET_STATUS(msg, LC_NET_MSG_FORGOTTEN);
}

static void worker(void *arg)
{
    (void)arg;
    // Learn whether a network is saved without powering the radio.
    wifi_prepare();
    cmd_t cmd;
    for (;;) {
        if (xQueueReceive(s_queue, &cmd, portMAX_DELAY) != pdTRUE) continue;
        switch (cmd.type) {
        case CMD_SYNC: do_sync(&cmd, true); break;
        case CMD_UPDATE: do_sync(&cmd, false); break;
        case CMD_PROV_START: provision_start(); break;
        case CMD_PROV_STOP: provision_stop(); break;
        case CMD_FORGET: forget(); break;
        case CMD_PROV_ONLINE: {
            // New credentials work: sync the clock now while the phone shows success.
            time_t now = time(NULL);
            struct tm tm;
            localtime_r(&now, &tm);
            cmd_t sync = { CMD_SYNC, false, (int16_t)(tm.tm_year + 1900), (int16_t)(tm.tm_year + 1901) };
            if (tm.tm_year + 1900 < 2027) sync.year_a = 2027, sync.year_b = 2028;
            do_sync(&sync, true);
            break;
        }
        }
    }
}

// ---------------------------------------------------------------- public API

esp_err_t lc_net_init(lc_net_status_cb_t on_status, lc_net_data_cb_t on_data)
{
    s_on_status = on_status;
    s_on_data = on_data;
    s_events = xEventGroupCreate();
    s_queue = xQueueCreate(6, sizeof(cmd_t));
    if (!s_events || !s_queue) return ESP_ERR_NO_MEM;
    if (xTaskCreate(worker, "lc_net", 6144, NULL, 4, NULL) != pdPASS) return ESP_ERR_NO_MEM;
    return ESP_OK;
}

static void post(cmd_t cmd)
{
    if (s_queue && xQueueSend(s_queue, &cmd, 0) != pdTRUE) ESP_LOGW(TAG, "command dropped");
}

void lc_net_sync(bool manual, int year_a, int year_b)
{
    post((cmd_t){ CMD_SYNC, manual, (int16_t)year_a, (int16_t)year_b });
}

void lc_net_update(int year_a, int year_b)
{
    post((cmd_t){ CMD_UPDATE, true, (int16_t)year_a, (int16_t)year_b });
}

void lc_net_provision_start(void)
{
    post((cmd_t){ .type = CMD_PROV_START });
}

void lc_net_provision_stop(void)
{
    post((cmd_t){ .type = CMD_PROV_STOP });
}

void lc_net_forget(void)
{
    post((cmd_t){ .type = CMD_FORGET });
}
