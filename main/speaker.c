#include <stdatomic.h>
#include "speaker.h"
#include "cues.h"
#include "bsp_audio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG="skyrail";
static QueueHandle_t pending;
static atomic_bool online;

void speaker_post(unsigned events) {
    if (events && atomic_load(&online)) (void)xQueueSend(pending,&events,0);
}

static void speaker_worker(void *arg) {
    (void)arg;
    sfx_mixer_t mixer;
    sfx_init(&mixer);
    int16_t pcm[BSP_AUDIO_FRAMES];
    esp_err_t err=bsp_audio_init();
    if (err==ESP_OK) {
        bsp_audio_set_volume(70);
        err=bsp_audio_set_format(SFX_RATE,16,1);
    }
    if (err==ESP_OK) {
        ESP_LOGI(TAG,"Speaker ready, %d Hz",SFX_RATE);
        atomic_store(&online,true);
        bool first=true;
        while (err==ESP_OK) {
            unsigned events;
            TickType_t wait=sfx_active(&mixer) ? 0 : portMAX_DELAY;
            bool fading=false;
            if (xQueueReceive(pending,&events,wait)==pdTRUE) {
                if (events & CUE_STOP) fading=true;
                else cues_play(&mixer,events);
            }
            // End each cue on a full DMA block. The driver clears sent
            // descriptors automatically, so no idle loop or silent stream.
            sfx_render(&mixer,pcm,BSP_AUDIO_FRAMES);
            if (fading) {
                for (int n=0;n<BSP_AUDIO_FRAMES;++n)
                    pcm[n]=(int)pcm[n]*(BSP_AUDIO_FRAMES-1-n)/BSP_AUDIO_FRAMES;
                sfx_init(&mixer);
            }
            err=bsp_audio_write(pcm,sizeof(pcm));
            if (first && err==ESP_OK) {
                first=false;
                ESP_LOGI(TAG,"First PCM block sent");
            }
        }
    }
    atomic_store(&online,false);
    ESP_LOGW(TAG,"Speaker off: %s",esp_err_to_name(err));
    (void)bsp_audio_sleep();
    vTaskDelete(NULL);
}

void speaker_start(void) {
    pending=xQueueCreate(8,sizeof(unsigned));
    if (pending && xTaskCreate(speaker_worker,"speaker",5120,NULL,
                               tskIDLE_PRIORITY+3,NULL)==pdPASS) return;
    if (pending) vQueueDelete(pending);
    ESP_LOGW(TAG,"No memory for speaker");
}
