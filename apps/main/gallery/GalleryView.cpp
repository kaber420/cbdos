#include "GalleryView.hpp"
#include "UIManager.hpp"
#include "UiMetrics.hpp"
#include "WallpaperManager.h"
#include "themes/DefaultTheme.h"
#include "cbdos/storage.hpp"
#include <src/misc/cache/instance/lv_image_cache.h>
#if __has_include(<src/image/lv_image_decoder_private.h>)
#include <src/image/lv_image_decoder_private.h>
#elif __has_include(<src/draw/lv_image_decoder_private.h>)
#include <src/draw/lv_image_decoder_private.h>
#endif
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sys/stat.h>

namespace cbdos {
namespace ui {

namespace {

std::string toLowerStr(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

const char* detectFormatLabel(const std::string& path) {
    std::string lower = toLowerStr(path);
    if (lower.length() >= 4 && lower.substr(lower.length() - 4) == ".gif") return "GIF";
    if (lower.length() >= 4 && lower.substr(lower.length() - 4) == ".png") return "PNG";
    if (lower.length() >= 4 && lower.substr(lower.length() - 4) == ".bmp") return "BMP";
    if (lower.length() >= 4 && lower.substr(lower.length() - 4) == ".jpg") return "JPEG";
    if (lower.length() >= 5 && lower.substr(lower.length() - 5) == ".jpeg") return "JPEG";
    return "Imagen";
}

lv_obj_t* createToolButton(lv_obj_t* parent, const char* symbol, int32_t size,
                           lv_event_cb_t cb, void* userData,
                           lv_obj_t** outLabel = nullptr,
                           lv_color_t iconColor = lv_color_hex(0xF1F5F9)) {
    lv_obj_t* btn = lv_button_create(parent);
    lv_obj_set_size(btn, size, size);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x1E2230), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_80, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x2F3549), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_40, LV_STATE_DISABLED);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(0x3B4259), 0);
    lv_obj_set_style_radius(btn, 10, 0);
    lv_obj_set_style_pad_all(btn, 0, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    DefaultTheme::disableScroll(btn);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, userData);

    lv_obj_t* lbl = lv_label_create(btn);
    lv_label_set_text(lbl, symbol);
    lv_obj_set_style_text_color(lbl, iconColor, 0);
    lv_obj_set_style_text_color(lbl, lv_color_hex(0x64748B), LV_STATE_DISABLED);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    lv_obj_center(lbl);
    lv_obj_remove_flag(lbl, LV_OBJ_FLAG_CLICKABLE);

    if (outLabel) *outLabel = lbl;
    return btn;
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

void copyScaledBandToFitted(const lv_draw_buf_t* decoded,
                            const lv_area_t& decodedArea,
                            lv_draw_buf_t* dst,
                            uint32_t srcW,
                            uint32_t srcH,
                            uint32_t dstW,
                            uint32_t dstH) {
    if (!decoded || !decoded->data || !dst || !dst->data) return;
    if (srcW == 0 || srcH == 0 || dstW == 0 || dstH == 0) return;

    const lv_color_format_t fmt = static_cast<lv_color_format_t>(decoded->header.cf);
    if (fmt != LV_COLOR_FORMAT_RGB565 &&
        fmt != LV_COLOR_FORMAT_RGB888 &&
        fmt != LV_COLOR_FORMAT_ARGB8888 &&
        fmt != LV_COLOR_FORMAT_XRGB8888) {
        return;
    }

    const int32_t decW = decodedArea.x2 - decodedArea.x1 + 1;
    const int32_t decH = decodedArea.y2 - decodedArea.y1 + 1;
    if (decW <= 0 || decH <= 0) return;

    const uint32_t srcStride = decoded->header.stride;
    const uint32_t dstStride = dst->header.stride;

    for (uint32_t dy = 0; dy < dstH; ++dy) {
        int32_t sy = static_cast<int32_t>((static_cast<uint64_t>(dy) * srcH) / dstH);
        if (sy < decodedArea.y1 || sy > decodedArea.y2) continue;

        int32_t localY = sy - decodedArea.y1;
        if (localY < 0 || localY >= static_cast<int32_t>(decoded->header.h)) continue;

        const uint8_t* srcRow = decoded->data + static_cast<size_t>(localY) * srcStride;
        uint16_t* dstRow = reinterpret_cast<uint16_t*>(dst->data + static_cast<size_t>(dy) * dstStride);

        for (uint32_t dx = 0; dx < dstW; ++dx) {
            int32_t sx = static_cast<int32_t>((static_cast<uint64_t>(dx) * srcW) / dstW);
            if (sx < decodedArea.x1 || sx > decodedArea.x2) continue;

            int32_t localX = sx - decodedArea.x1;
            if (localX < 0 || localX >= static_cast<int32_t>(decoded->header.w)) continue;

            dstRow[dx] = readPixelAsRgb565(srcRow, localX, fmt);
        }
    }
}

} // namespace

GalleryView::GalleryView(const std::string& imagePath, const std::string& imageName)
    : BaseView("Visor", ViewMode::Solid) {
    GalleryMediaItem single;
    single.id = "0";
    single.name = imageName;
    single.path = imagePath;
    normalizeItemPaths(single);
    struct stat st{};
    if (!single.sdPath.empty() && ::stat(single.sdPath.c_str(), &st) == 0 && st.st_size > 0) {
        single.sizeBytes = static_cast<size_t>(st.st_size);
    }

    std::string lower = toLowerStr(single.path);
    single.isGif = (lower.length() >= 4 && lower.substr(lower.length() - 4) == ".gif");
    single.icon = single.isGif ? LV_SYMBOL_PLAY : LV_SYMBOL_IMAGE;

    m_items.push_back(std::move(single));
    m_currentIndex = 0;
}

GalleryView::GalleryView(std::vector<GalleryMediaItem> items,
                         int startIndex,
                         std::function<void()> onListChanged)
    : BaseView("Visor", ViewMode::Solid),
      m_items(std::move(items)),
      m_onListChanged(std::move(onListChanged)) {
    for (auto& item : m_items) {
        normalizeItemPaths(item);
    }
    if (!m_items.empty()) {
        if (startIndex < 0) startIndex = 0;
        if (startIndex >= static_cast<int>(m_items.size())) {
            startIndex = static_cast<int>(m_items.size()) - 1;
        }
        m_currentIndex = startIndex;
    } else {
        m_currentIndex = 0;
    }
}

void GalleryView::normalizeItemPaths(GalleryMediaItem& item) {
    // Normalizar ruta LVGL ("A:/...")
    if (!item.path.empty()) {
        if (item.path.rfind("A:", 0) != 0 && item.path.rfind("a:", 0) != 0) {
            if (item.path.rfind("/sdcard/", 0) == 0) {
                item.path = "A:/" + item.path.substr(8);
            } else if (item.path.rfind("/", 0) == 0) {
                item.path = "A:" + item.path;
            } else {
                item.path = "A:/" + item.path;
            }
        }
    }

    // Normalizar ruta SD real ("/sdcard/...")
    if (item.sdPath.empty() && !item.path.empty()) {
        if (item.path.rfind("A:/", 0) == 0 || item.path.rfind("a:/", 0) == 0) {
            item.sdPath = "/sdcard/" + item.path.substr(3);
        } else if (item.path.rfind("A:", 0) == 0 || item.path.rfind("a:", 0) == 0) {
            item.sdPath = "/sdcard/" + item.path.substr(2);
        } else {
            item.sdPath = item.path;
        }
    }

    // Deducir carpeta si no venía rellena
    if (item.folder.empty() && !item.sdPath.empty()) {
        const std::string prefix = "/sdcard/";
        std::string rel = (item.sdPath.rfind(prefix, 0) == 0)
                              ? item.sdPath.substr(prefix.length())
                              : item.sdPath;
        size_t slash = rel.rfind('/');
        if (slash != std::string::npos && slash > 0) {
            item.folder = rel.substr(0, slash);
        } else {
            item.folder = "Raiz";
        }
    }

    // Deducir nombre si estaba vacío
    if (item.name.empty() && !item.sdPath.empty()) {
        size_t slash = item.sdPath.rfind('/');
        item.name = (slash != std::string::npos) ? item.sdPath.substr(slash + 1) : item.sdPath;
    }
}

const std::string& GalleryView::getImagePath() const {
    if (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_items.size())) {
        return m_items[m_currentIndex].path;
    }
    return m_emptyStr;
}

const std::string& GalleryView::getImageName() const {
    if (m_currentIndex >= 0 && m_currentIndex < static_cast<int>(m_items.size())) {
        return m_items[m_currentIndex].name;
    }
    return m_emptyStr;
}

bool GalleryView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    m_hudVisible = true;
    m_zoomMode = ZoomMode::Fit;
    m_rotationDeg = 0;

    // 1. Configurar HeaderBar acoplada al visor
    UIManager::getInstance().getHeaderBar().showWifi(false);
    UIManager::getInstance().getHeaderBar().clearRightAction();
    UIManager::getInstance().getHeaderBar().showBackButton(true, []() {
        UIManager::getInstance().popView();
    });

    // 2. Contenedor raíz con fondo negro puro
    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_align(m_container, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_bg_color(m_container, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 0, 0);
    DefaultTheme::disableScroll(m_container);

    // 3. Área de visualización (viewport) con tap para inmersión y swipe
    m_viewport = lv_obj_create(m_container);
    lv_obj_set_size(m_viewport, LV_PCT(100), LV_PCT(100));
    lv_obj_align(m_viewport, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_bg_color(m_viewport, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_viewport, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m_viewport, 0, 0);
    lv_obj_set_style_pad_all(m_viewport, 0, 0);
    lv_obj_add_flag(m_viewport, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(m_viewport, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_add_event_cb(m_viewport, viewportClickCb, LV_EVENT_SHORT_CLICKED, this);
    lv_obj_add_event_cb(m_viewport, viewportGestureCb, LV_EVENT_GESTURE, this);

    // Widget de imagen estática (reutilizable)
    m_imgObj = lv_image_create(m_viewport);
    lv_obj_add_flag(m_imgObj, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(m_imgObj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_center(m_imgObj);

    // Mensaje de error honesto si el archivo no se puede decodificar
    m_errorLbl = lv_label_create(m_viewport);
    lv_label_set_text(m_errorLbl, "");
    lv_obj_set_style_text_color(m_errorLbl, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(m_errorLbl, &lv_font_montserrat_12, 0);
    lv_obj_center(m_errorLbl);
    lv_obj_add_flag(m_errorLbl, LV_OBJ_FLAG_HIDDEN);

    // 4. Barra flotante inferior de acciones
    buildToolbar();

    lv_obj_update_layout(m_container);
    renderCurrentItem();

    return true;
}

void GalleryView::buildToolbar() {
    auto metrics = UiMetrics::current();
    bool hasMultiple = (m_items.size() > 1);
    int32_t btnSize = metrics.isCompact() ? 32 : 38;
    int32_t gap = metrics.isCompact() ? 4 : 6;

    m_toolbar = lv_obj_create(m_container);
    lv_obj_set_size(m_toolbar, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_max_width(m_toolbar, metrics.width - 16, 0);
    lv_obj_align(m_toolbar, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_set_style_bg_color(m_toolbar, lv_color_hex(0x12151E), 0);
    lv_obj_set_style_bg_opa(m_toolbar, LV_OPA_90, 0);
    lv_obj_set_style_border_width(m_toolbar, 1, 0);
    lv_obj_set_style_border_color(m_toolbar, lv_color_hex(0x334155), 0);
    lv_obj_set_style_radius(m_toolbar, 16, 0);
    lv_obj_set_style_pad_hor(m_toolbar, 8, 0);
    lv_obj_set_style_pad_ver(m_toolbar, 6, 0);
    lv_obj_set_style_pad_column(m_toolbar, gap, 0);
    lv_obj_set_flex_flow(m_toolbar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_toolbar, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scroll_dir(m_toolbar, LV_DIR_HOR);
    lv_obj_set_scrollbar_mode(m_toolbar, LV_SCROLLBAR_MODE_OFF);

    if (hasMultiple) {
        m_prevBtn = createToolButton(m_toolbar, LV_SYMBOL_LEFT, btnSize, prevBtnCb, this,
                                     nullptr, DefaultTheme::getPrimaryAccent());
    }

    m_zoomBtn = createToolButton(m_toolbar, "Fit", btnSize, zoomBtnCb, this, &m_zoomLbl);
    m_rotateBtn = createToolButton(m_toolbar, LV_SYMBOL_REFRESH, btnSize, rotateBtnCb, this);

    if (hasMultiple) {
        m_slideshowBtn = createToolButton(m_toolbar, LV_SYMBOL_PLAY, btnSize, slideshowBtnCb, this,
                                          &m_slideshowLbl, DefaultTheme::getPrimaryAccent());
    }

    m_infoBtn = createToolButton(m_toolbar, LV_SYMBOL_LIST, btnSize, infoBtnCb, this);
    m_wallpaperBtn = createToolButton(m_toolbar, LV_SYMBOL_IMAGE, btnSize, wallpaperBtnCb, this,
                                      nullptr, DefaultTheme::getSecondaryAccent());
    m_deleteBtn = createToolButton(m_toolbar, LV_SYMBOL_TRASH, btnSize, deleteBtnCb, this,
                                   nullptr, lv_color_hex(0xF87171));

    if (hasMultiple) {
        m_nextBtn = createToolButton(m_toolbar, LV_SYMBOL_RIGHT, btnSize, nextBtnCb, this,
                                     nullptr, DefaultTheme::getPrimaryAccent());
    }
}

void GalleryView::destroyGifWidget() {
#if LV_USE_GIF
    if (m_gifObj && lv_obj_is_valid(m_gifObj)) {
        lv_obj_delete(m_gifObj);
    }
#endif
    m_gifObj = nullptr;
}

void GalleryView::destroyFittedBuf() {
    if (m_imgObj && lv_obj_is_valid(m_imgObj) && m_fittedBuf) {
        lv_image_set_src(m_imgObj, nullptr);
    }
    if (m_fittedBuf) {
        lv_draw_buf_destroy(m_fittedBuf);
        m_fittedBuf = nullptr;
    }
    m_fittedPath.clear();
    m_fittedW = 0;
    m_fittedH = 0;
}

bool GalleryView::tryPrepareFittedBuffer(const std::string& path, uint32_t targetW, uint32_t targetH) {
    if (path.empty() || targetW == 0 || targetH == 0) return false;

    if (m_fittedBuf && m_fittedPath == path && m_fittedW == targetW && m_fittedH == targetH) {
        return true;
    }

    destroyFittedBuf();

    lv_image_decoder_dsc_t dsc{};
    if (lv_image_decoder_open(&dsc, path.c_str(), nullptr) != LV_RESULT_OK) {
        return false;
    }

    const int32_t srcW = dsc.header.w;
    const int32_t srcH = dsc.header.h;
    if (srcW <= 0 || srcH <= 0) {
        lv_image_decoder_close(&dsc);
        return false;
    }

    lv_draw_buf_t* fitted = lv_draw_buf_create(targetW, targetH, LV_COLOR_FORMAT_RGB565, 0);
    if (!fitted) {
        lv_image_decoder_close(&dsc);
        return false;
    }
    lv_draw_buf_clear(fitted, nullptr);

    if (dsc.decoded && dsc.decoded->data) {
        lv_area_t fullDecoded{0, 0, srcW - 1, srcH - 1};
        copyScaledBandToFitted(dsc.decoded, fullDecoded, fitted,
                               static_cast<uint32_t>(srcW), static_cast<uint32_t>(srcH),
                               targetW, targetH);
    } else {
        lv_area_t fullArea{0, 0, srcW - 1, srcH - 1};
        lv_area_t decodedArea{LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN};
        int maxIters = srcH + 64;
        while (maxIters-- > 0) {
            lv_result_t res = lv_image_decoder_get_area(&dsc, &fullArea, &decodedArea);
            if (res != LV_RESULT_OK || !dsc.decoded || !dsc.decoded->data) {
                break;
            }
            if (decodedArea.y2 < decodedArea.y1 || decodedArea.x2 < decodedArea.x1) {
                break;
            }
            copyScaledBandToFitted(dsc.decoded, decodedArea, fitted,
                                   static_cast<uint32_t>(srcW), static_cast<uint32_t>(srcH),
                                   targetW, targetH);
        }
    }

    lv_image_decoder_close(&dsc);
    lv_draw_buf_flush_cache(fitted, nullptr);

    m_fittedBuf = fitted;
    m_fittedPath = path;
    m_fittedW = targetW;
    m_fittedH = targetH;
    return true;
}

void GalleryView::renderCurrentItem() {
    if (!m_viewport || !lv_obj_is_valid(m_viewport)) return;

    destroyGifWidget();
    destroyFittedBuf();
    if (m_imgObj) lv_obj_add_flag(m_imgObj, LV_OBJ_FLAG_HIDDEN);
    if (m_errorLbl) lv_obj_add_flag(m_errorLbl, LV_OBJ_FLAG_HIDDEN);

    if (m_items.empty()) {
        if (m_errorLbl) {
            lv_label_set_text(m_errorLbl, "Sin imagen para mostrar");
            lv_obj_remove_flag(m_errorLbl, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }

    if (m_currentIndex < 0) m_currentIndex = 0;
    if (m_currentIndex >= static_cast<int>(m_items.size())) {
        m_currentIndex = static_cast<int>(m_items.size()) - 1;
    }

    const GalleryMediaItem& item = m_items[m_currentIndex];
    m_imgWidth = 0;
    m_imgHeight = 0;
    m_zoomMode = ZoomMode::Fit;
    m_rotationDeg = 0;

    // Resetear scroll al centro
    lv_obj_scroll_to(m_viewport, 0, 0, LV_ANIM_OFF);

    if (item.path.empty()) {
        if (m_errorLbl) {
            lv_label_set_text(m_errorLbl, "Ruta de archivo invalida");
            lv_obj_remove_flag(m_errorLbl, LV_OBJ_FLAG_HIDDEN);
        }
        updateHeaderAndToolbarState();
        return;
    }

#if LV_USE_GIF
    if (item.isGif) {
        m_gifObj = lv_gif_create(m_viewport);
        if (m_gifObj) {
            lv_obj_remove_flag(m_gifObj, LV_OBJ_FLAG_CLICKABLE);
            lv_gif_set_src(m_gifObj, item.path.c_str());
            lv_obj_center(m_gifObj);
        }
        lv_obj_remove_flag(m_viewport, LV_OBJ_FLAG_SCROLLABLE);
    } else
#endif
    if (m_imgObj) {
        lv_image_header_t header{};
        if (lv_image_decoder_get_info(item.path.c_str(), &header) == LV_RESULT_OK) {
            m_imgWidth = header.w;
            m_imgHeight = header.h;
        }

        lv_image_set_src(m_imgObj, item.path.c_str());
        lv_obj_remove_flag(m_imgObj, LV_OBJ_FLAG_HIDDEN);
        applyTransform();
    }

    updateHeaderAndToolbarState();
}

void GalleryView::applyTransform() {
    if (!m_imgObj || !m_viewport || m_items.empty()) return;
    if (m_items[m_currentIndex].isGif) return;

    int32_t vpW = lv_obj_get_content_width(m_viewport);
    int32_t vpH = lv_obj_get_content_height(m_viewport);
    if (vpW <= 0 || vpH <= 0) {
        auto metrics = UiMetrics::current();
        vpW = metrics.width;
        vpH = metrics.height - (m_hudVisible ? 44 : 0);
        if (vpW < 100) vpW = 100;
        if (vpH < 100) vpH = 100;
    }

    bool swapped = (m_rotationDeg == 90 || m_rotationDeg == 270);
    uint32_t effW = swapped ? m_imgHeight : m_imgWidth;
    uint32_t effH = swapped ? m_imgWidth : m_imgHeight;

    uint32_t scale = 256u;
    if (m_zoomMode == ZoomMode::Fit) {
        if (effW > 0 && effH > 0) {
            uint32_t scaleW = (static_cast<uint32_t>(vpW) * 256u) / effW;
            uint32_t scaleH = (static_cast<uint32_t>(vpH) * 256u) / effH;
            scale = std::min(scaleW, scaleH);
            if (scale > 256u) scale = 256u; // No pixelar imágenes pequeñas por defecto
            if (scale < 16u) scale = 16u;
        }
        lv_obj_remove_flag(m_viewport, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_scroll_to(m_viewport, 0, 0, LV_ANIM_OFF);
    } else {
        switch (m_zoomMode) {
            case ZoomMode::Zoom100: scale = 256u; break;
            case ZoomMode::Zoom150: scale = 384u; break;
            case ZoomMode::Zoom200: scale = 512u; break;
            default: scale = 256u; break;
        }
        lv_obj_add_flag(m_viewport, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(m_viewport, LV_DIR_ALL);
        lv_obj_set_scrollbar_mode(m_viewport, LV_SCROLLBAR_MODE_AUTO);
    }

    const std::string& srcPath = m_items[m_currentIndex].path;
    if (m_zoomMode == ZoomMode::Fit && m_rotationDeg == 0 && scale < 256u && m_imgWidth > 0 && m_imgHeight > 0) {
        uint32_t targetW = std::max<uint32_t>(1u, (m_imgWidth * scale) / 256u);
        uint32_t targetH = std::max<uint32_t>(1u, (m_imgHeight * scale) / 256u);
        if (targetW <= static_cast<uint32_t>(vpW) && targetH <= static_cast<uint32_t>(vpH) &&
            tryPrepareFittedBuffer(srcPath, targetW, targetH)) {
            lv_image_set_src(m_imgObj, m_fittedBuf);
            lv_image_set_rotation(m_imgObj, 0);
            lv_image_set_scale(m_imgObj, 256u);
            lv_obj_center(m_imgObj);
            return;
        }
    }

    lv_image_set_src(m_imgObj, srcPath.c_str());
    lv_image_set_rotation(m_imgObj, m_rotationDeg * 10);
    lv_image_set_scale(m_imgObj, scale);
    lv_obj_center(m_imgObj);
}

void GalleryView::updateHeaderAndToolbarState() {
    if (m_items.empty()) return;

    const GalleryMediaItem& item = m_items[m_currentIndex];

    // Título en HeaderBar: "[i/N] nombre" cuando hay múltiples ítems
    if (m_items.size() > 1) {
        char titleBuf[160];
        snprintf(titleBuf, sizeof(titleBuf), "[%d/%d] %s",
                 m_currentIndex + 1,
                 static_cast<int>(m_items.size()),
                 item.name.c_str());
        UIManager::getInstance().getHeaderBar().setTitle(titleBuf);
    } else {
        UIManager::getInstance().getHeaderBar().setTitle(item.name.c_str());
    }

    // Etiqueta de zoom actual
    if (m_zoomLbl && lv_obj_is_valid(m_zoomLbl)) {
        switch (m_zoomMode) {
            case ZoomMode::Fit:     lv_label_set_text(m_zoomLbl, "Fit"); break;
            case ZoomMode::Zoom100: lv_label_set_text(m_zoomLbl, "1x");  break;
            case ZoomMode::Zoom150: lv_label_set_text(m_zoomLbl, "1.5"); break;
            case ZoomMode::Zoom200: lv_label_set_text(m_zoomLbl, "2x");  break;
        }
    }

    // Deshabilitar zoom, rotación y wallpaper en GIFs
    if (m_zoomBtn) {
        if (item.isGif) lv_obj_add_state(m_zoomBtn, LV_STATE_DISABLED);
        else lv_obj_remove_state(m_zoomBtn, LV_STATE_DISABLED);
    }
    if (m_rotateBtn) {
        if (item.isGif) lv_obj_add_state(m_rotateBtn, LV_STATE_DISABLED);
        else lv_obj_remove_state(m_rotateBtn, LV_STATE_DISABLED);
    }
    if (m_wallpaperBtn) {
        if (item.isGif) lv_obj_add_state(m_wallpaperBtn, LV_STATE_DISABLED);
        else lv_obj_remove_state(m_wallpaperBtn, LV_STATE_DISABLED);
    }

    // Estado de slideshow
    if (m_slideshowLbl && lv_obj_is_valid(m_slideshowLbl)) {
        lv_label_set_text(m_slideshowLbl, m_slideshowActive ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    }

    // Ocultar/mostrar botones prev/next si el conteo cambió (ej. tras borrar)
    bool hasMultiple = (m_items.size() > 1);
    if (m_prevBtn) {
        if (hasMultiple) lv_obj_remove_flag(m_prevBtn, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(m_prevBtn, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_nextBtn) {
        if (hasMultiple) lv_obj_remove_flag(m_nextBtn, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(m_nextBtn, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_slideshowBtn) {
        if (hasMultiple) lv_obj_remove_flag(m_slideshowBtn, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(m_slideshowBtn, LV_OBJ_FLAG_HIDDEN);
    }
}

void GalleryView::setHudVisible(bool visible) {
    if (m_hudVisible == visible) return;
    m_hudVisible = visible;

    if (m_hudVisible) {
        UIManager::getInstance().applyViewMode(ViewMode::Solid);
        if (m_toolbar && lv_obj_is_valid(m_toolbar)) {
            lv_obj_remove_flag(m_toolbar, LV_OBJ_FLAG_HIDDEN);
        }
    } else {
        UIManager::getInstance().applyViewMode(ViewMode::Immersive);
        if (m_toolbar && lv_obj_is_valid(m_toolbar)) {
            lv_obj_add_flag(m_toolbar, LV_OBJ_FLAG_HIDDEN);
        }
    }

    if (m_zoomMode == ZoomMode::Fit) {
        lv_obj_update_layout(m_container);
        applyTransform();
    }
}

void GalleryView::navigateDelta(int delta) {
    if (m_items.size() <= 1) return;
    int count = static_cast<int>(m_items.size());
    int next = (m_currentIndex + delta) % count;
    if (next < 0) next += count;
    m_currentIndex = next;
    renderCurrentItem();
}

void GalleryView::stopSlideshow() {
    m_slideshowActive = false;
    if (m_slideshowTimer) {
        lv_timer_delete(m_slideshowTimer);
        m_slideshowTimer = nullptr;
    }
    if (m_slideshowLbl && lv_obj_is_valid(m_slideshowLbl)) {
        lv_label_set_text(m_slideshowLbl, LV_SYMBOL_PLAY);
    }
}

void GalleryView::toggleSlideshow() {
    if (m_items.size() <= 1) return;

    if (m_slideshowActive) {
        stopSlideshow();
        UIManager::showToast("Presentacion pausada", 1500);
    } else {
        m_slideshowActive = true;
        m_slideshowTimer = lv_timer_create(slideshowTimerCb, 3500, this);
        if (m_slideshowLbl && lv_obj_is_valid(m_slideshowLbl)) {
            lv_label_set_text(m_slideshowLbl, LV_SYMBOL_PAUSE);
        }
        UIManager::showToast("Presentacion iniciada (3.5s)", 1800);
    }
}

void GalleryView::closeModal() {
    if (m_modalBackdrop && lv_obj_is_valid(m_modalBackdrop)) {
        lv_obj_delete(m_modalBackdrop);
    }
    m_modalBackdrop = nullptr;
}

void GalleryView::showInfoModal() {
    if (m_items.empty()) return;
    stopSlideshow();
    closeModal();

    const GalleryMediaItem& item = m_items[m_currentIndex];
    auto metrics = UiMetrics::current();

    m_modalBackdrop = lv_obj_create(m_container);
    lv_obj_set_size(m_modalBackdrop, LV_PCT(100), LV_PCT(100));
    lv_obj_align(m_modalBackdrop, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(m_modalBackdrop, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_modalBackdrop, LV_OPA_70, 0);
    lv_obj_set_style_border_width(m_modalBackdrop, 0, 0);
    lv_obj_set_style_pad_all(m_modalBackdrop, 0, 0);
    DefaultTheme::disableScroll(m_modalBackdrop);
    lv_obj_add_flag(m_modalBackdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(m_modalBackdrop, modalCloseCb, LV_EVENT_CLICKED, this);

    lv_obj_t* card = lv_obj_create(m_modalBackdrop);
    applyAdaptiveModalSize(card, metrics, 400, 340);
    lv_obj_center(card);
    DefaultTheme::applyRaisedCard(card, 16);
    lv_obj_set_style_pad_all(card, 16, 0);
    lv_obj_set_style_pad_row(card, 8, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    DefaultTheme::disableScroll(card);
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* title = lv_label_create(card);
    lv_label_set_text(title, "Detalles del archivo");
    lv_obj_set_style_text_color(title, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);

    char resBuf[48];
    if (m_imgWidth > 0 && m_imgHeight > 0) {
        snprintf(resBuf, sizeof(resBuf), "%u x %u px",
                 static_cast<unsigned>(m_imgWidth), static_cast<unsigned>(m_imgHeight));
    } else {
        snprintf(resBuf, sizeof(resBuf), "No disponible");
    }

    std::string bodyText =
        "Nombre: " + item.name + "\n"
        "Carpeta: " + item.folder + "\n"
        "Ruta SD: " + item.sdPath + "\n"
        "Formato: " + std::string(detectFormatLabel(item.path)) + "\n"
        "Tamano: " + GalleryListView::formatFileSize(item.sizeBytes) + "\n"
        "Resolucion: " + std::string(resBuf);

    lv_obj_t* body = lv_label_create(card);
    lv_label_set_text(body, bodyText.c_str());
    lv_obj_set_width(body, LV_PCT(100));
    lv_obj_set_style_text_color(body, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(body, &lv_font_montserrat_12, 0);
    lv_label_set_long_mode(body, LV_LABEL_LONG_WRAP);

    lv_obj_t* closeBtn = lv_button_create(card);
    lv_obj_set_width(closeBtn, LV_PCT(100));
    lv_obj_set_height(closeBtn, 36);
    DefaultTheme::applyButton(closeBtn, 10);
    lv_obj_add_event_cb(closeBtn, modalCloseCb, LV_EVENT_CLICKED, this);
    lv_obj_t* closeLbl = lv_label_create(closeBtn);
    lv_label_set_text(closeLbl, "Cerrar");
    lv_obj_set_style_text_color(closeLbl, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(closeLbl, &lv_font_montserrat_12, 0);
    lv_obj_center(closeLbl);
}

void GalleryView::showDeleteConfirmModal() {
    if (m_items.empty()) return;
    stopSlideshow();
    closeModal();

    const GalleryMediaItem& item = m_items[m_currentIndex];
    auto metrics = UiMetrics::current();

    m_modalBackdrop = lv_obj_create(m_container);
    lv_obj_set_size(m_modalBackdrop, LV_PCT(100), LV_PCT(100));
    lv_obj_align(m_modalBackdrop, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(m_modalBackdrop, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_modalBackdrop, LV_OPA_70, 0);
    lv_obj_set_style_border_width(m_modalBackdrop, 0, 0);
    lv_obj_set_style_pad_all(m_modalBackdrop, 0, 0);
    DefaultTheme::disableScroll(m_modalBackdrop);
    lv_obj_add_flag(m_modalBackdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(m_modalBackdrop, modalCloseCb, LV_EVENT_CLICKED, this);

    lv_obj_t* card = lv_obj_create(m_modalBackdrop);
    applyAdaptiveModalSize(card, metrics, 360, 220);
    lv_obj_center(card);
    DefaultTheme::applyRaisedCard(card, 16);
    lv_obj_set_style_pad_all(card, 16, 0);
    lv_obj_set_style_pad_row(card, 10, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(card);
    lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* title = lv_label_create(card);
    lv_label_set_text(title, "Eliminar archivo?");
    lv_obj_set_style_text_color(title, lv_color_hex(0xF87171), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);

    lv_obj_t* msg = lv_label_create(card);
    lv_label_set_text(msg, item.name.c_str());
    lv_obj_set_width(msg, LV_PCT(100));
    lv_obj_set_style_text_align(msg, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(msg, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(msg, &lv_font_montserrat_12, 0);
    lv_label_set_long_mode(msg, LV_LABEL_LONG_DOT);

    lv_obj_t* btnRow = lv_obj_create(card);
    lv_obj_set_width(btnRow, LV_PCT(100));
    lv_obj_set_height(btnRow, 38);
    lv_obj_set_style_bg_opa(btnRow, 0, 0);
    lv_obj_set_style_border_width(btnRow, 0, 0);
    lv_obj_set_style_pad_all(btnRow, 0, 0);
    lv_obj_set_style_pad_column(btnRow, 10, 0);
    lv_obj_set_flex_flow(btnRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btnRow, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(btnRow);

    lv_obj_t* cancelBtn = lv_button_create(btnRow);
    lv_obj_set_flex_grow(cancelBtn, 1);
    lv_obj_set_height(cancelBtn, 36);
    DefaultTheme::applyButton(cancelBtn, 10);
    lv_obj_add_event_cb(cancelBtn, modalCloseCb, LV_EVENT_CLICKED, this);
    lv_obj_t* cancelLbl = lv_label_create(cancelBtn);
    lv_label_set_text(cancelLbl, "Cancelar");
    lv_obj_set_style_text_color(cancelLbl, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(cancelLbl, &lv_font_montserrat_12, 0);
    lv_obj_center(cancelLbl);

    lv_obj_t* delBtn = lv_button_create(btnRow);
    lv_obj_set_flex_grow(delBtn, 1);
    lv_obj_set_height(delBtn, 36);
    lv_obj_set_style_bg_color(delBtn, lv_color_hex(0xB91C1C), 0);
    lv_obj_set_style_radius(delBtn, 10, 0);
    lv_obj_set_style_border_width(delBtn, 0, 0);
    lv_obj_add_event_cb(delBtn, modalConfirmDeleteCb, LV_EVENT_CLICKED, this);
    lv_obj_t* delLbl = lv_label_create(delBtn);
    lv_label_set_text(delLbl, "Eliminar");
    lv_obj_set_style_text_color(delLbl, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(delLbl, &lv_font_montserrat_12, 0);
    lv_obj_center(delLbl);
}

void GalleryView::performDeleteCurrentItem() {
    closeModal();
    if (m_items.empty()) return;

    GalleryMediaItem target = m_items[m_currentIndex];
    destroyGifWidget();

    bool ok = cbdos::storage::deleteFile(target.sdPath.c_str());
    if (!ok) {
        UIManager::showToast("No se pudo eliminar el archivo", 2500);
        renderCurrentItem();
        return;
    }

    if (!target.path.empty()) {
        lv_image_cache_drop(target.path.c_str());
    }

    m_items.erase(m_items.begin() + m_currentIndex);
    if (m_onListChanged) {
        m_onListChanged();
    }

    UIManager::showToast("Archivo eliminado", 2000);

    if (m_items.empty()) {
        UIManager::getInstance().popView();
        return;
    }

    if (m_currentIndex >= static_cast<int>(m_items.size())) {
        m_currentIndex = static_cast<int>(m_items.size()) - 1;
    }
    renderCurrentItem();
}

void GalleryView::applyAsWallpaper() {
    if (m_items.empty()) return;
    const GalleryMediaItem& item = m_items[m_currentIndex];
    if (item.isGif) {
        UIManager::showToast("Los GIF no se pueden usar como fondo", 2200);
        return;
    }

    bool ok = WallpaperManager::getInstance().setWallpaper(item.path);
    if (ok) {
        UIManager::showToast("Fondo de pantalla actualizado", 2200);
    } else {
        UIManager::showToast("Formato/tamano no compatible como fondo", 2800);
    }
}

void GalleryView::onDestroy() {
    stopSlideshow();
    closeModal();
    destroyGifWidget();
    destroyFittedBuf();

    if (!m_hudVisible) {
        m_hudVisible = true;
        UIManager::getInstance().applyViewMode(ViewMode::Solid);
    }
    UIManager::getInstance().getHeaderBar().showWifi(true);

    m_viewport = nullptr;
    m_imgObj = nullptr;
    m_errorLbl = nullptr;
    m_toolbar = nullptr;
    m_prevBtn = nullptr;
    m_nextBtn = nullptr;
    m_zoomBtn = nullptr;
    m_zoomLbl = nullptr;
    m_rotateBtn = nullptr;
    m_slideshowBtn = nullptr;
    m_slideshowLbl = nullptr;
    m_infoBtn = nullptr;
    m_wallpaperBtn = nullptr;
    m_deleteBtn = nullptr;

    BaseView::onDestroy();
}

void GalleryView::onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) {
    (void)theme;
    (void)palette;
    if (m_container && lv_obj_is_valid(m_container)) {
        lv_obj_set_style_bg_color(m_container, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
    }
}

// ────────────────────────────────────────────────────────────────
//  Callbacks de eventos
// ────────────────────────────────────────────────────────────────
void GalleryView::viewportClickCb(lv_event_t* e) {
    GalleryView* self = static_cast<GalleryView*>(lv_event_get_user_data(e));
    if (!self || self->m_modalBackdrop) return;
    self->setHudVisible(!self->m_hudVisible);
}

void GalleryView::viewportGestureCb(lv_event_t* e) {
    GalleryView* self = static_cast<GalleryView*>(lv_event_get_user_data(e));
    if (!self || self->m_modalBackdrop) return;
    // No interferir con el paneo cuando la imagen está ampliada
    if (self->m_zoomMode != ZoomMode::Fit || self->m_items.size() <= 1) return;

    lv_indev_t* indev = lv_indev_active();
    if (!indev) return;

    lv_dir_t dir = lv_indev_get_gesture_dir(indev);
    if (dir == LV_DIR_LEFT) {
        self->navigateDelta(1);
    } else if (dir == LV_DIR_RIGHT) {
        self->navigateDelta(-1);
    }
}

void GalleryView::prevBtnCb(lv_event_t* e) {
    GalleryView* self = static_cast<GalleryView*>(lv_event_get_user_data(e));
    if (self) self->navigateDelta(-1);
}

void GalleryView::nextBtnCb(lv_event_t* e) {
    GalleryView* self = static_cast<GalleryView*>(lv_event_get_user_data(e));
    if (self) self->navigateDelta(1);
}

void GalleryView::zoomBtnCb(lv_event_t* e) {
    GalleryView* self = static_cast<GalleryView*>(lv_event_get_user_data(e));
    if (!self || self->m_items.empty() || self->m_items[self->m_currentIndex].isGif) return;

    switch (self->m_zoomMode) {
        case ZoomMode::Fit:     self->m_zoomMode = ZoomMode::Zoom100; break;
        case ZoomMode::Zoom100: self->m_zoomMode = ZoomMode::Zoom150; break;
        case ZoomMode::Zoom150: self->m_zoomMode = ZoomMode::Zoom200; break;
        case ZoomMode::Zoom200: self->m_zoomMode = ZoomMode::Fit;     break;
    }

    self->applyTransform();
    self->updateHeaderAndToolbarState();
}

void GalleryView::rotateBtnCb(lv_event_t* e) {
    GalleryView* self = static_cast<GalleryView*>(lv_event_get_user_data(e));
    if (!self || self->m_items.empty() || self->m_items[self->m_currentIndex].isGif) return;

    self->m_rotationDeg = (self->m_rotationDeg + 90) % 360;
    self->applyTransform();
}

void GalleryView::slideshowBtnCb(lv_event_t* e) {
    GalleryView* self = static_cast<GalleryView*>(lv_event_get_user_data(e));
    if (self) self->toggleSlideshow();
}

void GalleryView::infoBtnCb(lv_event_t* e) {
    GalleryView* self = static_cast<GalleryView*>(lv_event_get_user_data(e));
    if (self) self->showInfoModal();
}

void GalleryView::wallpaperBtnCb(lv_event_t* e) {
    GalleryView* self = static_cast<GalleryView*>(lv_event_get_user_data(e));
    if (self) self->applyAsWallpaper();
}

void GalleryView::deleteBtnCb(lv_event_t* e) {
    GalleryView* self = static_cast<GalleryView*>(lv_event_get_user_data(e));
    if (self) self->showDeleteConfirmModal();
}

void GalleryView::modalCloseCb(lv_event_t* e) {
    GalleryView* self = static_cast<GalleryView*>(lv_event_get_user_data(e));
    if (self) self->closeModal();
}

void GalleryView::modalConfirmDeleteCb(lv_event_t* e) {
    GalleryView* self = static_cast<GalleryView*>(lv_event_get_user_data(e));
    if (self) self->performDeleteCurrentItem();
}

void GalleryView::slideshowTimerCb(lv_timer_t* t) {
    GalleryView* self = static_cast<GalleryView*>(lv_timer_get_user_data(t));
    if (self && self->m_slideshowActive && !self->m_modalBackdrop) {
        self->navigateDelta(1);
    }
}

} // namespace ui
} // namespace cbdos
