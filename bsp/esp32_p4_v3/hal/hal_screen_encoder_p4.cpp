// Backend de captura de pantalla para ESP32-P4: encoder JPEG por hardware.
#include "cbdos/screen_capture.hpp"
#include "driver/jpeg_encode.h"
#include <esp_log.h>
#include <esp_cache.h>
#include <cstring>

static const char* TAG = "ScreenEnc_P4";

namespace {

class P4JpegEncoder : public cbdos::capture::IScreenEncoder {
public:
    const char* extension() const override { return "jpg"; }

    bool encodeRgb565(const uint8_t* pixels, uint32_t width, uint32_t height,
                      uint32_t strideBytes, uint8_t quality,
                      std::vector<uint8_t>& out) override {
        // El encoder HW (YUV420) trabaja en bloques de 16x16: se rellena con negro el sobrante.
        const uint32_t alignedW = (width + 15) & ~15u;
        const uint32_t alignedH = (height + 15) & ~15u;
        const uint32_t inBytes = alignedW * alignedH * 2;

        jpeg_encode_engine_cfg_t engCfg = {};
        engCfg.timeout_ms = 200;
        jpeg_encoder_handle_t enc = nullptr;
        if (jpeg_new_encoder_engine(&engCfg, &enc) != ESP_OK) {
            ESP_LOGE(TAG, "No se pudo crear el engine JPEG");
            return false;
        }

        jpeg_encode_memory_alloc_cfg_t inCfg = { .buffer_direction = JPEG_ENC_ALLOC_INPUT_BUFFER };
        jpeg_encode_memory_alloc_cfg_t outCfg = { .buffer_direction = JPEG_ENC_ALLOC_OUTPUT_BUFFER };
        size_t inAlloc = 0, outAlloc = 0;
        uint8_t* inBuf = (uint8_t*)jpeg_alloc_encoder_mem(inBytes, &inCfg, &inAlloc);
        const size_t outCap = 512 * 1024;
        uint8_t* outBuf = (uint8_t*)jpeg_alloc_encoder_mem(outCap, &outCfg, &outAlloc);
        bool ok = false;
        if (inBuf && outBuf) {
            memset(inBuf, 0, inBytes);
            for (uint32_t y = 0; y < height; ++y) {
                memcpy(inBuf + (size_t)y * alignedW * 2, pixels + (size_t)y * strideBytes, (size_t)width * 2);
            }
            esp_cache_msync(inBuf, inAlloc, ESP_CACHE_MSYNC_FLAG_DIR_C2M);

            jpeg_encode_cfg_t cfg = {};
            cfg.height = alignedH;
            cfg.width = alignedW;
            cfg.src_type = JPEG_ENCODE_IN_FORMAT_RGB565;
            cfg.sub_sample = JPEG_DOWN_SAMPLING_YUV420;
            cfg.image_quality = quality;

            uint32_t outLen = 0;
            esp_err_t r = jpeg_encoder_process(enc, &cfg, inBuf, inBytes, outBuf, outAlloc, &outLen);
            if (r == ESP_OK && outLen > 0) {
                out.assign(outBuf, outBuf + outLen);
                ok = true;
            } else {
                ESP_LOGE(TAG, "jpeg_encoder_process fallo: %s", esp_err_to_name(r));
            }
        } else {
            ESP_LOGE(TAG, "Sin memoria para buffers del encoder (in=%p out=%p)", inBuf, outBuf);
        }
        free(inBuf);
        free(outBuf);
        jpeg_del_encoder_engine(enc);
        return ok;
    }
};

P4JpegEncoder s_encoder;

} // namespace

namespace cbdos {
namespace bsp {
void registerScreenEncoder() { cbdos::capture::setEncoder(&s_encoder); }
} // namespace bsp
} // namespace cbdos
