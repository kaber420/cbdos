#include "AudioHAL.h"
#include "TouchHAL.h"
#include <esp_log.h>
#include <cmath>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "esp_codec_dev_defaults.h"
#include "es8311_codec.h"

static const char* TAG = "AudioHAL";

AudioHAL::AudioHAL() {}
AudioHAL::~AudioHAL() {
    if (codecDevHandle) {
        esp_codec_dev_close(codecDevHandle);
        esp_codec_dev_delete(codecDevHandle);
        codecDevHandle = nullptr;
    }
}

esp_err_t AudioHAL::init(uint32_t sampleRate) {
    if (initialized) return ESP_OK;

    ESP_LOGI(TAG, "=== Inicializando AudioHAL con esp_codec_dev (%s, codec=%s) ===",
             cbdos::board::BOARD_NAME, cbdos::board::audio::CODEC);
    currentSampleRate = sampleRate;

    // 1. Verificar bus I2C compartido y sondear ES8311 (7-bit addr)
    i2c_master_bus_handle_t bus = TouchHAL::getInstance().getI2cBusHandle();
    if (!bus) {
        ESP_LOGE(TAG, "Bus I2C no inicializado (TouchHAL)");
        return ESP_ERR_INVALID_STATE;
    }
    if (i2c_master_probe(bus, cbdos::board::audio::CODEC_ADDR >> 1, 50) != ESP_OK) {
        ESP_LOGW(TAG, "ES8311 no encontrado en I2C (addr 0x%02X)", cbdos::board::audio::CODEC_ADDR);
        return ESP_ERR_NOT_FOUND;
    }

    // 2. Configurar Interfaz de Control I2C
    audio_codec_i2c_cfg_t i2c_cfg = {};
    i2c_cfg.port = (uint8_t)cbdos::board::audio::I2C_PORT;
    i2c_cfg.addr = cbdos::board::audio::CODEC_ADDR;
    i2c_cfg.bus_handle = bus;

    const audio_codec_ctrl_if_t* i2c_ctrl = audio_codec_new_i2c_ctrl(&i2c_cfg);
    if (!i2c_ctrl) {
        ESP_LOGE(TAG, "Fallo al crear interfaz I2C para códec");
        return ESP_FAIL;
    }

    // 3. Configurar Interfaz de Datos I2S (TX + RX opcional según PIN_DIN)
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG((i2s_port_t)cbdos::board::audio::I2S_PORT, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num = 8;
    chan_cfg.dma_frame_num = 480;
    chan_cfg.auto_clear = true;

    i2s_chan_handle_t tx_handle = nullptr;
    i2s_chan_handle_t rx_handle = nullptr;
    esp_err_t ret = (cbdos::board::audio::PIN_DIN >= 0)
        ? i2s_new_channel(&chan_cfg, &tx_handle, &rx_handle)
        : i2s_new_channel(&chan_cfg, &tx_handle, nullptr);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Fallo al crear canales I2S: %s", esp_err_to_name(ret));
        return ret;
    }

    i2s_std_config_t std_cfg = {};
    std_cfg.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sampleRate);
    std_cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;
    std_cfg.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
    std_cfg.gpio_cfg.mclk = (gpio_num_t)cbdos::board::audio::PIN_MCLK;
    std_cfg.gpio_cfg.bclk = (gpio_num_t)cbdos::board::audio::PIN_BCLK;
    std_cfg.gpio_cfg.ws   = (gpio_num_t)cbdos::board::audio::PIN_WS;
    std_cfg.gpio_cfg.dout = (gpio_num_t)cbdos::board::audio::PIN_DOUT;
    std_cfg.gpio_cfg.din  = (cbdos::board::audio::PIN_DIN >= 0)
        ? (gpio_num_t)cbdos::board::audio::PIN_DIN
        : I2S_GPIO_UNUSED;

    ret = i2s_channel_init_std_mode(tx_handle, &std_cfg);
    if (ret == ESP_OK) {
        ret = i2s_channel_enable(tx_handle);
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Fallo al inicializar/habilitar I2S TX: %s", esp_err_to_name(ret));
        i2s_del_channel(tx_handle);
        if (rx_handle) {
            i2s_del_channel(rx_handle);
        }
        return ret;
    }

    if (rx_handle) {
        esp_err_t rx_ret = i2s_channel_init_std_mode(rx_handle, &std_cfg);
        if (rx_ret == ESP_OK) {
            rx_ret = i2s_channel_enable(rx_handle);
        }
        if (rx_ret != ESP_OK) {
            ESP_LOGW(TAG, "Aviso: Fallo al inicializar/habilitar I2S RX (%s); continuando solo salida",
                     esp_err_to_name(rx_ret));
            i2s_del_channel(rx_handle);
            rx_handle = nullptr;
        }
    }

    audio_codec_i2s_cfg_t i2s_cfg = {};
    i2s_cfg.port = (uint8_t)cbdos::board::audio::I2S_PORT;
    i2s_cfg.tx_handle = tx_handle;
    i2s_cfg.rx_handle = rx_handle;

    const audio_codec_data_if_t* data_if = audio_codec_new_i2s_data(&i2s_cfg);
    const audio_codec_gpio_if_t* gpio_if = audio_codec_new_gpio();
    if (!data_if || !gpio_if) {
        ESP_LOGE(TAG, "Fallo al crear interfaces data/gpio para códec");
        return ESP_FAIL;
    }

    // 4. Crear interfaz del códec ES8311 (es8311 gestiona PIN_PA vía gpio_if)
    es8311_codec_cfg_t es8311_cfg = {};
    es8311_cfg.ctrl_if = i2c_ctrl;
    es8311_cfg.gpio_if = gpio_if;
    es8311_cfg.codec_mode = (rx_handle != nullptr) ? ESP_CODEC_DEV_WORK_MODE_BOTH : ESP_CODEC_DEV_WORK_MODE_DAC;
    es8311_cfg.pa_pin = (int16_t)cbdos::board::audio::PIN_PA;
    es8311_cfg.pa_reverted = false;
    es8311_cfg.master_mode = false;
    es8311_cfg.use_mclk = cbdos::board::audio::HAS_MCLK;
    es8311_cfg.digital_mic = false;
    es8311_cfg.no_dac_ref = true;
    es8311_cfg.mclk_div = 256;
    es8311_cfg.hw_gain.pa_voltage = 5.0f;
    es8311_cfg.hw_gain.codec_dac_voltage = 3.3f;
    es8311_cfg.hw_gain.pa_gain = 0.0f;

    const audio_codec_if_t* codec_if = es8311_codec_new(&es8311_cfg);
    if (!codec_if) {
        ESP_LOGE(TAG, "Fallo al crear interfaz de códec ES8311");
        return ESP_FAIL;
    }

    // 5. Crear un único esp_codec_dev_handle_t (evita desincronización de refcount)
    esp_codec_dev_cfg_t dev_cfg = {};
    dev_cfg.dev_type = (rx_handle != nullptr) ? ESP_CODEC_DEV_TYPE_IN_OUT : ESP_CODEC_DEV_TYPE_OUT;
    dev_cfg.codec_if = codec_if;
    dev_cfg.data_if = data_if;

    codecDevHandle = esp_codec_dev_new(&dev_cfg);
    if (!codecDevHandle) {
        ESP_LOGE(TAG, "Fallo al instanciar códec ES8311");
        return ESP_FAIL;
    }

    // 6. Abrir dispositivo
    esp_codec_dev_sample_info_t fs = {};
    fs.bits_per_sample = 16;
    fs.channel = 2;
    fs.channel_mask = 0x03;
    fs.sample_rate = sampleRate;
    fs.mclk_multiple = 256;

    ret = esp_codec_dev_open(codecDevHandle, &fs);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Fallo al abrir códec: %s", esp_err_to_name(ret));
        return ret;
    }

    hasInput = (rx_handle != nullptr);
    if (hasInput) {
        esp_codec_dev_set_in_gain(codecDevHandle, currentMicGainDb);
    }

    // 7. Aplicar volumen inicial
    initialized = true;
    setVolume(currentVolume);

    ESP_LOGI(TAG, "AudioHAL (ES8311) listo a %lu Hz (I2S=%d, PA=%d, DIN=%d)",
             sampleRate, cbdos::board::audio::I2S_PORT,
             cbdos::board::audio::PIN_PA, cbdos::board::audio::PIN_DIN);

    return ESP_OK;
}

esp_err_t AudioHAL::setSampleRate(uint32_t sampleRate) {
    if (sampleRate == 0 || sampleRate == currentSampleRate) return ESP_OK;
    if (!codecDevHandle) return ESP_FAIL;

    esp_codec_dev_sample_info_t fs = {};
    fs.bits_per_sample = 16;
    fs.channel = 2;
    fs.channel_mask = 0x03;
    fs.sample_rate = sampleRate;
    fs.mclk_multiple = 256;

    esp_codec_dev_close(codecDevHandle);
    esp_err_t ret = esp_codec_dev_open(codecDevHandle, &fs);

    if (ret == ESP_OK) {
        currentSampleRate = sampleRate;
        ESP_LOGI(TAG, "I2S Hardware Sample Rate actualizado a %lu Hz", sampleRate);
        esp_codec_dev_set_out_vol(codecDevHandle, currentVolume);
        esp_codec_dev_set_out_mute(codecDevHandle, muted);
        if (hasInput) {
            esp_codec_dev_set_in_gain(codecDevHandle, currentMicGainDb);
        }
    } else {
        ESP_LOGE(TAG, "Fallo al reabrir códec con nuevo sample rate %lu: %s", sampleRate, esp_err_to_name(ret));
    }
    return ret;
}

void AudioHAL::setVolume(uint8_t volumePercent) {
    if (volumePercent > 100) volumePercent = 100;
    currentVolume = volumePercent;

    if (codecDevHandle) {
        esp_codec_dev_set_out_vol(codecDevHandle, currentVolume);
    }
    ESP_LOGI(TAG, "Volumen ajustado a %d%%", currentVolume);
}

void AudioHAL::mute(bool enable) {
    muted = enable;
    if (codecDevHandle) {
        esp_codec_dev_set_out_mute(codecDevHandle, enable);
    }
}

esp_err_t AudioHAL::writeAudio(const void* src, size_t size, size_t* bytesWritten, uint32_t timeoutMs) {
    (void)timeoutMs;
    if (!codecDevHandle || !src || size == 0) return ESP_ERR_INVALID_STATE;
    int ret = esp_codec_dev_write(codecDevHandle, (void*)src, size);
    if (bytesWritten) {
        *bytesWritten = (ret == ESP_CODEC_DEV_OK) ? size : 0;
    }
    return (ret == ESP_CODEC_DEV_OK) ? ESP_OK : ESP_FAIL;
}

void AudioHAL::playTone(uint32_t freqHz, uint32_t durationMs) {
    if (!codecDevHandle || freqHz == 0 || durationMs == 0) return;

    size_t totalSamples = (currentSampleRate * durationMs) / 1000;
    const size_t CHUNK_SAMPLES = 256;
    int16_t buffer[CHUNK_SAMPLES * 2]; // Estéreo

    float phase = 0.0f;
    float phaseInc = (2.0f * (float)M_PI * (float)freqHz) / (float)currentSampleRate;
    size_t samplesGenerated = 0;

    float amplitude = 18000.0f;

    while (samplesGenerated < totalSamples) {
        size_t toGen = totalSamples - samplesGenerated;
        if (toGen > CHUNK_SAMPLES) toGen = CHUNK_SAMPLES;

        for (size_t i = 0; i < toGen; i++) {
            float env = 1.0f;
            size_t cur = samplesGenerated + i;
            if (cur < 200) {
                env = (float)cur / 200.0f;
            } else if (cur > totalSamples - 200) {
                env = (float)(totalSamples - cur) / 200.0f;
            }

            int16_t sample = (int16_t)(std::sin(phase) * amplitude * env);
            buffer[i * 2] = sample;     // Izquierda
            buffer[i * 2 + 1] = sample; // Derecha

            phase += phaseInc;
            if (phase >= 2.0f * (float)M_PI) {
                phase -= 2.0f * (float)M_PI;
            }
        }

        esp_codec_dev_write(codecDevHandle, buffer, toGen * 2 * sizeof(int16_t));
        samplesGenerated += toGen;
    }
}

void AudioHAL::playBeep() {
    playTone(880, 50);
    vTaskDelay(pdMS_TO_TICKS(15));
    playTone(1320, 65);
}

void AudioHAL::playStartupChime() {
    playTone(523, 80);  // Do5
    vTaskDelay(pdMS_TO_TICKS(10));
    playTone(659, 80);  // Mi5
    vTaskDelay(pdMS_TO_TICKS(10));
    playTone(784, 100); // Sol5
    vTaskDelay(pdMS_TO_TICKS(10));
    playTone(1046, 160);// Do6
}

extern "C" bool Board_Audio_Init(uint32_t sampleRate) {
    return AudioHAL::getInstance().init(sampleRate) == ESP_OK;
}

extern "C" void Board_Audio_SetVolume(uint8_t volumePercent) {
    AudioHAL::getInstance().setVolume(volumePercent);
}

extern "C" int Board_Audio_Write(const void* data, size_t size) {
    size_t written = 0;
    AudioHAL::getInstance().writeAudio(data, size, &written, portMAX_DELAY);
    return (int)written;
}

esp_err_t AudioHAL::readAudio(void* dest, size_t size, size_t* bytesRead, uint32_t timeoutMs) {
    (void)timeoutMs;
    if (!codecDevHandle || !hasInput || !dest || size == 0) return ESP_ERR_INVALID_STATE;
    int ret = esp_codec_dev_read(codecDevHandle, dest, size);
    if (ret == ESP_CODEC_DEV_OK) {
        int16_t* samples = static_cast<int16_t*>(dest);
        const size_t frames = size / (2 * sizeof(int16_t));
        for (size_t i = 0; i < frames; ++i) {
            samples[2 * i + 1] = samples[2 * i];
        }
    }
    if (bytesRead) {
        *bytesRead = (ret == ESP_CODEC_DEV_OK) ? size : 0;
    }
    return (ret == ESP_CODEC_DEV_OK) ? ESP_OK : ESP_FAIL;
}

void AudioHAL::setMicGain(float dbGain) {
    currentMicGainDb = dbGain;
    if (codecDevHandle && hasInput) {
        esp_codec_dev_set_in_gain(codecDevHandle, currentMicGainDb);
    }
}

extern "C" int Board_Audio_Read(void* data, size_t size) {
    size_t readBytes = 0;
    AudioHAL::getInstance().readAudio(data, size, &readBytes, 100);
    return (int)readBytes;
}

