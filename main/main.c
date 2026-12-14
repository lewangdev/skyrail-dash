// Skyrail Dash. The main task owns the simulation, scene and LCD.
#include <stdatomic.h>
#include "bsp_battery.h"
#include "bsp_button.h"
#include "bsp_display.h"
#include "bsp_pins.h"
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_memory_utils.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "settings_runtime.h"
#include "settings_view.h"
#include "key_guard.h"
#include "paint.h"
#include "speaker.h"
#include "cues.h"
#include "tilt.h"
#include "motion_link.h"
#include "nvs.h"
#include "bsp_motion.h"

static const char *TAG = "skyrail";
enum { STRIP_ROWS = 16, FRAME_MS = 25 };
_Static_assert(SCENE_W == BSP_LCD_W && SCENE_H == BSP_LCD_H, "art must fit the LCD");
_Static_assert(SCENE_H % STRIP_ROWS == 0, "send complete strips");

// C3's .bss is internal DRAM. Use word alignment here to avoid storing
// 15 KiB of initial zeroes in the flash image's .dram0.data segment.
static WORD_ALIGNED_ATTR uint16_t s_pixels[2][SCENE_W * STRIP_ROWS];
_Static_assert(sizeof(s_pixels[0]) % 4 == 0, "both DMA buffers must be aligned");
static scene_t s_scenes[2];
static settings_runtime_t prefs;
static StaticSemaphore_t s_dma_storage;
static SemaphoreHandle_t s_dma_done;

static bool IRAM_ATTR color_done(esp_lcd_panel_io_handle_t io,
                                 esp_lcd_panel_io_event_data_t *event, void *ctx) {
    (void)io;
    (void)event;
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR((SemaphoreHandle_t)ctx, &wake);
    // IDF 5.5.3's SPI backend ignores the callback result. Yield here so
    // the next strip can start immediately, even between scheduler ticks.
    if (wake) portYIELD_FROM_ISR();
    return wake == pdTRUE;
}

static esp_err_t display_init(void) {
    if (!esp_ptr_dma_capable(s_pixels[0]) || !esp_ptr_dma_capable(s_pixels[1])) {
        return ESP_ERR_INVALID_STATE;
    }
    esp_err_t err = bsp_display_init();
    if (err != ESP_OK) return err;
    s_dma_done = xSemaphoreCreateBinaryStatic(&s_dma_storage);
    if (!s_dma_done) return ESP_ERR_NO_MEM;
    const esp_lcd_panel_io_callbacks_t cb = { .on_color_trans_done = color_done };
    return esp_lcd_panel_io_register_event_callbacks(bsp_display_io(), &cb, s_dma_done);
}

static esp_err_t wait_dma(void) {
    return xSemaphoreTake(s_dma_done, pdMS_TO_TICKS(100)) ? ESP_OK : ESP_ERR_TIMEOUT;
}

// Keep one transfer in flight. Swap buffers on submissions, not row indices,
// as any number of unchanged strips can be skipped between two writes.
static esp_err_t present(const scene_t *previous, const scene_t *current) {
    esp_lcd_panel_handle_t panel = bsp_display_panel();
    int slot = 0;
    bool pending = false;
    for (int y = 0; y < SCENE_H; y += STRIP_ROWS) {
        region_t rect;
        if (prefs.ui.open) {
            prefs_strip(&prefs, s_pixels[slot], y, STRIP_ROWS);
            rect = (region_t){0, y, SCENE_W, y + STRIP_ROWS};
        } else if (prefs.hint && y + STRIP_ROWS > SETTINGS_HINT_Y && y < SETTINGS_HINT_Y + 23) {
            scene_draw(current, s_pixels[slot], y, STRIP_ROWS);
            settings_hint(s_pixels[slot], y, STRIP_ROWS);
            rect = (region_t){0, y, SCENE_W, y + STRIP_ROWS};
        } else if (!scene_update(previous, current, s_pixels[slot], y, STRIP_ROWS, &rect)) {
            continue;
        }
        if (pending && wait_dma() != ESP_OK) return ESP_ERR_TIMEOUT;
        esp_err_t err = esp_lcd_panel_draw_bitmap(panel, rect.x0, rect.y0, rect.x1, rect.y1,
                                                  s_pixels[slot]);
        if (err != ESP_OK) return err;
        pending = true;
        slot ^= 1;
    }
    return pending ? wait_dma() : ESP_OK;
}

typedef struct {
    enum { BATTERY, BUTTON, MOTION, SENSOR } kind;
    int value;
    unsigned grip;
    settings_input_t input;
} event_t;

typedef struct {
    unsigned rate_tenths, overruns;
} frame_stats_t;

static QueueHandle_t s_events, s_stats;
static atomic_bool s_input_ready;
// Each start and resume owns a distinct calibration. A queued result from an
// earlier grip cannot release the new countdown.
static atomic_uint s_grip;
static key_guard_t s_key_guard;

static void on_key(bsp_btn_t btn, bsp_btn_ev_t ev, void *user) {
    (void)user;
    // Process release even if it arrives just before startup finishes.
    if (key_guard_consume(&s_key_guard, ev == BSP_BTN_RELEASE, esp_timer_get_time())) return;
    if (!s_input_ready) return;
    event_t event = { .kind = BUTTON };
    if (!prefs_decode(btn, ev, &event.input)) return;
    (void)xQueueSend(s_events, &event, 0);
}

static uint32_t millis(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}

// Own both I2C devices on one worker. Bus retries cannot block the LCD.
static void monitor_task(void *arg) {
    (void)arg;
    esp_err_t err = bsp_battery_init();
    bool gauge = err == ESP_OK || err == ESP_ERR_TIMEOUT;
    if (!gauge) ESP_LOGW(TAG, "Battery unavailable: %s", esp_err_to_name(err));
    int last = -1;
    tilt_t tilt = {0};
    int last_lane=2;
    unsigned grip=0, retries=0, usable=0;
    bool reported=false;
    bool imu=bsp_motion_init()==ESP_OK;
    speaker_start();
    uint32_t probe=millis(), battery_time=probe-15000, report=probe;
    uint32_t retry_ms=imu?2000:30000;
    motion_link_t link;
    motion_begin(&link,probe);
    if (!imu) ESP_LOGI(TAG,"Motion: key controls");
    while (s_input_ready) {
        uint32_t now=millis();
        if (!imu && now-probe>=retry_ms) {
            imu=bsp_motion_init()==ESP_OK;
            probe=now=millis();
            motion_begin(&link,now);
            tilt_reset(&tilt);
            last_lane=2;
            retry_ms=30000;
        }
        if (imu) {
            unsigned request=atomic_load(&s_grip);
            if (grip!=request) {
                grip=request;
                tilt_reset(&tilt);
                last_lane=2;
            }
            int16_t a[3], w[3];
            bool fresh=bsp_motion_read(a,w)==ESP_OK;
            bool plausible=fresh && motion_gravity(a);
            now=millis();
            if (plausible) ++usable;
            if (motion_expired(&link,now,fresh,plausible)) {
                imu=false;
                probe=now;
                retry_ms=(++retries<=2) ? 2000 : 15000;
                ESP_LOGW(TAG,"Motion lost, retry %u",retries);
            } else if (fresh && link.online) {
                int lane=tilt_sample(&tilt,now,a,w);
                if (tilt_ready(&tilt) && lane!=last_lane && reported) {
                    const event_t e={.kind=MOTION,.value=lane,.grip=grip};
                    if (xQueueSend(s_events,&e,0)==pdTRUE) last_lane=lane;
                }
            }
        }
        if (link.online!=reported) {
            const event_t e={.kind=SENSOR,.value=link.online};
            if (xQueueSend(s_events,&e,0)==pdTRUE) {
                reported=link.online;
                if (reported) ESP_LOGI(TAG,"Motion: QMI8658A gravity ready");
            }
        }
        if (now-report>=5000) {
            bsp_motion_stats_t d=bsp_motion_stats();
            ESP_LOGI(TAG,"IMU live=%d fresh=%u gravity=%u stale=%u crossed=%u torn=%u invalid=%u io=%u retries=%u",
                    (int)link.online,d.fresh,usable,d.stale,d.crossed,d.torn,d.invalid,d.io,retries);
            report=now;
        }
        if (gauge && now - battery_time >= 15000) {
            battery_time = now;
            int soc = bsp_battery_soc();
            if (soc != last) {
                const event_t event = { .kind = BATTERY, .value = soc };
                if (xQueueSend(s_events, &event, 0) == pdTRUE) last = soc;
            }
        }
        frame_stats_t stats;
        if (xQueueReceive(s_stats, &stats, pdMS_TO_TICKS(imu ? 12 : 250)) == pdTRUE) {
            ESP_LOGI(TAG, "%u.%u fps, %u late, min heap %u B, largest block %u B",
                     stats.rate_tenths / 10, stats.rate_tenths % 10, stats.overruns,
                     (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                     (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
        }
    }
    vTaskDelete(NULL);
}

static void inputs_start(void) {
    // Ignore a button held through power-on until its first release.
    key_guard_arm(&s_key_guard, esp_timer_get_time(), 10000000);
    esp_err_t err = bsp_button_init(on_key, NULL);
    if (err == ESP_OK) {
        key_guard_sync_released(&s_key_guard, bsp_button_read_mv() >= BSP_BTN_MV_RELEASED_MIN);
    } else {
        prefs.buttons = false;  // Do not enter a state the player cannot wake.
        ESP_LOGW(TAG, "Buttons unavailable: %s", esp_err_to_name(err));
    }
    s_input_ready = true;
    s_stats = xQueueCreate(1, sizeof(frame_stats_t));
    // Let I2C finish its short time-stamped reads between display transfers.
    // The worker blocks while the controller is busy and between polls.
    if (s_stats && xTaskCreate(monitor_task, "monitor", 4096, NULL,
                               tskIDLE_PRIORITY + 3, NULL) != pdPASS) {
        vQueueDelete(s_stats);
        s_stats = NULL;
    }
    if (!s_stats) ESP_LOGW(TAG, "No memory for sensor worker");
}

// Only store a personal record after a run. Never erase another app's NVS
// to recover from a failed load or commit.
static nvs_handle_t records;
static uint32_t read_record(void) {
    uint32_t best=0;
    if (nvs_open("skyrail",NVS_READWRITE,&records)==ESP_OK) {
        if (nvs_get_u32(records,"best_m",&best)!=ESP_OK) best=0;
    } else {
        ESP_LOGW(TAG,"Best distance is session-only");
    }
    return best;
}

static bool in_menu(const game_t *world) {
    return world->phase == TITLE || world->phase == PAUSED ||
           world->phase == RESULTS;
}

static void process_button(game_t *world, settings_input_t in) {
    settings_result_t result = prefs_button(&prefs, in, in_menu(world), millis());
    if (result == UI_SAVE) world->muted = prefs.ui.value.volume == 0;
    bool was_muted = world->muted;
    phase_t old_phase = world->phase;
    if (in.key == BTN_UP && result == GAME_PRESS) game_press(world, UP_PRESSED);
    else if (in.key == BTN_UP && result == GAME_HOLD) game_press(world, UP_HELD);
    else if (in.key == BTN_UP && result == GAME_RELEASE) game_press(world, UP_RELEASED);
    else if (in.key == BTN_DOWN && result == GAME_PRESS) game_press(world, KEY_DOWN);
    else if (in.key == BTN_OK && result == GAME_PRESS) game_press(world, KEY_OK);
    else if (in.key == BTN_OK && result == GAME_HOLD) game_press(world, HOLD_OK);
    else return;
    if (world->muted != was_muted) prefs_mute(&prefs, world->muted);
    if (world->phase == READY && old_phase != READY) {
        if (world->motion) atomic_fetch_add(&s_grip, 1);
        ESP_LOGI(TAG, "Ready: %s", world->motion ? "tilt" : "keys");
    }
    if (world->phase == PAUSED && old_phase != PAUSED) ESP_LOGI(TAG, "Paused");
}

static esp_err_t animate(void) {
    prefs_init(&prefs, "skyrail_ui", millis());
    game_t world;
    cues_t cues={0};
    uint32_t best=read_record();
    game_init(&world, millis() ^ 0xdad145c3u, best);
    world.muted = prefs.ui.value.volume == 0;
    int battery = -1;
    scene_t *previous = NULL;
    scene_t *current = &s_scenes[0];
    TickType_t tick = xTaskGetTickCount();
    uint32_t last = millis(), window = last;
    unsigned frames = 0, overruns = 0;
    for (;;) {
        bool visible = prefs_frame(&prefs, in_menu(&world), millis(), battery);
        if (visible) {
            if (!prefs.ui.open) {
                speaker_post(cues_update(&cues, &world));
                scene_prepare(current, &world, battery);
            }
            esp_err_t err = present(prefs.refresh ? NULL : previous, current);
            if (err != ESP_OK) return err;
            prefs_presented(&prefs);
            if (!s_input_ready) {
                inputs_start();
                tick = xTaskGetTickCount();
                window = last = millis();
            }
            if (!prefs.ui.open) {
                previous = current;
                current = current == &s_scenes[0] ? &s_scenes[1] : &s_scenes[0];
            }
        }

        event_t event;
        bool queued = false;
        if (prefs.ui.asleep || prefs.ui.open) {
            // Block until a key, a status update or the next idle deadline.
            uint32_t wait = prefs_wait_ms(&prefs, millis());
            TickType_t ticks = wait == UINT32_MAX ? portMAX_DELAY : pdMS_TO_TICKS(wait);
            queued = xQueueReceive(s_events, &event, ticks) == pdTRUE;
            tick = xTaskGetTickCount();
            window = last = millis();
            frames = overruns = 0;
        } else {
            if (!xTaskDelayUntil(&tick, pdMS_TO_TICKS(FRAME_MS))) {
                ++overruns;
                vTaskDelay(1);
                tick = xTaskGetTickCount();
            }
            uint32_t now = millis();
            phase_t before=world.phase;
            game_advance(&world,now-last);
            if (world.phase==RESULTS && before!=RESULTS && records && world.personal_best) {
                if (nvs_set_u32(records,"best_m",world.best)!=ESP_OK || nvs_commit(records)!=ESP_OK)
                    ESP_LOGW(TAG,"Record not saved");
            }
            last = now;
            if (world.phase==RACING) ++frames;
            else { frames=overruns=0; window=now; }
            if (now - window >= 10000) {
                frame_stats_t stats = { frames * 10000u / (now - window), overruns };
                if (s_stats) (void)xQueueOverwrite(s_stats, &stats);
                window = now;
                frames = overruns = 0;
            }
        }
        while (queued || xQueueReceive(s_events, &event, 0) == pdTRUE) {
            queued = false;
            if (event.kind == BATTERY) battery = event.value;
            else if (event.kind == BUTTON) process_button(&world, event.input);
            else if (event.kind == SENSOR) game_sensor(&world, event.value != 0);
            else if (!prefs.ui.asleep && !prefs.ui.open) {
                if (event.grip != atomic_load(&s_grip) || !world.motion) continue;
                if (world.phase == READY && !world.calibrated) {
                    game_calibrated(&world);
                    ESP_LOGI(TAG, "Grip calibrated");
                }
                game_steer(&world, event.value);
                if (world.phase == RACING) ESP_LOGI(TAG, "Tilt lane %d", event.value);
            }
        }
    }
}

void app_main(void) {
    s_events = xQueueCreate(16, sizeof(event_t));
    if (!s_events) {
        ESP_LOGE(TAG, "No memory for input queue");
        return;
    }
    vTaskPrioritySet(NULL, tskIDLE_PRIORITY + 2);
    esp_err_t err = display_init();
    if (err == ESP_OK) err = animate();
    // On a transfer failure, never reuse a potentially DMA-owned buffer.
    // Both buffers and the ISR semaphore remain valid for a late completion.
    s_input_ready = false;
    ESP_LOGE(TAG, "LCD stopped: %s", esp_err_to_name(err));
}
