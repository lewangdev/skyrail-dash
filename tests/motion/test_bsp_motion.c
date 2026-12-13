// Exercise the production driver against a fake QMI8658A on the shared bus.
#include "bsp_i2c.h"
#include "motion_link.h"
#include "tilt.h"
#include "bsp_motion.h"
#include "bsp_pins.h"
#include "freertos/task.h"
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static uint8_t burst[12] = {0,32, 0,224, 255,127, 255,255, 0,128, 64,0};
static uint32_t stamp;
static uint16_t attached;
static uint8_t ids[128];
static int bus_token;
static unsigned writes, reads, advances, elapsed_ms;
static bool fail_read, stuck_reset;

void vTaskDelay(TickType_t ticks) { elapsed_ms += ticks; }
esp_err_t bsp_i2c_init(void) { return ESP_OK; }
i2c_master_bus_handle_t bsp_i2c_bus(void) { return &bus_token; }

esp_err_t i2c_master_probe(i2c_master_bus_handle_t bus, uint16_t address, int timeout_ms)
{
    assert(bus == &bus_token && timeout_ms == 5);
    assert(address == 0x6a || address == 0x6b);
    return ids[address] ? ESP_OK : ESP_ERR_NOT_FOUND;
}

esp_err_t i2c_master_bus_add_device(i2c_master_bus_handle_t bus,
                                    const i2c_device_config_t *cfg,
                                    i2c_master_dev_handle_t *device)
{
    assert(bus == &bus_token && !attached && cfg->scl_speed_hz == 100000);
    assert(cfg->dev_addr_length == I2C_ADDR_BIT_LEN_7);
    assert(cfg->device_address < 128 && ids[cfg->device_address]);
    attached = cfg->device_address;
    *device = &attached;
    return ESP_OK;
}

esp_err_t i2c_master_bus_rm_device(i2c_master_dev_handle_t device)
{
    assert(device == &attached && attached);
    attached = 0;
    return ESP_OK;
}

esp_err_t i2c_master_transmit(i2c_master_dev_handle_t device, const uint8_t *data,
                              size_t length, int timeout_ms)
{
    // Reset, sensors off, auto-increment LE, ±4g 125Hz, accel only.
    static const uint8_t setup[][2] = {
        {0x60, 0xb0}, {8, 0}, {2, 0x40}, {3, 0x16}, {8, 1},
    };
    assert(device == &attached && ids[attached] == 0x05);
    assert(length == 2 && timeout_ms == 5);
    assert(memcmp(setup[writes % 5], data, length) == 0);
    ++writes;
    return ESP_OK;
}

esp_err_t i2c_master_transmit_receive(i2c_master_dev_handle_t device,
                                    const uint8_t *reg, size_t reg_len,
                                    uint8_t *out, size_t len, int timeout_ms)
{
    assert(device == &attached && attached && reg_len == 1 && timeout_ms == 5);
    ++reads;
    if (fail_read) return ESP_ERR_TIMEOUT;
    switch (*reg) {
    case 0x00:
        assert(len == 1);
        *out = ids[attached];
        break;
    case 0x4d:
        assert(len == 1);
        *out = stuck_reset ? 0 : 0x80;
        break;
    case 0x30:
        assert(len == 3);
        for (unsigned i = 0; i < len; ++i) out[i] = (uint8_t)(stamp >> (8 * i));
        if (advances) { ++stamp; --advances; }
        break;
    case 0x35:
        assert(len == 6); // A stuck gyro must never block steering.
        memcpy(out, burst, len);
        break;
    default:
        assert(0 && "Unexpected register");
    }
    return ESP_OK;
}

static void test_probe(void)
{
    int16_t a[3], g[3];
    assert(bsp_motion_read(a, g) == ESP_ERR_INVALID_STATE);
    assert(bsp_motion_init() == ESP_ERR_NOT_FOUND && !attached);
    ids[0x6a] = 0x12; // Another chip acknowledges. No writes allowed.
    assert(bsp_motion_init() == ESP_ERR_NOT_FOUND && !attached && !writes);
    ids[0x6b] = 0x05;
    elapsed_ms = 0;
    assert(bsp_motion_init() == ESP_OK && attached == 0x6b && writes == 5);
    assert(elapsed_ms >= 80);
    assert(bsp_motion_read(NULL, g) == ESP_ERR_INVALID_ARG);
    assert(bsp_motion_read(a, NULL) == ESP_ERR_INVALID_ARG);
}

static void test_frames(void)
{
    int16_t a[3], g[3];
    assert(bsp_motion_read(a, g) == ESP_OK);
    assert(a[0] == 8192 && a[1] == -8192 && a[2] == INT16_MAX);
    assert(g[0] == 0 && g[1] == 0 && g[2] == 0);
    a[0] = g[0] = 11;
    assert(bsp_motion_read(a, g) == ESP_ERR_NOT_FINISHED); // Duplicate timestamp.
    assert(a[0] == 11 && g[0] == 11);
    ++stamp;
    advances = 6; // All attempts straddle a conversion.
    reads = 0;
    assert(bsp_motion_read(a, g) == ESP_ERR_NOT_FINISHED && reads == 9);
    assert(a[0] == 11 && g[0] == 11);
    advances = 1; // Retry succeeds.
    assert(bsp_motion_read(a, g) == ESP_OK);
    burst[6] = burst[10] = 0;
    burst[7] = burst[11] = 128;
    ++stamp;
    assert(bsp_motion_read(a, g) == ESP_OK && !g[0] && !g[1] && !g[2]);
    assert(a[0] == 8192 && a[1] == -8192);
    for (int i = 0; i < 3; ++i) {
        memset(burst, i == 0 ? 0xff : 0, 6);
        if (i == 2) burst[1] = burst[3] = burst[5] = 0x80;
        ++stamp;
        assert(bsp_motion_read(a, g) == ESP_ERR_NOT_FINISHED && a[0] == 8192);
    }
    burst[1] = 32;
    burst[3] = burst[5] = 0;
    bsp_motion_stats_t s = bsp_motion_stats();
    assert(s.stale == 1 && s.torn == 1 && s.crossed == 4 && s.invalid == 3);
    assert(s.fresh == 3 && !s.io);
    stamp = 0xffffff;
    assert(bsp_motion_read(a, g) == ESP_OK);
    stamp = 0;
    assert(bsp_motion_read(a, g) == ESP_OK);
}

static void test_recovery(void)
{
    int16_t a[3], g[3];
    fail_read = true;
    assert(bsp_motion_read(a, g) == ESP_ERR_TIMEOUT);
    assert(bsp_motion_stats().io == 1);
    fail_read = false;
    ids[0x6a] = 0x05;
    assert(bsp_motion_init() == ESP_OK && attached == 0x6a && writes == 10);
    assert(bsp_motion_read(a, g) == ESP_OK); // Reset clears the previous stamp.
    stuck_reset = true;
    reads = 0;
    assert(bsp_motion_init() == ESP_ERR_TIMEOUT && !attached && reads == 51);
    assert(bsp_motion_read(a, g) == ESP_ERR_INVALID_STATE);
}

// Reproduce 24 seconds of valid gravity and a gyro stuck at startup.
// During the last half-second freeze the sensor clock to verify safe dropout.
static void test_gravity_stream(void)
{
    tilt_t tilt={0};
    motion_link_t link;
    motion_begin(&link,0);
    int success=0, detected=0, expected=0, mismatches=0;
    for (int n=0;n<1600;++n) {
        int sign=(n/100)%4;
        sign=sign==1 ? 1:sign==3 ? -1:0;
        int16_t gravity[]={0,-2600*sign,sign ? -7760:-8192,INT16_MIN,INT16_MIN,INT16_MIN};
        memcpy(burst,gravity,sizeof(gravity));
        ++stamp;
        int16_t a[3],w[3];
        bool fresh=bsp_motion_read(a,w)==ESP_OK;
        if (motion_expired(&link,n*15,fresh,fresh && motion_gravity(a))) {
            ++detected;
            motion_begin(&link,n*15);
        }
        if (fresh) {++success; tilt_sample(&tilt,n*15,a,w);}
        if (n%100==85) {
            if (!tilt_ready(&tilt) || tilt.lane!=sign) ++mismatches;
            ++expected;
        }
    }
    assert(success==1600 && expected==16 && !mismatches && !detected);
    bool lost=false;
    for (int n=1600;n<1635;++n) {
        int16_t a[3],w[3];
        bool fresh=bsp_motion_read(a,w)==ESP_OK;
        assert(!fresh);
        if (motion_expired(&link,n*15,fresh,false)) lost=true;
    }
    assert(lost && !link.online);
    puts("Stuck gyro, 1600 accelerometer frames, 16 steering checks and stale clock: PASS");
}

int main(void)
{
    test_probe();
    test_frames();
    test_gravity_stream();
    test_recovery();
    puts("QMI8658A shared I2C mock: PASS");
    return 0;
}
