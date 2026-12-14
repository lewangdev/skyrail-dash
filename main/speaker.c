#include <stdbool.h>
#include <stdatomic.h>
#include "speaker.h"
#include "cues.h"
#include "bsp_audio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "skyrail";
static QueueHandle_t pending;
static atomic_bool online;
static atomic_uint requested_volume = 70;

static void post(unsigned events) {
    if (!atomic_load(&online)) return;
    // A stop must supersede even a full queue of older effects.
    if (events & CUE_STOP) xQueueReset(pending);
    (void)xQueueSend(pending, &events, 0);
}

void speaker_post(unsigned events) {
    if (events && ((events & CUE_STOP) || atomic_load(&requested_volume))) post(events);
}

void speaker_preview(void) { speaker_post(1u << SFX_TICK); }
void speaker_silence(void) { post(CUE_STOP); }

void speaker_set_volume(unsigned percent) {
    if (percent > 100) percent = 100;
    if (atomic_exchange(&requested_volume, percent) != percent)
        post(percent ? 0 : CUE_STOP); // A zero event only wakes an idle worker.
}

static void speaker_worker(void *arg) {
    (void)arg;
    sfx_mixer_t mixer;
    sfx_init(&mixer);
    int16_t pcm[BSP_AUDIO_FRAMES];
    esp_err_t err = bsp_audio_init();
    unsigned applied = atomic_load(&requested_volume);
    if (err == ESP_OK) {
        bsp_audio_set_volume(applied);
        err = bsp_audio_set_format(SFX_RATE, 16, 1);
    }
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Speaker ready, %d Hz", SFX_RATE);
        atomic_store(&online, true);
        bool first = true;
        while (err == ESP_OK) {
            // A change during codec startup has no wakeup, so check before blocking.
            bool busy = sfx_active(&mixer) || atomic_load(&requested_volume) != applied;
            unsigned events = 0;
            (void)xQueueReceive(pending, &events, busy ? 0 : portMAX_DELAY);
            unsigned volume = atomic_load(&requested_volume);
            if (volume != applied) {
                bsp_audio_set_volume(volume);
                applied = volume;
            }
            if (!volume) {
                sfx_init(&mixer);
                continue;
            }
            bool fading = (events & CUE_STOP) != 0;
            if (events && !fading) cues_play(&mixer, events);
            if (!sfx_active(&mixer)) continue;
            sfx_render(&mixer, pcm, BSP_AUDIO_FRAMES);
            if (fading) {
                for (int i = 0; i < BSP_AUDIO_FRAMES; ++i)
                    pcm[i] = pcm[i] * (BSP_AUDIO_FRAMES - 1 - i) / BSP_AUDIO_FRAMES;
                sfx_init(&mixer);
            }
            err = bsp_audio_write(pcm, sizeof(pcm));
            if (first && err == ESP_OK) {
                first = false;
                ESP_LOGI(TAG, "First PCM block sent");
            }
        }
    }
    atomic_store(&online, false);
    ESP_LOGW(TAG, "Speaker off (%s)", esp_err_to_name(err));
    (void)bsp_audio_sleep();
    vTaskDelete(NULL);
}

void speaker_start(void) {
    if (pending) return;
    pending = xQueueCreate(8, sizeof(unsigned));
    if (pending && xTaskCreate(speaker_worker, "speaker", 5120, NULL,
                               tskIDLE_PRIORITY + 3, NULL) == pdPASS) return;
    if (pending) vQueueDelete(pending);
    pending = NULL;
    ESP_LOGW(TAG, "No memory for speaker");
}
