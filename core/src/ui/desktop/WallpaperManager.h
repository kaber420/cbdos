#ifndef WALLPAPER_MANAGER_H
#define WALLPAPER_MANAGER_H

#include <lvgl.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

enum class WallpaperFitMode : uint8_t {
    Cover   = 0, // Escala proporcionalmente llenando toda la pantalla y recorta el sobrante
    Contain = 1, // Escala proporcionalmente para que quepa entera y rellena con fondo negro
    Stretch = 2  // Estira a ancho x alto de pantalla
};

struct WallpaperFitOptions {
    WallpaperFitMode mode = WallpaperFitMode::Cover;
    float zoom = 1.0f;          // 1.0f .. 4.0f (solo aplica en Cover)
    float panX = 0.0f;          // -1.0f (izq) .. 0.0f (centro) .. +1.0f (der)
    float panY = 0.0f;          // -1.0f (arriba) .. 0.0f (centro) .. +1.0f (abajo)
    uint16_t bgRgb565 = 0x0000; // Color de relleno para Contain (negro)
};

struct WallpaperDecodedImage {
    uint16_t* pixels = nullptr; // Buffer RGB565 en PSRAM (liberar con freeDecodedImage)
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t origWidth = 0;
    uint32_t origHeight = 0;
};

class WallpaperManager {
public:
    static WallpaperManager& getInstance() {
        static WallpaperManager instance;
        return instance;
    }

    void init();
    void applyWallpaper(lv_obj_t* parent);
    bool setWallpaper(const std::string& path);
    bool setWallpaper(const std::string& path, const WallpaperFitOptions& options);
    void restoreDefault();
    std::string getCurrentWallpaper() const { return currentPath; }
    bool isCustom() const { return hasCustomWallpaper; }
    bool isAnimated() const {
        return currentPath.rfind("animated", 0) == 0;
    }
    void setAnimatedMode(lv_obj_t* parent, const std::string& mode = "animated_constellation");
    bool hasSavedFlashWallpaper() const;
    bool applySavedFlashWallpaper();
    std::vector<std::string> getAvailableWallpapers();

    static std::string normalizeLvglPath(const std::string& path);
    static void getTargetResolution(uint32_t& outW, uint32_t& outH);
    static bool decodeImageCapped(const std::string& path, uint32_t maxDim, WallpaperDecodedImage& out);
    static void freeDecodedImage(WallpaperDecodedImage& img);
    static void renderFittedFromRgb565(const uint16_t* src, uint32_t srcW, uint32_t srcH,
                                       uint16_t* dst, uint32_t dstW, uint32_t dstH,
                                       const WallpaperFitOptions& options);

private:
    WallpaperManager();
    ~WallpaperManager();

    bool ensureBufferAllocated(uint32_t width, uint32_t height);
    bool loadFromFlash();
    bool loadFromCacheFile(const char* cachePath);
    bool saveToCacheFile(const char* cachePath, uint32_t targetW, uint32_t targetH);
    void persistFitOptions(const WallpaperFitOptions& options);
    WallpaperFitOptions loadFitOptions() const;

    std::string currentPath;
    bool hasCustomWallpaper;
    lv_draw_buf_t* customDrawBuf = nullptr;
    uint32_t customWidth = 0;
    uint32_t customHeight = 0;
    lv_obj_t* m_parent = nullptr;
};

#endif // WALLPAPER_MANAGER_H
