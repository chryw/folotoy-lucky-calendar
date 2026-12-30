#include "lc_audio.h"

#include "bsp_audio.h"
#include "lc_mic_trigger.h"

#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "lc_audio";

#define CHUNK 240             // 15 ms, one I2S DMA descriptor
#define IDLE_SLEEP_MS 3000    // keep the codec awake briefly for quick follow-ups
enum { REQ_LISTEN = LC_SFX_COUNT, REQ_STOP, REQ_SHUTDOWN };

typedef struct {
    uint8_t kind;
    uint32_t token;
} request_t;

static QueueHandle_t s_req;
static SemaphoreHandle_t s_done;
static volatile uint8_t s_volume;
static bool s_ok;
static void (*s_heard)(uint32_t token, bool triggered);

static bool wake_codec(bool *awake)
{
    if (*awake) return true;
    if (bsp_audio_wake() != ESP_OK || bsp_audio_set_format(LC_SFX_RATE, 16, 1) != ESP_OK) {
        ESP_LOGW(TAG, "codec unavailable");
        bsp_audio_sleep();
        return false;
    }
    *awake = true;
    return true;
}

static void sleep_codec(bool *awake)
{
    if (!*awake) return;
    bsp_audio_sleep();
    *awake = false;
}

// Plays one effect; returns a request that interrupted it, or 0.
static request_t play(lc_sfx_id_t id)
{
    static int16_t buf[CHUNK];
    static lc_sfx_t sfx;
    lc_sfx_start(&sfx, id, esp_random());
    int n;
    while ((n = lc_sfx_fill(&sfx, buf, CHUNK)) > 0) {
        request_t next;
        if (xQueueReceive(s_req, &next, 0) == pdTRUE) return next;
        for (int i = n; i < CHUNK; i++) buf[i] = 0;
        if (bsp_audio_write(buf, sizeof(buf)) != ESP_OK) return (request_t){0};
    }
    // Flush the DMA ring with silence so the tail never repeats.
    for (int i = 0; i < CHUNK; i++) buf[i] = 0;
    for (int i = 0; i < 6; i++) {
        request_t next;
        if (xQueueReceive(s_req, &next, 0) == pdTRUE) return next;
        if (bsp_audio_write(buf, sizeof(buf)) != ESP_OK) break;
    }
    return (request_t){0};
}

static request_t listen(uint32_t token)
{
    int16_t pcm[LC_MIC_FRAME_SAMPLES];
    lc_mic_trigger_t trigger = {0};
    int64_t settle = esp_timer_get_time() + 300000;
    int64_t deadline = settle + 5000000;
    bool heard = false;
    while (esp_timer_get_time() < deadline) {
        request_t next;
        if (xQueueReceive(s_req, &next, 0) == pdTRUE) return next;
        if (bsp_audio_read(pcm, sizeof(pcm)) != ESP_OK) {
            ESP_LOGW(TAG, "microphone read failed");
            break;
        }
        // Drain old DMA samples and let any prior effect or key click decay.
        if (esp_timer_get_time() >= settle && lc_mic_trigger_feed(&trigger, pcm)) {
            heard = true;
            break;
        }
    }
    ESP_LOGI(TAG, "lantern input: %s", heard ? "sound detected" : "listening ended");
    s_heard(token, heard);
    return (request_t){0};
}

static void audio_task(void *arg)
{
    (void)arg;
    bool awake = false;
    request_t req = {0};
    uint8_t applied = 0;
    for (;;) {
        if (!req.kind && xQueueReceive(s_req, &req, awake ? pdMS_TO_TICKS(IDLE_SLEEP_MS) : portMAX_DELAY) != pdTRUE) {
            sleep_codec(&awake);
            continue;
        }
        if (req.kind == REQ_SHUTDOWN) {
            sleep_codec(&awake);
            xSemaphoreGive(s_done);
            for (;;) vTaskDelay(portMAX_DELAY);
        }
        if (req.kind == REQ_LISTEN) {
            if (wake_codec(&awake)) {
                bsp_audio_set_volume(0);
                applied = 0;
                ESP_LOGI(TAG, "lantern input: listening");
                req = listen(req.token);
                sleep_codec(&awake);
            } else {
                s_heard(req.token, false);
                req.kind = 0;
            }
            continue;
        }
        uint8_t id = req.kind;
        req.kind = 0;
        if (id == REQ_STOP) continue;
        uint8_t volume = s_volume;
        if (!volume || !wake_codec(&awake)) continue;
        if (volume != applied) {
            bsp_audio_set_volume(volume);
            applied = volume;
        }
        req = play((lc_sfx_id_t)id);
    }
}

void lc_audio_init(bool codec_ok, void (*heard)(uint32_t token, bool triggered))
{
    s_ok = codec_ok;
    if (!s_ok) return;
    s_heard = heard;
    s_req = xQueueCreate(2, sizeof(request_t));
    s_done = xSemaphoreCreateBinary();
    // Above the app task (5) so redraws do not starve the I2S feed.
    if (!s_req || !s_done || xTaskCreate(audio_task, "lc_audio", 3072, NULL, 6, NULL) != pdPASS) {
        ESP_LOGE(TAG, "sound effects unavailable");
        s_ok = false;
    }
}

void lc_audio_set_volume(uint8_t percent)
{
    // The worker applies it before the next effect, so only it touches the codec.
    s_volume = percent;
}

void lc_audio_play(lc_sfx_id_t id)
{
    if (!s_ok || !s_volume || id <= LC_SFX_NONE || id >= LC_SFX_COUNT) return;
    request_t req = { .kind = (uint8_t)id };
    if (xQueueSend(s_req, &req, 0) != pdTRUE) {
        // Keep only the newest request when the worker is busy.
        request_t dropped;
        xQueueReceive(s_req, &dropped, 0);
        xQueueSend(s_req, &req, 0);
    }
}

static bool replace_request(request_t req)
{
    if (!s_ok) return false;
    xQueueReset(s_req);
    return xQueueSend(s_req, &req, 0) == pdTRUE;
}

bool lc_audio_listen(uint32_t token)
{
    return replace_request((request_t){ .kind = REQ_LISTEN, .token = token });
}

void lc_audio_stop_listening(void)
{
    replace_request((request_t){ .kind = REQ_STOP });
}

bool lc_audio_shutdown(void)
{
    if (!s_ok) return true;
    bool sent = replace_request((request_t){ .kind = REQ_SHUTDOWN });
    s_ok = false;
    return sent && xSemaphoreTake(s_done, pdMS_TO_TICKS(2000)) == pdTRUE;
}
