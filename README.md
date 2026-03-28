# NS4168 + ESP32-S3 + ESP-IDF 5 Audio Distortion Fix

Reference fix for **JC3248W535C + NS4168** when I2S speech audio sounds metallic, buzzy, clipped, or phasey under ESP-IDF 5.x.

## Problem

On the JC3248W535C (ESP32-S3), NS4168 speaker output was heavily distorted when playing 16-bit PCM speech (Piper/TTS), despite valid PCM data.

Observed symptoms:
- Metallic buzz over intelligible speech
- Vibration/clipping character
- Worse behavior when mono slot mode was used

## Hardware

- Board: `JC3248W535C`
- Amp: `NS4168`
- Speaker output: JST 1.25
- I2S TX pins:
  - `BCLK = GPIO42`
  - `WS/LRCK = GPIO2`
  - `DOUT = GPIO41`

## What Was Tried (and Failed)

Several configurations produced unstable or distorted speech:

1. `I2S_STD_MSB_SLOT_DEFAULT_CONFIG(..., I2S_SLOT_MODE_MONO)`
- Speech remained harsh/metallic.

2. `I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(..., I2S_SLOT_MODE_MONO)`
- Better than MSB mono, but still buzzy and unnatural on ESP32-S3 + IDF 5.

3. Multiple mono slot overrides (`slot_mask`, forced mono writes, direct mono output)
- Inconsistent behavior; often residual buzz and/or word-edge artifacts.

## Root Causes Found

1. **NS4168 CTRL pin floating**
- If CTRL is left floating, behavior can become unstable/noisy. It must be hard-strapped per hardware design.

2. **ESP-IDF 5 mono zero-interleaving behavior on ESP32-S3**
- In mono mode on this path, samples can effectively behave like `[valid, 0, valid, 0, ...]`, producing metallic buzz while speech remains partly intelligible.
- Practical fix: avoid mono output mode and use stereo slot mode with duplicated samples.

3. **Slot width mismatch risk**
- If slot width is not effectively 16-bit while feeding 16-bit PCM, output can sound corrupted.

## Working Fix (from `audio.c`)

### 1) I2S TX channel init (ESP-IDF 5 new API)

```c
#define AUDIO_I2S_BCK_PIN 42
#define AUDIO_I2S_WS_PIN 2
#define AUDIO_I2S_DOUT_PIN 41
#define STREAM_SAMPLE_RATE 22050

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

i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
chan_cfg.auto_clear = true;
chan_cfg.dma_desc_num = 8;
chan_cfg.dma_frame_num = 480;

ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &s_tx_handle, NULL));
ESP_ERROR_CHECK(i2s_channel_init_std_mode(s_tx_handle, &std_cfg));
```

### 2) Stream write path: duplicate mono to stereo

```c
/* mono int16_t sample -> duplicated into stereo slots */
int16_t sample = ...; // scaled/clamped
s_stereo_buf[i * 2]     = sample; // L
s_stereo_buf[i * 2 + 1] = sample; // R

ESP_ERROR_CHECK(i2s_channel_write(
    s_tx_handle,
    s_stereo_buf,
    stereo_bytes,
    &written,
    portMAX_DELAY
));
```

## Key Config Values

- Format: `Philips`
- Slot mode: `Stereo`
- Data bit width: `16-bit`
- Slot bit width: **16-bit effective** (ensure/override if needed in your tree)
- Mono input handling: duplicate to L/R before `i2s_channel_write`
- `dma_desc_num = 8`
- `dma_frame_num = 480`
- `auto_clear = true`

## Notes

- Keep output on `I2S_NUM_0` for this board/amp path.
- Avoid legacy and new I2S driver API mixing in the same firmware.
- If you still hear buzz, verify physical CTRL strap first, then confirm slot width/format and duplication path.

## Included Files

- `ns4168_i2s_init.c` - minimal standalone I2S init example
- `platformio.ini.snippet` - PlatformIO/ESP-IDF 5.2.1 env snippet
