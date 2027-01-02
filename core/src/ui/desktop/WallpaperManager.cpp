#include "WallpaperManager.h"
#include "../components/AnimatedWallpaper.hpp"
#include "cbdos/display.hpp"
#include "cbdos/log.hpp"
#include "cbdos/memory.hpp"
#include "cbdos/persistence.hpp"
#include "cbdos/storage.hpp"
#include "cbdos_build_profile.h"
#if __has_include(<src/image/lv_image_decoder_private.h>)
#include <src/image/lv_image_decoder_private.h>
#elif __has_include(<src/draw/lv_image_decoder_private.h>)
#include <src/draw/lv_image_decoder_private.h>
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

static const char* TAG = "Wallpaper";
static constexpr const char* FLASH_WALLPAPER_PATH = "/spiffs/wallpaper.bin";
static constexpr const char* SD_WALLPAPER_DIR = "/sdcard/.cbdos";
static constexpr const char* SD_WALLPAPER_PATH = "/sdcard/.cbdos/wallpaper.bin";
static constexpr size_t IO_CHUNK_BYTES = 16384; // 16 KB por bloque para SPIFFS/SD
static constexpr uint32_t WALLPAPER_FILE_MAGIC = 0x57504231u; // "WPB1"
static constexpr uint32_t LEGACY_WIDTH = 320;
static constexpr uint32_t LEGACY_HEIGHT = 480;
static constexpr size_t LEGACY_BUFFER_SIZE = static_cast<size_t>(LEGACY_WIDTH) * LEGACY_HEIGHT * 2;

struct WallpaperFileHeader {
    uint32_t magic;
    uint16_t width;
    uint16_t height;
    uint16_t cf;
    uint16_t flags;
    uint32_t dataSize;
};

struct FitMapping {
    int32_t dstX0;
    int32_t dstY0;
    int32_t dstX1; // exclusivo
    int32_t dstY1; // exclusivo
    float srcX0;
    float srcY0;
    float srcStepX;
    float srcStepY;
    int32_t srcMinX;
    int32_t srcMinY;
    int32_t srcMaxX; // inclusivo
    int32_t srcMaxY; // inclusivo
};

inline float clampFloat(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

inline int32_t clampInt(int32_t v, int32_t lo, int32_t hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

std::string toLowerCopy(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

bool endsWith(const std::string& s, const char* suffix) {
    const size_t slen = std::strlen(suffix);
    if (s.size() < slen) return false;
    return s.compare(s.size() - slen, slen, suffix) == 0;
}

bool isSupportedExtension(const std::string& lowerName) {
    return endsWith(lowerName, ".jpg") ||
           endsWith(lowerName, ".jpeg") ||
           endsWith(lowerName, ".png") ||
           endsWith(lowerName, ".bmp") ||
           endsWith(lowerName, ".bin");
}

inline uint16_t readPixelAsRgb565(const uint8_t* rowPtr, int32_t x, lv_color_format_t fmt) {
    if (fmt == LV_COLOR_FORMAT_RGB565) {
        return reinterpret_cast<const uint16_t*>(rowPtr)[x];
    }
    if (fmt == LV_COLOR_FORMAT_RGB888) {
        const uint8_t* p = rowPtr + x * 3;
        return static_cast<uint16_t>(((p[2] >> 3) << 11) | ((p[1] >> 2) << 5) | (p[0] >> 3));
    }
    if (fmt == LV_COLOR_FORMAT_ARGB8888 || fmt == LV_COLOR_FORMAT_XRGB8888) {
        const uint8_t* p = rowPtr + x * 4;
        return static_cast<uint16_t>(((p[2] >> 3) << 11) | ((p[1] >> 2) << 5) | (p[0] >> 3));
    }
    return 0;
}

FitMapping computeFitMapping(uint32_t srcW, uint32_t srcH,
                             uint32_t dstW, uint32_t dstH,
                             const WallpaperFitOptions& options) {
    FitMapping m{};
    if (srcW == 0 || srcH == 0 || dstW == 0 || dstH == 0) {
        return m;
    }

    const float fSrcW = static_cast<float>(srcW);
    const float fSrcH = static_cast<float>(srcH);
    const float fDstW = static_cast<float>(dstW);
    const float fDstH = static_cast<float>(dstH);

    if (options.mode == WallpaperFitMode::Stretch) {
        m.dstX0 = 0;
        m.dstY0 = 0;
        m.dstX1 = static_cast<int32_t>(dstW);
        m.dstY1 = static_cast<int32_t>(dstH);
        m.srcX0 = 0.0f;
        m.srcY0 = 0.0f;
        m.srcStepX = fSrcW / fDstW;
        m.srcStepY = fSrcH / fDstH;
    } else if (options.mode == WallpaperFitMode::Contain) {
        const float scale = std::min(fDstW / fSrcW, fDstH / fSrcH);
        int32_t drawW = std::max<int32_t>(1, static_cast<int32_t>(std::lround(fSrcW * scale)));
        int32_t drawH = std::max<int32_t>(1, static_cast<int32_t>(std::lround(fSrcH * scale)));
        if (drawW > static_cast<int32_t>(dstW)) drawW = static_cast<int32_t>(dstW);
        if (drawH > static_cast<int32_t>(dstH)) drawH = static_cast<int32_t>(dstH);

        m.dstX0 = (static_cast<int32_t>(dstW) - drawW) / 2;
        m.dstY0 = (static_cast<int32_t>(dstH) - drawH) / 2;
        m.dstX1 = m.dstX0 + drawW;
        m.dstY1 = m.dstY0 + drawH;
        m.srcX0 = 0.0f;
        m.srcY0 = 0.0f;
        m.srcStepX = fSrcW / static_cast<float>(drawW);
        m.srcStepY = fSrcH / static_cast<float>(drawH);
    } else {
        // Cover
        const float baseScale = std::max(fDstW / fSrcW, fDstH / fSrcH);
        const float zoom = clampFloat(options.zoom, 1.0f, 4.0f);
        const float scale = baseScale * zoom;
        const float cropW = std::min(fSrcW, fDstW / scale);
        const float cropH = std::min(fSrcH, fDstH / scale);
        const float maxShiftX = std::max(0.0f, fSrcW - cropW);
        const float maxShiftY = std::max(0.0f, fSrcH - cropH);
        const float panX = clampFloat(options.panX, -1.0f, 1.0f);
        const float panY = clampFloat(options.panY, -1.0f, 1.0f);

        m.dstX0 = 0;
        m.dstY0 = 0;
        m.dstX1 = static_cast<int32_t>(dstW);
        m.dstY1 = static_cast<int32_t>(dstH);
        m.srcX0 = (maxShiftX * 0.5f) * (1.0f + panX);
        m.srcY0 = (maxShiftY * 0.5f) * (1.0f + panY);
        m.srcStepX = cropW / fDstW;
        m.srcStepY = cropH / fDstH;
    }

    const int32_t spanX = std::max<int32_t>(1, m.dstX1 - m.dstX0);
    const int32_t spanY = std::max<int32_t>(1, m.dstY1 - m.dstY0);
    m.srcMinX = clampInt(static_cast<int32_t>(m.srcX0), 0, static_cast<int32_t>(srcW) - 1);
    m.srcMinY = clampInt(static_cast<int32_t>(m.srcY0), 0, static_cast<int32_t>(srcH) - 1);
    m.srcMaxX = clampInt(static_cast<int32_t>(m.srcX0 + (spanX - 1) * m.srcStepX),
                         0, static_cast<int32_t>(srcW) - 1);
    m.srcMaxY = clampInt(static_cast<int32_t>(m.srcY0 + (spanY - 1) * m.srcStepY),
                         0, static_cast<int32_t>(srcH) - 1);
    return m;
}

void fillRgb565Buffer(uint16_t* dst, uint32_t dstW, uint32_t dstH, uint16_t color, uint32_t dstStrideBytes = 0) {
    const uint32_t rowBytes = dstW * sizeof(uint16_t);
    const uint32_t stride = (dstStrideBytes >= rowBytes) ? dstStrideBytes : rowBytes;
    uint8_t* base = reinterpret_cast<uint8_t*>(dst);
    for (uint32_t y = 0; y < dstH; ++y) {
        uint16_t* row = reinterpret_cast<uint16_t*>(base + static_cast<size_t>(y) * stride);
        if (color == 0) {
            std::memset(row, 0, rowBytes);
        } else {
            for (uint32_t x = 0; x < dstW; ++x) {
                row[x] = color;
            }
        }
    }
}

void copyBandMappedToRgb565(const lv_draw_buf_t* decoded,
                            const lv_area_t& decodedArea,
                            uint16_t* dst,
                            uint32_t dstW,
                            uint32_t dstH,
                            uint32_t srcW,
                            uint32_t srcH,
                            const FitMapping& map,
                            uint32_t dstStrideBytes = 0) {
    if (!decoded || !decoded->data || !dst) return;

    const lv_color_format_t fmt = static_cast<lv_color_format_t>(decoded->header.cf);
    if (fmt != LV_COLOR_FORMAT_RGB565 &&
        fmt != LV_COLOR_FORMAT_RGB888 &&
        fmt != LV_COLOR_FORMAT_ARGB8888 &&
        fmt != LV_COLOR_FORMAT_XRGB8888) {
        return;
    }

    const int32_t decH = static_cast<int32_t>(decoded->header.h);
    const int32_t decW = static_cast<int32_t>(decoded->header.w);
    if (decW <= 0 || decH <= 0) return;

    const uint32_t srcStride = decoded->header.stride;
    const uint32_t dstStride = (dstStrideBytes >= dstW * sizeof(uint16_t)) ? dstStrideBytes : (dstW * sizeof(uint16_t));
    uint8_t* dstBase = reinterpret_cast<uint8_t*>(dst);
    const int32_t maxSrcX = static_cast<int32_t>(srcW) - 1;
    const int32_t maxSrcY = static_cast<int32_t>(srcH) - 1;

    for (int32_t dy = map.dstY0; dy < map.dstY1; ++dy) {
        if (dy < 0 || dy >= static_cast<int32_t>(dstH)) continue;
        const int32_t sy = clampInt(static_cast<int32_t>(map.srcY0 + (dy - map.dstY0) * map.srcStepY),
                                    0, maxSrcY);
        if (sy < decodedArea.y1 || sy > decodedArea.y2) continue;

        const int32_t localY = sy - decodedArea.y1;
        if (localY < 0 || localY >= decH) continue;

        const uint8_t* srcRow = decoded->data + static_cast<size_t>(localY) * srcStride;
        uint16_t* dstRow = reinterpret_cast<uint16_t*>(dstBase + static_cast<size_t>(dy) * dstStride);

        for (int32_t dx = map.dstX0; dx < map.dstX1; ++dx) {
            if (dx < 0 || dx >= static_cast<int32_t>(dstW)) continue;
            const int32_t sx = clampInt(static_cast<int32_t>(map.srcX0 + (dx - map.dstX0) * map.srcStepX),
                                        0, maxSrcX);
            if (sx < decodedArea.x1 || sx > decodedArea.x2) continue;

            const int32_t localX = sx - decodedArea.x1;
            if (localX < 0 || localX >= decW) continue;

            dstRow[dx] = readPixelAsRgb565(srcRow, localX, fmt);
        }
    }
}

bool decodeBinFitted(const std::string& lvglPath,
                     uint16_t* dst,
                     uint32_t dstW,
                     uint32_t dstH,
                     const WallpaperFitOptions& options,
                     uint32_t* outOrigW,
                     uint32_t* outOrigH,
                     uint32_t dstStrideBytes = 0) {
    lv_fs_file_t f;
    if (lv_fs_open(&f, lvglPath.c_str(), LV_FS_MODE_RD) != LV_FS_RES_OK) {
        CBD_LOG_E(TAG, "No se pudo abrir archivo BIN via LVGL FS: %s", lvglPath.c_str());
        return false;
    }

    uint32_t fileSize = 0;
    lv_fs_seek(&f, 0, LV_FS_SEEK_END);
    lv_fs_tell(&f, &fileSize);
    lv_fs_seek(&f, 0, LV_FS_SEEK_SET);

    uint32_t srcW = 0;
    uint32_t srcH = 0;
    uint32_t dataOffset = 0;

    lv_image_header_t hdr{};
    uint32_t br = 0;
    if (fileSize >= 12 && lv_fs_read(&f, &hdr, 12, &br) == LV_FS_RES_OK && br == 12 &&
        hdr.magic == LV_IMAGE_HEADER_MAGIC && hdr.cf == LV_COLOR_FORMAT_RGB565 &&
        hdr.w > 0 && hdr.h > 0) {
        const uint32_t expectedBytes = static_cast<uint32_t>(hdr.w) * hdr.h * 2;
        if (fileSize >= 12 + expectedBytes) {
            srcW = hdr.w;
            srcH = hdr.h;
            dataOffset = 12;
        }
    }

    if (srcW == 0 && fileSize >= LEGACY_BUFFER_SIZE) {
        srcW = LEGACY_WIDTH;
        srcH = LEGACY_HEIGHT;
        dataOffset = 0;
    }

    if (srcW == 0 || srcH == 0) {
        CBD_LOG_E(TAG, "Archivo BIN invalido (%u bytes): %s",
                  static_cast<unsigned>(fileSize), lvglPath.c_str());
        lv_fs_close(&f);
        return false;
    }

    if (outOrigW) *outOrigW = srcW;
    if (outOrigH) *outOrigH = srcH;

    const size_t rowBytes = static_cast<size_t>(srcW) * sizeof(uint16_t);
    uint16_t* rowBuf = static_cast<uint16_t*>(cbdos::mem::alloc_psram(rowBytes));
    if (!rowBuf) {
        rowBuf = static_cast<uint16_t*>(std::malloc(rowBytes));
    }
    if (!rowBuf) {
        lv_fs_close(&f);
        return false;
    }

    fillRgb565Buffer(dst, dstW, dstH, options.bgRgb565, dstStrideBytes);
    const FitMapping map = computeFitMapping(srcW, srcH, dstW, dstH, options);
    const uint32_t dstStride = (dstStrideBytes >= dstW * sizeof(uint16_t)) ? dstStrideBytes : (dstW * sizeof(uint16_t));
    uint8_t* dstBase = reinterpret_cast<uint8_t*>(dst);
    const int32_t maxSrcX = static_cast<int32_t>(srcW) - 1;
    const int32_t maxSrcY = static_cast<int32_t>(srcH) - 1;

    int32_t cachedY = -1;
    bool ok = true;

    for (int32_t dy = map.dstY0; dy < map.dstY1; ++dy) {
        if (dy < 0 || dy >= static_cast<int32_t>(dstH)) continue;
        const int32_t sy = clampInt(static_cast<int32_t>(map.srcY0 + (dy - map.dstY0) * map.srcStepY),
                                    0, maxSrcY);
        if (sy != cachedY) {
            const uint32_t seekPos = dataOffset + static_cast<uint32_t>(sy) * static_cast<uint32_t>(rowBytes);
            if (lv_fs_seek(&f, seekPos, LV_FS_SEEK_SET) != LV_FS_RES_OK ||
                lv_fs_read(&f, rowBuf, static_cast<uint32_t>(rowBytes), &br) != LV_FS_RES_OK ||
                br != rowBytes) {
                ok = false;
                break;
            }
            cachedY = sy;
        }

        uint16_t* dstRow = reinterpret_cast<uint16_t*>(dstBase + static_cast<size_t>(dy) * dstStride);
        for (int32_t dx = map.dstX0; dx < map.dstX1; ++dx) {
            if (dx < 0 || dx >= static_cast<int32_t>(dstW)) continue;
            const int32_t sx = clampInt(static_cast<int32_t>(map.srcX0 + (dx - map.dstX0) * map.srcStepX),
                                        0, maxSrcX);
            dstRow[dx] = rowBuf[sx];
        }
    }

    cbdos::mem::free_mem(rowBuf);
    lv_fs_close(&f);
    return ok;
}

bool decodeLvglImageFitted(const std::string& lvglPath,
                           uint16_t* dst,
                           uint32_t dstW,
                           uint32_t dstH,
                           const WallpaperFitOptions& options,
                           uint32_t* outOrigW,
                           uint32_t* outOrigH,
                           uint32_t dstStrideBytes = 0) {
    lv_image_decoder_dsc_t dsc{};
    lv_image_decoder_args_t args{};
    args.no_cache = true;

    if (lv_image_decoder_open(&dsc, lvglPath.c_str(), &args) != LV_RESULT_OK) {
        CBD_LOG_E(TAG, "lv_image_decoder_open fallo para %s", lvglPath.c_str());
        return false;
    }

    const int32_t srcW = static_cast<int32_t>(dsc.header.w);
    const int32_t srcH = static_cast<int32_t>(dsc.header.h);
    if (srcW <= 0 || srcH <= 0) {
        lv_image_decoder_close(&dsc);
        return false;
    }

    if (outOrigW) *outOrigW = static_cast<uint32_t>(srcW);
    if (outOrigH) *outOrigH = static_cast<uint32_t>(srcH);

    fillRgb565Buffer(dst, dstW, dstH, options.bgRgb565, dstStrideBytes);
    const FitMapping map = computeFitMapping(static_cast<uint32_t>(srcW),
                                             static_cast<uint32_t>(srcH),
                                             dstW, dstH, options);

    bool anyDecoded = false;

    if (dsc.decoded && dsc.decoded->data) {
        // Decodificador de imagen completa (ej. LodePNG)
        lv_area_t fullDecoded{0, 0, srcW - 1, srcH - 1};
        copyBandMappedToRgb565(dsc.decoded, fullDecoded, dst, dstW, dstH,
                               static_cast<uint32_t>(srcW), static_cast<uint32_t>(srcH), map, dstStrideBytes);
        anyDecoded = true;
    } else {
        // Decodificador incremental por bandas (ej. TJPGD / BMP)
        lv_area_t reqArea{map.srcMinX, map.srcMinY, map.srcMaxX, map.srcMaxY};
        lv_area_t decodedArea{LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN};
        lv_area_t prevArea{LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN};

        int maxIters = srcH + 128;
        while (maxIters-- > 0) {
            lv_result_t res = lv_image_decoder_get_area(&dsc, &reqArea, &decodedArea);
            if (res != LV_RESULT_OK || !dsc.decoded || !dsc.decoded->data) {
                break;
            }
            if (decodedArea.y2 < decodedArea.y1 || decodedArea.x2 < decodedArea.x1) {
                break;
            }
            if (decodedArea.x1 == prevArea.x1 && decodedArea.y1 == prevArea.y1 &&
                decodedArea.x2 == prevArea.x2 && decodedArea.y2 == prevArea.y2) {
                break;
            }
            prevArea = decodedArea;

            copyBandMappedToRgb565(dsc.decoded, decodedArea, dst, dstW, dstH,
                                   static_cast<uint32_t>(srcW), static_cast<uint32_t>(srcH), map, dstStrideBytes);
            anyDecoded = true;
        }
    }

    lv_image_decoder_close(&dsc);
    return anyDecoded;
}

bool decodeFileFitted(const std::string& path,
                      uint16_t* dst,
                      uint32_t dstW,
                      uint32_t dstH,
                      const WallpaperFitOptions& options,
                      uint32_t* outOrigW = nullptr,
                      uint32_t* outOrigH = nullptr,
                      uint32_t dstStrideBytes = 0) {
    const std::string lvglPath = WallpaperManager::normalizeLvglPath(path);
    const std::string lower = toLowerCopy(lvglPath);
    if (endsWith(lower, ".bin")) {
        return decodeBinFitted(lvglPath, dst, dstW, dstH, options, outOrigW, outOrigH, dstStrideBytes);
    }
    return decodeLvglImageFitted(lvglPath, dst, dstW, dstH, options, outOrigW, outOrigH, dstStrideBytes);
}

bool readAllChunked(FILE* f, uint8_t* dst, size_t totalBytes) {
    size_t offset = 0;
    while (offset < totalBytes) {
        const size_t chunk = std::min(IO_CHUNK_BYTES, totalBytes - offset);
        const size_t got = std::fread(dst + offset, 1, chunk, f);
        if (got == 0) {
            return false;
        }
        offset += got;
    }
    return true;
}

bool writeAllChunked(FILE* f, const uint8_t* src, size_t totalBytes) {
    size_t offset = 0;
    while (offset < totalBytes) {
        const size_t chunk = std::min(IO_CHUNK_BYTES, totalBytes - offset);
        const size_t put = std::fwrite(src + offset, 1, chunk, f);
        if (put != chunk) {
            return false;
        }
        offset += put;
    }
    return true;
}

bool readDrawBufPixels(FILE* f, lv_draw_buf_t* buf, uint32_t width, uint32_t height) {
    if (!f || !buf || !buf->data) return false;
    const size_t rowBytes = static_cast<size_t>(width) * sizeof(uint16_t);
    const uint32_t stride = buf->header.stride;
    if (stride == rowBytes) {
        return readAllChunked(f, buf->data, rowBytes * height);
    }
    for (uint32_t y = 0; y < height; ++y) {
        uint8_t* row = buf->data + static_cast<size_t>(y) * stride;
        if (!readAllChunked(f, row, rowBytes)) {
            return false;
        }
    }
    return true;
}

bool writeDrawBufPixels(FILE* f, const lv_draw_buf_t* buf, uint32_t width, uint32_t height) {
    if (!f || !buf || !buf->data) return false;
    const size_t rowBytes = static_cast<size_t>(width) * sizeof(uint16_t);
    const uint32_t stride = buf->header.stride;
    if (stride == rowBytes) {
        return writeAllChunked(f, buf->data, rowBytes * height);
    }
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t* row = buf->data + static_cast<size_t>(y) * stride;
        if (!writeAllChunked(f, row, rowBytes)) {
            return false;
        }
    }
    return true;
}

bool isValidCacheFile(const char* path) {
    if (!path || !path[0]) return false;
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;

    std::fseek(f, 0, SEEK_END);
    const long fsize = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (fsize <= 0) {
        std::fclose(f);
        return false;
    }

    WallpaperFileHeader hdr{};
    bool valid = false;
    if (static_cast<size_t>(fsize) >= sizeof(WallpaperFileHeader) &&
        std::fread(&hdr, 1, sizeof(hdr), f) == sizeof(hdr) &&
        hdr.magic == WALLPAPER_FILE_MAGIC &&
        hdr.width > 0 && hdr.height > 0 &&
        hdr.cf == LV_COLOR_FORMAT_RGB565 &&
        hdr.dataSize == static_cast<uint32_t>(hdr.width) * hdr.height * 2 &&
        static_cast<size_t>(fsize) >= sizeof(WallpaperFileHeader) + hdr.dataSize) {
        valid = true;
    } else if (static_cast<size_t>(fsize) == LEGACY_BUFFER_SIZE) {
        valid = true;
    }

    std::fclose(f);
    return valid;
}

bool probeImageDimensions(const std::string& lvglPath, uint32_t& outW, uint32_t& outH) {
    const std::string lower = toLowerCopy(lvglPath);
    if (endsWith(lower, ".bin")) {
        lv_fs_file_t f;
        if (lv_fs_open(&f, lvglPath.c_str(), LV_FS_MODE_RD) != LV_FS_RES_OK) {
            return false;
        }
        uint32_t fileSize = 0;
        lv_fs_seek(&f, 0, LV_FS_SEEK_END);
        lv_fs_tell(&f, &fileSize);
        lv_fs_seek(&f, 0, LV_FS_SEEK_SET);

        lv_image_header_t hdr{};
        uint32_t br = 0;
        if (fileSize >= 12 && lv_fs_read(&f, &hdr, 12, &br) == LV_FS_RES_OK && br == 12 &&
            hdr.magic == LV_IMAGE_HEADER_MAGIC && hdr.cf == LV_COLOR_FORMAT_RGB565 &&
            hdr.w > 0 && hdr.h > 0 && fileSize >= 12 + static_cast<uint32_t>(hdr.w) * hdr.h * 2) {
            outW = hdr.w;
            outH = hdr.h;
            lv_fs_close(&f);
            return true;
        }
        lv_fs_close(&f);
        if (fileSize >= LEGACY_BUFFER_SIZE) {
            outW = LEGACY_WIDTH;
            outH = LEGACY_HEIGHT;
            return true;
        }
        return false;
    }

    lv_image_header_t hdr{};
    if (lv_image_decoder_get_info(lvglPath.c_str(), &hdr) != LV_RESULT_OK ||
        hdr.w == 0 || hdr.h == 0) {
        return false;
    }
    outW = hdr.w;
    outH = hdr.h;
    return true;
}

} // namespace

WallpaperManager::WallpaperManager()
#if defined(CONFIG_CBDOS_PROFILE_RED)
    : currentPath("animated_matrix"), hasCustomWallpaper(false), customDrawBuf(nullptr) {
#else
    : currentPath("animated_constellation"), hasCustomWallpaper(false), customDrawBuf(nullptr) {
#endif
}

WallpaperManager::~WallpaperManager() {
    if (customDrawBuf) {
        lv_draw_buf_destroy(customDrawBuf);
        customDrawBuf = nullptr;
        customWidth = 0;
        customHeight = 0;
    }
}

std::string WallpaperManager::normalizeLvglPath(const std::string& path) {
    if (path.empty()) return "";
    if (path.rfind("A:/", 0) == 0 || path.rfind("a:/", 0) == 0) {
        return "A:/" + path.substr(3);
    }
    if (path.rfind("S:/", 0) == 0 || path.rfind("s:/", 0) == 0) {
        return "A:/" + path.substr(3);
    }
    if (path.rfind("/sdcard/", 0) == 0) {
        return "A:/" + path.substr(8);
    }
    if (path.rfind("/sd/", 0) == 0) {
        return "A:/" + path.substr(4);
    }
    if (path[0] == '/') {
        return "A:" + path;
    }
    return "A:/" + path;
}

void WallpaperManager::getTargetResolution(uint32_t& outW, uint32_t& outH) {
    lv_display_t* disp = lv_display_get_default();
    if (disp) {
        const int32_t w = lv_display_get_horizontal_resolution(disp);
        const int32_t h = lv_display_get_vertical_resolution(disp);
        if (w > 0 && h > 0) {
            outW = static_cast<uint32_t>(w);
            outH = static_cast<uint32_t>(h);
            return;
        }
    }

    const auto caps = cbdos::display::getCapabilities();
    if (caps.width > 0 && caps.height > 0) {
        outW = caps.width;
        outH = caps.height;
        return;
    }

    outW = LEGACY_WIDTH;
    outH = LEGACY_HEIGHT;
}

void WallpaperManager::renderFittedFromRgb565(const uint16_t* src, uint32_t srcW, uint32_t srcH,
                                              uint16_t* dst, uint32_t dstW, uint32_t dstH,
                                              const WallpaperFitOptions& options) {
    if (!src || !dst || srcW == 0 || srcH == 0 || dstW == 0 || dstH == 0) return;

    fillRgb565Buffer(dst, dstW, dstH, options.bgRgb565);
    const FitMapping map = computeFitMapping(srcW, srcH, dstW, dstH, options);
    const int32_t maxSrcX = static_cast<int32_t>(srcW) - 1;
    const int32_t maxSrcY = static_cast<int32_t>(srcH) - 1;

    for (int32_t dy = map.dstY0; dy < map.dstY1; ++dy) {
        if (dy < 0 || dy >= static_cast<int32_t>(dstH)) continue;
        const int32_t sy = clampInt(static_cast<int32_t>(map.srcY0 + (dy - map.dstY0) * map.srcStepY),
                                    0, maxSrcY);
        const uint16_t* srcRow = src + static_cast<size_t>(sy) * srcW;
        uint16_t* dstRow = dst + static_cast<size_t>(dy) * dstW;

        for (int32_t dx = map.dstX0; dx < map.dstX1; ++dx) {
            if (dx < 0 || dx >= static_cast<int32_t>(dstW)) continue;
            const int32_t sx = clampInt(static_cast<int32_t>(map.srcX0 + (dx - map.dstX0) * map.srcStepX),
                                        0, maxSrcX);
            dstRow[dx] = srcRow[sx];
        }
    }
}

bool WallpaperManager::decodeImageCapped(const std::string& path, uint32_t maxDim, WallpaperDecodedImage& out) {
    freeDecodedImage(out);
    if (path.empty() || maxDim == 0) return false;

    const std::string lvglPath = normalizeLvglPath(path);
    uint32_t origW = 0;
    uint32_t origH = 0;
    if (!probeImageDimensions(lvglPath, origW, origH) || origW == 0 || origH == 0) {
        CBD_LOG_E(TAG, "No se pudieron leer dimensiones de %s", lvglPath.c_str());
        return false;
    }

    uint32_t capW = origW;
    uint32_t capH = origH;
    const uint32_t maxSide = std::max(origW, origH);
    if (maxSide > maxDim) {
        const float scale = static_cast<float>(maxDim) / static_cast<float>(maxSide);
        capW = std::max<uint32_t>(1, static_cast<uint32_t>(std::lround(origW * scale)));
        capH = std::max<uint32_t>(1, static_cast<uint32_t>(std::lround(origH * scale)));
    }

    const size_t bytes = static_cast<size_t>(capW) * capH * sizeof(uint16_t);
    uint16_t* pixels = static_cast<uint16_t*>(cbdos::mem::alloc_psram(bytes));
    if (!pixels) {
        CBD_LOG_E(TAG, "Sin PSRAM para vista previa (%ux%u, %u bytes)",
                  static_cast<unsigned>(capW), static_cast<unsigned>(capH),
                  static_cast<unsigned>(bytes));
        return false;
    }

    WallpaperFitOptions stretchOpts;
    stretchOpts.mode = WallpaperFitMode::Stretch;
    stretchOpts.bgRgb565 = 0x0000;

    if (!decodeFileFitted(lvglPath, pixels, capW, capH, stretchOpts, &origW, &origH)) {
        cbdos::mem::free_mem(pixels);
        return false;
    }

    out.pixels = pixels;
    out.width = capW;
    out.height = capH;
    out.origWidth = origW;
    out.origHeight = origH;
    return true;
}

void WallpaperManager::freeDecodedImage(WallpaperDecodedImage& img) {
    if (img.pixels) {
        cbdos::mem::free_mem(img.pixels);
        img.pixels = nullptr;
    }
    img.width = 0;
    img.height = 0;
    img.origWidth = 0;
    img.origHeight = 0;
}

bool WallpaperManager::ensureBufferAllocated(uint32_t width, uint32_t height) {
    if (width == 0 || height == 0) return false;

    if (customDrawBuf && customWidth == width && customHeight == height) {
        return true;
    }

    if (m_parent && lv_obj_is_valid(m_parent)) {
        lv_obj_set_style_bg_image_src(m_parent, nullptr, 0);
    }

    if (customDrawBuf) {
        lv_draw_buf_destroy(customDrawBuf);
        customDrawBuf = nullptr;
        customWidth = 0;
        customHeight = 0;
    }

    customDrawBuf = lv_draw_buf_create(width, height, LV_COLOR_FORMAT_RGB565, 0);
    if (!customDrawBuf || !customDrawBuf->data) {
        if (customDrawBuf) {
            lv_draw_buf_destroy(customDrawBuf);
            customDrawBuf = nullptr;
        }
        CBD_LOG_E(TAG, "No se pudo crear lv_draw_buf alineado para el fondo (%ux%u)",
                  static_cast<unsigned>(width),
                  static_cast<unsigned>(height));
        return false;
    }

    customWidth = width;
    customHeight = height;
    return true;
}

bool WallpaperManager::saveToCacheFile(const char* cachePath, uint32_t targetW, uint32_t targetH) {
    if (!cachePath || !customDrawBuf || !customDrawBuf->data || targetW == 0 || targetH == 0) {
        return false;
    }

    // Borrar archivo previo para liberar bloques en SPIFFS y evitar fragmentación
    std::remove(cachePath);

    FILE* f = std::fopen(cachePath, "wb");
    if (!f) {
        CBD_LOG_W(TAG, "No se pudo abrir %s para escritura", cachePath);
        return false;
    }

    const uint32_t packedBytes = targetW * targetH * static_cast<uint32_t>(sizeof(uint16_t));
    WallpaperFileHeader hdr{};
    hdr.magic = WALLPAPER_FILE_MAGIC;
    hdr.width = static_cast<uint16_t>(targetW);
    hdr.height = static_cast<uint16_t>(targetH);
    hdr.cf = static_cast<uint16_t>(LV_COLOR_FORMAT_RGB565);
    hdr.flags = 0;
    hdr.dataSize = packedBytes;

    const size_t wh = std::fwrite(&hdr, 1, sizeof(hdr), f);
    const bool wdOk = (wh == sizeof(hdr)) && writeDrawBufPixels(f, customDrawBuf, targetW, targetH);
    const int flushRes = wdOk ? std::fflush(f) : -1;
    std::fclose(f);

    if (wh == sizeof(hdr) && wdOk && flushRes == 0) {
        CBD_LOG_I(TAG, "Fondo guardado en %s (%ux%u, %u bytes)",
                  cachePath,
                  static_cast<unsigned>(targetW),
                  static_cast<unsigned>(targetH),
                  static_cast<unsigned>(packedBytes));
        return true;
    }

    std::remove(cachePath);
    CBD_LOG_W(TAG, "Escritura incompleta en %s (archivo corrupto eliminado)", cachePath);
    return false;
}

bool WallpaperManager::loadFromCacheFile(const char* cachePath) {
    if (!cachePath || !cachePath[0]) return false;

    FILE* f = std::fopen(cachePath, "rb");
    if (!f) {
        return false;
    }

    std::fseek(f, 0, SEEK_END);
    const long fsize = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (fsize <= 0) {
        CBD_LOG_W(TAG, "Cache vacia en %s", cachePath);
        std::fclose(f);
        return false;
    }

    WallpaperFileHeader hdr{};
    if (static_cast<size_t>(fsize) >= sizeof(WallpaperFileHeader) &&
        std::fread(&hdr, 1, sizeof(hdr), f) == sizeof(hdr) &&
        hdr.magic == WALLPAPER_FILE_MAGIC &&
        hdr.width > 0 && hdr.height > 0 &&
        hdr.cf == LV_COLOR_FORMAT_RGB565 &&
        hdr.dataSize == static_cast<uint32_t>(hdr.width) * hdr.height * 2 &&
        static_cast<size_t>(fsize) >= sizeof(WallpaperFileHeader) + hdr.dataSize) {
        if (!ensureBufferAllocated(hdr.width, hdr.height)) {
            std::fclose(f);
            return false;
        }
        const bool ok = readDrawBufPixels(f, customDrawBuf, hdr.width, hdr.height);
        std::fclose(f);
        if (ok) {
            lv_draw_buf_flush_cache(customDrawBuf, nullptr);
            hasCustomWallpaper = true;
            CBD_LOG_I(TAG, "Fondo WPB1 (%ux%u, stride=%u) cargado desde %s",
                      static_cast<unsigned>(hdr.width),
                      static_cast<unsigned>(hdr.height),
                      static_cast<unsigned>(customDrawBuf->header.stride),
                      cachePath);
            return true;
        }
        CBD_LOG_W(TAG, "Lectura incompleta en %s", cachePath);
        return false;
    }

    // Compatibilidad retroactiva: raw 320x480 RGB565 sin cabecera
    if (static_cast<size_t>(fsize) == LEGACY_BUFFER_SIZE) {
        std::fseek(f, 0, SEEK_SET);
        if (!ensureBufferAllocated(LEGACY_WIDTH, LEGACY_HEIGHT)) {
            std::fclose(f);
            return false;
        }
        const bool ok = readDrawBufPixels(f, customDrawBuf, LEGACY_WIDTH, LEGACY_HEIGHT);
        std::fclose(f);
        if (ok) {
            lv_draw_buf_flush_cache(customDrawBuf, nullptr);
            hasCustomWallpaper = true;
            CBD_LOG_I(TAG, "Fondo legacy 320x480 cargado desde %s", cachePath);
            return true;
        }
        CBD_LOG_W(TAG, "Lectura incompleta legacy en %s", cachePath);
        return false;
    }

    CBD_LOG_W(TAG, "Formato/tamano invalido en %s (%ld bytes)", cachePath, fsize);
    std::fclose(f);
    return false;
}

bool WallpaperManager::loadFromFlash() {
    return loadFromCacheFile(FLASH_WALLPAPER_PATH);
}

void WallpaperManager::persistFitOptions(const WallpaperFitOptions& options) {
    auto* backend = cbdos::persistence::getBackend();
    if (backend && backend->begin("wallpaper", false)) {
        backend->setUChar("fit_mode", static_cast<uint8_t>(options.mode));
        backend->setFloat("fit_zoom", options.zoom);
        backend->setFloat("fit_panx", options.panX);
        backend->setFloat("fit_pany", options.panY);
        backend->end();
    }
}

WallpaperFitOptions WallpaperManager::loadFitOptions() const {
    WallpaperFitOptions opts;
    auto* backend = cbdos::persistence::getBackend();
    if (backend && backend->begin("wallpaper", true)) {
        const uint8_t rawMode = backend->getUChar("fit_mode", static_cast<uint8_t>(WallpaperFitMode::Cover));
        opts.mode = (rawMode <= 2) ? static_cast<WallpaperFitMode>(rawMode) : WallpaperFitMode::Cover;
        opts.zoom = clampFloat(backend->getFloat("fit_zoom", 1.0f), 1.0f, 4.0f);
        opts.panX = clampFloat(backend->getFloat("fit_panx", 0.0f), -1.0f, 1.0f);
        opts.panY = clampFloat(backend->getFloat("fit_pany", 0.0f), -1.0f, 1.0f);
        backend->end();
    }
    return opts;
}

void WallpaperManager::init() {
    auto* backend = cbdos::persistence::getBackend();
    bool isCustom = false;
#if defined(CONFIG_CBDOS_PROFILE_RED)
    const char* defaultWallpaper = "animated_matrix";
#else
    const char* defaultWallpaper = "animated_constellation";
#endif
    currentPath = defaultWallpaper;
    hasCustomWallpaper = false;

    WallpaperFitOptions opts;
    if (backend && backend->begin("wallpaper", true)) {
        isCustom = backend->getBool("custom", false);
        currentPath = backend->getString("path", defaultWallpaper);
        const uint8_t rawMode = backend->getUChar("fit_mode", static_cast<uint8_t>(WallpaperFitMode::Cover));
        opts.mode = (rawMode <= 2) ? static_cast<WallpaperFitMode>(rawMode) : WallpaperFitMode::Cover;
        opts.zoom = clampFloat(backend->getFloat("fit_zoom", 1.0f), 1.0f, 4.0f);
        opts.panX = clampFloat(backend->getFloat("fit_panx", 0.0f), -1.0f, 1.0f);
        opts.panY = clampFloat(backend->getFloat("fit_pany", 0.0f), -1.0f, 1.0f);
        backend->end();
    }

    // Migracion: instalaciones antiguas guardaban "default" (RGB embebido ya eliminado)
    if (currentPath == "default" || currentPath.empty()) {
        currentPath = defaultWallpaper;
    }

    if (isCustom) {
        bool loaded = false;

        // 1. Priorizar cache WPB1 en MicroSD (rapida, sin deshabilitar cache de Flash / sin parpadeos MIPI-DSI)
        if (cbdos::storage::isSdMounted()) {
            loaded = loadFromCacheFile(SD_WALLPAPER_PATH);
        }

        // 2. Fallback: cache en Flash interna SPIFFS
        if (!loaded) {
            loaded = loadFromCacheFile(FLASH_WALLPAPER_PATH);
        }

        // 3. Fallback: re-decodificar imagen original desde currentPath con opciones guardadas
        if (!loaded &&
            !currentPath.empty() &&
            currentPath.rfind("animated", 0) != 0 &&
            currentPath != FLASH_WALLPAPER_PATH &&
            currentPath != SD_WALLPAPER_PATH) {
            uint32_t targetW = 0;
            uint32_t targetH = 0;
            getTargetResolution(targetW, targetH);
            if (ensureBufferAllocated(targetW, targetH)) {
                uint16_t* dst = reinterpret_cast<uint16_t*>(customDrawBuf->data);
                if (decodeFileFitted(currentPath, dst, targetW, targetH, opts,
                                     nullptr, nullptr, customDrawBuf->header.stride)) {
                    lv_draw_buf_flush_cache(customDrawBuf, nullptr);
                    hasCustomWallpaper = true;
                    loaded = true;
                    CBD_LOG_I(TAG, "Fondo recuperado re-decodificando %s", currentPath.c_str());
                    if (cbdos::storage::isSdMounted()) {
                        cbdos::storage::makeDir(SD_WALLPAPER_DIR);
                        saveToCacheFile(SD_WALLPAPER_PATH, targetW, targetH);
                    } else {
                        saveToCacheFile(FLASH_WALLPAPER_PATH, targetW, targetH);
                    }
                }
            }
        }

        if (!loaded) {
            CBD_LOG_W(TAG, "No se pudo restaurar fondo personalizado '%s'; volviendo a default", currentPath.c_str());
            hasCustomWallpaper = false;
            currentPath = defaultWallpaper;
        }
    }
}

void WallpaperManager::applyWallpaper(lv_obj_t* parent) {
    if (!parent) return;
    m_parent = parent;

    if (currentPath == "animated" || currentPath == "animated_constellation") {
        lv_obj_set_style_bg_image_src(parent, nullptr, 0);
        cbdos::ui::AnimatedWallpaper::getInstance().setStyle(cbdos::ui::AnimatedWallpaper::Style::Constellation);
        cbdos::ui::AnimatedWallpaper::getInstance().init(parent);
    } else if (currentPath == "animated_waves") {
        lv_obj_set_style_bg_image_src(parent, nullptr, 0);
        cbdos::ui::AnimatedWallpaper::getInstance().setStyle(cbdos::ui::AnimatedWallpaper::Style::Waves);
        cbdos::ui::AnimatedWallpaper::getInstance().init(parent);
    } else if (currentPath == "animated_comic") {
        lv_obj_set_style_bg_image_src(parent, nullptr, 0);
        cbdos::ui::AnimatedWallpaper::getInstance().setStyle(cbdos::ui::AnimatedWallpaper::Style::ComicDrive);
        cbdos::ui::AnimatedWallpaper::getInstance().init(parent);
    } else if (currentPath == "animated_fireflies") {
        lv_obj_set_style_bg_image_src(parent, nullptr, 0);
        cbdos::ui::AnimatedWallpaper::getInstance().setStyle(cbdos::ui::AnimatedWallpaper::Style::Fireflies);
        cbdos::ui::AnimatedWallpaper::getInstance().init(parent);
    } else if (currentPath == "animated_touch") {
        lv_obj_set_style_bg_image_src(parent, nullptr, 0);
        cbdos::ui::AnimatedWallpaper::getInstance().setStyle(cbdos::ui::AnimatedWallpaper::Style::TouchSwarm);
        cbdos::ui::AnimatedWallpaper::getInstance().init(parent);
    } else if (currentPath == "animated_synthwave") {
        lv_obj_set_style_bg_image_src(parent, nullptr, 0);
        cbdos::ui::AnimatedWallpaper::getInstance().setStyle(cbdos::ui::AnimatedWallpaper::Style::Synthwave80s);
        cbdos::ui::AnimatedWallpaper::getInstance().init(parent);
    } else if (currentPath == "animated_matrix") {
        lv_obj_set_style_bg_image_src(parent, nullptr, 0);
        cbdos::ui::AnimatedWallpaper::getInstance().setStyle(cbdos::ui::AnimatedWallpaper::Style::MatrixRain);
        cbdos::ui::AnimatedWallpaper::getInstance().init(parent);
    } else if (hasCustomWallpaper && customDrawBuf) {
        cbdos::ui::AnimatedWallpaper::getInstance().destroy();
        lv_obj_set_style_bg_image_src(parent, customDrawBuf, 0);
        lv_obj_set_style_bg_image_opa(parent, LV_OPA_COVER, 0);
    } else {
        lv_obj_set_style_bg_image_src(parent, nullptr, 0);
#if defined(CONFIG_CBDOS_PROFILE_RED)
        cbdos::ui::AnimatedWallpaper::getInstance().setStyle(cbdos::ui::AnimatedWallpaper::Style::MatrixRain);
#else
        cbdos::ui::AnimatedWallpaper::getInstance().setStyle(cbdos::ui::AnimatedWallpaper::Style::Constellation);
#endif
        cbdos::ui::AnimatedWallpaper::getInstance().init(parent);
    }

    lv_obj_invalidate(parent);
}

void WallpaperManager::setAnimatedMode(lv_obj_t* parent, const std::string& mode) {
    currentPath = mode.empty() ? "animated_constellation" : mode;
    hasCustomWallpaper = false;
    auto* backend = cbdos::persistence::getBackend();
    if (backend && backend->begin("wallpaper", false)) {
        backend->setBool("custom", false);
        backend->setString("path", currentPath);
        backend->end();
    }
    lv_obj_t* target = parent ? parent : m_parent;
    if (target && lv_obj_is_valid(target)) {
        applyWallpaper(target);
    }
}

bool WallpaperManager::setWallpaper(const std::string& path) {
    WallpaperFitOptions defaultOpts;
    return setWallpaper(path, defaultOpts);
}

bool WallpaperManager::setWallpaper(const std::string& path, const WallpaperFitOptions& options) {
    if (path.rfind("animated", 0) == 0) {
        setAnimatedMode(m_parent, path);
        return true;
    }
    if (path == "default" || path.empty()) {
        restoreDefault();
        return true;
    }

    uint32_t targetW = 0;
    uint32_t targetH = 0;
    getTargetResolution(targetW, targetH);

    if (!ensureBufferAllocated(targetW, targetH)) {
        return false;
    }

    uint16_t* dst = reinterpret_cast<uint16_t*>(customDrawBuf->data);
    if (!decodeFileFitted(path, dst, targetW, targetH, options, nullptr, nullptr, customDrawBuf->header.stride)) {
        CBD_LOG_E(TAG, "ERROR: No se pudo decodificar/adaptar %s a %ux%u",
                  path.c_str(),
                  static_cast<unsigned>(targetW),
                  static_cast<unsigned>(targetH));
        return false;
    }

    // Volcar cache L2 -> PSRAM para coherencia DMA/PPA antes de mostrar o guardar
    lv_draw_buf_flush_cache(customDrawBuf, nullptr);

    // Guardar copia adaptada con cabecera WPB1:
    // - Si la MicroSD esta montada, escribir SOLO en SD (evita deshabilitar cache de Flash y parpadeos MIPI-DSI).
    // - Si no hay MicroSD, usar Flash interna SPIFFS.
    bool savedCache = false;
    if (cbdos::storage::isSdMounted()) {
        cbdos::storage::makeDir(SD_WALLPAPER_DIR);
        savedCache = saveToCacheFile(SD_WALLPAPER_PATH, targetW, targetH);
    } else {
        savedCache = saveToCacheFile(FLASH_WALLPAPER_PATH, targetW, targetH);
    }

    if (!savedCache) {
        CBD_LOG_W(TAG, "No se pudo guardar cache del fondo; se intentara re-decodificar desde '%s' al reiniciar",
                  path.c_str());
    }

    hasCustomWallpaper = true;
    currentPath = path;

    auto* backend = cbdos::persistence::getBackend();
    if (backend && backend->begin("wallpaper", false)) {
        backend->setBool("custom", true);
        backend->setString("path", currentPath);
        backend->setUChar("fit_mode", static_cast<uint8_t>(options.mode));
        backend->setFloat("fit_zoom", options.zoom);
        backend->setFloat("fit_panx", options.panX);
        backend->setFloat("fit_pany", options.panY);
        backend->end();
    }

    if (m_parent && lv_obj_is_valid(m_parent)) {
        applyWallpaper(m_parent);
    }

    return true;
}

void WallpaperManager::restoreDefault() {
    hasCustomWallpaper = false;
#if defined(CONFIG_CBDOS_PROFILE_RED)
    currentPath = "animated_matrix";
#else
    currentPath = "animated_constellation";
#endif
    if (cbdos::storage::isSdMounted()) {
        std::remove(SD_WALLPAPER_PATH);
    }
    if (cbdos::storage::fileExists(FLASH_WALLPAPER_PATH)) {
        std::remove(FLASH_WALLPAPER_PATH);
    }

    auto* backend = cbdos::persistence::getBackend();
    if (backend && backend->begin("wallpaper", false)) {
        backend->setBool("custom", false);
        backend->setString("path", currentPath);
        backend->end();
    }
    if (m_parent && lv_obj_is_valid(m_parent)) {
        applyWallpaper(m_parent);
    }
}

std::vector<std::string> WallpaperManager::getAvailableWallpapers() {
    std::vector<std::string> list;
    if (!cbdos::storage::isSdMounted()) {
        return list;
    }

    const auto entries = cbdos::storage::listDir("/sdcard/wallpapers");
    for (const auto& entry : entries) {
        if (entry.isDirectory || entry.isDeleted || entry.name.empty()) {
            continue;
        }
        const std::string lower = toLowerCopy(entry.name);
        if (isSupportedExtension(lower)) {
            list.push_back("A:/wallpapers/" + entry.name);
        }
    }
    return list;
}

bool WallpaperManager::hasSavedFlashWallpaper() const {
    if (cbdos::storage::isSdMounted() && isValidCacheFile(SD_WALLPAPER_PATH)) {
        return true;
    }
    return isValidCacheFile(FLASH_WALLPAPER_PATH);
}

bool WallpaperManager::applySavedFlashWallpaper() {
    const char* loadedPath = nullptr;
    if (cbdos::storage::isSdMounted() && loadFromCacheFile(SD_WALLPAPER_PATH)) {
        loadedPath = SD_WALLPAPER_PATH;
    } else if (loadFromFlash()) {
        loadedPath = FLASH_WALLPAPER_PATH;
    } else {
        return false;
    }

    currentPath = loadedPath;
    auto* backend = cbdos::persistence::getBackend();
    if (backend && backend->begin("wallpaper", false)) {
        backend->setBool("custom", true);
        backend->setString("path", currentPath);
        backend->end();
    }

    if (m_parent && lv_obj_is_valid(m_parent)) {
        applyWallpaper(m_parent);
    }
    return true;
}
