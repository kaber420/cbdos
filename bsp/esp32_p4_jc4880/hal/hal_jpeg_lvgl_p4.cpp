#include "driver/jpeg_decode.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"
#if __has_include(<src/image/lv_image_decoder_private.h>)
#include <src/image/lv_image_decoder_private.h>
#elif __has_include(<src/draw/lv_image_decoder_private.h>)
#include <src/draw/lv_image_decoder_private.h>
#endif
#include <src/misc/cache/instance/lv_image_cache.h>

#include <cctype>
#include <cstdlib>
#include <cstring>
#include <strings.h>

namespace {

static const char* TAG = "HwJpegLVGL_P4";
static constexpr uint32_t MAX_JPEG_FILE_SIZE = 4u * 1024u * 1024u;
static jpeg_decoder_handle_t s_decHandle = nullptr;
static lv_image_decoder_t* s_decoder = nullptr;

static bool isJpegExtension(const char* path) {
    if (!path) return false;
    const char* ext = lv_fs_get_ext(path);
    if (!ext || ext[0] == '\0') return false;
    return (strcasecmp(ext, "jpg") == 0) || (strcasecmp(ext, "jpeg") == 0);
}

static uint32_t alignUp(uint32_t val, uint32_t align) {
    return (val + align - 1u) & ~(align - 1u);
}

static void getAlignedDims(const jpeg_decode_picture_info_t& info, uint32_t& alignedW, uint32_t& alignedH) {
    uint32_t alignW = 16u;
    uint32_t alignH = 16u;
    switch (info.sample_method) {
        case JPEG_DOWN_SAMPLING_YUV420:
            alignW = 16u;
            alignH = 16u;
            break;
        case JPEG_DOWN_SAMPLING_YUV422:
            alignW = 16u;
            alignH = 8u;
            break;
        case JPEG_DOWN_SAMPLING_YUV444:
        case JPEG_DOWN_SAMPLING_GRAY:
        default:
            alignW = 8u;
            alignH = 8u;
            break;
    }
    alignedW = alignUp(info.width, alignW);
    alignedH = alignUp(info.height, alignH);
}

static bool ensureDecoderEngine() {
    if (s_decHandle) return true;
    jpeg_decode_engine_cfg_t engCfg = {};
    engCfg.intr_priority = 0;
    engCfg.timeout_ms = 200;
    esp_err_t err = jpeg_new_decoder_engine(&engCfg, &s_decHandle);
    if (err != ESP_OK || !s_decHandle) {
        ESP_LOGW(TAG, "jpeg_new_decoder_engine fallo: %s", esp_err_to_name(err));
        s_decHandle = nullptr;
        return false;
    }
    return true;
}

static bool readFileToBuffer(lv_fs_file_t* file, uint8_t** outBuf, size_t* outSize, bool dmaAligned) {
    if (!file || !outBuf || !outSize) return false;
    *outBuf = nullptr;
    *outSize = 0;

    uint32_t fileSize = 0;
    if (lv_fs_seek(file, 0, LV_FS_SEEK_END) != LV_FS_RES_OK) return false;
    if (lv_fs_tell(file, &fileSize) != LV_FS_RES_OK) return false;
    if (lv_fs_seek(file, 0, LV_FS_SEEK_SET) != LV_FS_RES_OK) return false;

    if (fileSize < 16 || fileSize > MAX_JPEG_FILE_SIZE) return false;

    uint8_t* buf = nullptr;
    size_t allocSize = 0;
    if (dmaAligned) {
        jpeg_decode_memory_alloc_cfg_t memCfg = {};
        memCfg.buffer_direction = JPEG_DEC_ALLOC_INPUT_BUFFER;
        buf = static_cast<uint8_t*>(jpeg_alloc_decoder_mem(fileSize, &memCfg, &allocSize));
    } else {
        buf = static_cast<uint8_t*>(heap_caps_malloc(fileSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        allocSize = fileSize;
    }
    if (!buf || allocSize < fileSize) {
        if (buf) free(buf);
        return false;
    }

    uint32_t totalRead = 0;
    while (totalRead < fileSize) {
        uint32_t chunk = 0;
        lv_fs_res_t res = lv_fs_read(file, buf + totalRead, fileSize - totalRead, &chunk);
        if (res != LV_FS_RES_OK || chunk == 0) break;
        totalRead += chunk;
    }

    if (totalRead != fileSize) {
        free(buf);
        return false;
    }

    *outBuf = buf;
    *outSize = fileSize;
    return true;
}

static lv_result_t hwJpegInfoCb(lv_image_decoder_t* decoder, lv_image_decoder_dsc_t* dsc, lv_image_header_t* header) {
    LV_UNUSED(decoder);
    if (dsc->src_type != LV_IMAGE_SRC_FILE) return LV_RESULT_INVALID;
    const char* path = static_cast<const char*>(dsc->src);
    if (!isJpegExtension(path)) return LV_RESULT_INVALID;

    uint8_t* rawBuf = nullptr;
    size_t rawSize = 0;
    if (!readFileToBuffer(&dsc->file, &rawBuf, &rawSize, false)) {
        lv_fs_seek(&dsc->file, 0, LV_FS_SEEK_SET);
        return LV_RESULT_INVALID;
    }

    jpeg_decode_picture_info_t picInfo = {};
    esp_err_t err = jpeg_decoder_get_info(rawBuf, rawSize, &picInfo);
    free(rawBuf);

    if (err != ESP_OK || picInfo.width == 0 || picInfo.height == 0 ||
        picInfo.width > UINT16_MAX || picInfo.height > UINT16_MAX) {
        lv_fs_seek(&dsc->file, 0, LV_FS_SEEK_SET);
        return LV_RESULT_INVALID;
    }

    header->cf = LV_COLOR_FORMAT_RGB565;
    header->w = picInfo.width;
    header->h = picInfo.height;
    header->stride = picInfo.width * 2u;
    return LV_RESULT_OK;
}

static lv_result_t hwJpegOpenCb(lv_image_decoder_t* decoder, lv_image_decoder_dsc_t* dsc) {
    if (dsc->src_type != LV_IMAGE_SRC_FILE) return LV_RESULT_INVALID;
    const char* path = static_cast<const char*>(dsc->src);
    if (!isJpegExtension(path)) return LV_RESULT_INVALID;

    if (!ensureDecoderEngine()) return LV_RESULT_INVALID;

    int64_t t0 = esp_timer_get_time();

    lv_fs_file_t f;
    lv_fs_res_t fsRes = lv_fs_open(&f, path, LV_FS_MODE_RD);
    if (fsRes != LV_FS_RES_OK) {
        ESP_LOGW(TAG, "lv_fs_open fallo (%d) para '%s'", static_cast<int>(fsRes), path);
        return LV_RESULT_INVALID;
    }

    uint8_t* inBuf = nullptr;
    size_t inSize = 0;
    bool readOk = readFileToBuffer(&f, &inBuf, &inSize, true);
    lv_fs_close(&f);
    if (!readOk) {
        ESP_LOGW(TAG, "readFileToBuffer fallo para '%s'", path);
        return LV_RESULT_INVALID;
    }

    jpeg_decode_picture_info_t picInfo = {};
    esp_err_t err = jpeg_decoder_get_info(inBuf, inSize, &picInfo);
    if (err != ESP_OK || picInfo.width == 0 || picInfo.height == 0 ||
        picInfo.width > UINT16_MAX || picInfo.height > UINT16_MAX) {
        ESP_LOGW(TAG, "jpeg_decoder_get_info fallo (%s) para '%s'", esp_err_to_name(err), path);
        free(inBuf);
        return LV_RESULT_INVALID;
    }

    uint32_t alignedW = 0;
    uint32_t alignedH = 0;
    getAlignedDims(picInfo, alignedW, alignedH);
    size_t reqOutBytes = static_cast<size_t>(alignedW) * alignedH * 2u;
    size_t allocOutBytes = 0;

    jpeg_decode_memory_alloc_cfg_t outMemCfg = {};
    outMemCfg.buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER;
    uint8_t* hwOutBuf = static_cast<uint8_t*>(jpeg_alloc_decoder_mem(reqOutBytes, &outMemCfg, &allocOutBytes));
    if (!hwOutBuf || allocOutBytes < reqOutBytes) {
        ESP_LOGW(TAG, "jpeg_alloc_decoder_mem(%u) fallo para '%s'", static_cast<unsigned>(reqOutBytes), path);
        if (hwOutBuf) free(hwOutBuf);
        free(inBuf);
        return LV_RESULT_INVALID;
    }

    jpeg_decode_cfg_t cfg = {};
    cfg.output_format = JPEG_DECODE_OUT_FORMAT_RGB565;
    cfg.rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR;
    cfg.conv_std = JPEG_YUV_RGB_CONV_STD_BT601;

    uint32_t outDecodedLen = 0;
    err = jpeg_decoder_process(s_decHandle, &cfg, inBuf, inSize, hwOutBuf, allocOutBytes, &outDecodedLen);
    free(inBuf);

    if (err != ESP_OK) {
        ESP_LOGW(TAG, "HW JPEG fallo (%s) para '%s'; cayendo a TJPGD", esp_err_to_name(err), path);
        free(hwOutBuf);
        return LV_RESULT_INVALID;
    }

    lv_draw_buf_t* decoded = lv_draw_buf_create(picInfo.width, picInfo.height, LV_COLOR_FORMAT_RGB565, LV_STRIDE_AUTO);
    if (!decoded || !decoded->data) {
        if (decoded) lv_draw_buf_destroy(decoded);
        free(hwOutBuf);
        return LV_RESULT_INVALID;
    }

    const uint32_t srcStride = alignedW * 2u;
    const uint32_t dstStride = decoded->header.stride;
    const uint32_t rowCopyBytes = static_cast<uint32_t>(picInfo.width) * 2u;
    for (uint32_t y = 0; y < picInfo.height; ++y) {
        std::memcpy(decoded->data + y * dstStride, hwOutBuf + y * srcStride, rowCopyBytes);
    }
    free(hwOutBuf);

    lv_draw_buf_t* adjusted = lv_image_decoder_post_process(dsc, decoded);
    if (!adjusted) {
        lv_draw_buf_destroy(decoded);
        return LV_RESULT_INVALID;
    }
    if (adjusted != decoded) {
        lv_draw_buf_destroy(decoded);
        decoded = adjusted;
    }

    dsc->decoded = decoded;

    if (!dsc->args.no_cache && lv_image_cache_is_enabled()) {
        lv_image_cache_data_t searchKey = {};
        searchKey.src_type = dsc->src_type;
        searchKey.src = dsc->src;
        searchKey.slot.size = decoded->data_size;

        lv_cache_entry_t* entry = lv_image_decoder_add_to_cache(decoder, &searchKey, decoded, nullptr);
        if (!entry) {
            lv_draw_buf_destroy(decoded);
            dsc->decoded = nullptr;
            return LV_RESULT_INVALID;
        }
        dsc->cache_entry = entry;
    }

    int64_t elapsedMs = (esp_timer_get_time() - t0) / 1000;
    ESP_LOGI(TAG, "HW JPEG decodificado: %ux%u (%u B -> RGB565) en %lld ms",
             picInfo.width, picInfo.height, static_cast<unsigned>(inSize), static_cast<long long>(elapsedMs));
    return LV_RESULT_OK;
}

static void hwJpegCloseCb(lv_image_decoder_t* decoder, lv_image_decoder_dsc_t* dsc) {
    LV_UNUSED(decoder);
    if (dsc->args.no_cache || !lv_image_cache_is_enabled()) {
        if (dsc->decoded) {
            lv_draw_buf_destroy(const_cast<lv_draw_buf_t*>(dsc->decoded));
        }
    }
}

} // namespace

namespace cbdos {
namespace bsp {

void initHwJpegDecoderP4() {
    if (s_decoder) return;
    s_decoder = lv_image_decoder_create();
    if (!s_decoder) {
        ESP_LOGE(TAG, "No se pudo crear lv_image_decoder HW JPEG");
        return;
    }
    lv_image_decoder_set_info_cb(s_decoder, hwJpegInfoCb);
    lv_image_decoder_set_open_cb(s_decoder, hwJpegOpenCb);
    lv_image_decoder_set_close_cb(s_decoder, hwJpegCloseCb);
    ESP_LOGI(TAG, "Decodificador JPEG por hardware ESP32-P4 registrado en LVGL");
}

} // namespace bsp
} // namespace cbdos
