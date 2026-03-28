#include "driver/i2s_std.h"
#include "esp_err.h"
#include "esp_log.h"
#include <stdbool.h>

#define AUDIO_I2S_BCK_PIN 42
#define AUDIO_I2S_WS_PIN 2
#define AUDIO_I2S_DOUT_PIN 41
#define STREAM_SAMPLE_RATE 22050

static const char *TAG = "NS4168";
static i2s_chan_handle_t s_tx_handle = NULL;

esp_err_t ns4168_i2s_init(void)
{
    if (s_tx_handle) {
        return ESP_OK;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(STREAM_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
            I2S_DATA_BIT_WIDTH_16BIT,
            I2S_SLOT_MODE_STEREO
        ),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = AUDIO_I2S_BCK_PIN,
            .ws = AUDIO_I2S_WS_PIN,
            .dout = AUDIO_I2S_DOUT_PIN,
            .din = I2S_GPIO_UNUSED,
        },
    };

    /* Keep slot width explicit to avoid 16-bit/slot mismatch on some trees */
    std_cfg.slot_cfg.slot_bit_width = I2S_SLOT_BIT_WIDTH_16BIT;

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;
    chan_cfg.dma_desc_num = 8;
    chan_cfg.dma_frame_num = 480;

    esp_err_t err = i2s_new_channel(&chan_cfg, &s_tx_handle, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2s_new_channel failed: %s", esp_err_to_name(err));
        s_tx_handle = NULL;
        return err;
    }

    err = i2s_channel_init_std_mode(s_tx_handle, &std_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "i2s_channel_init_std_mode failed: %s", esp_err_to_name(err));
        i2s_del_channel(s_tx_handle);
        s_tx_handle = NULL;
        return err;
    }

    return ESP_OK;
}
