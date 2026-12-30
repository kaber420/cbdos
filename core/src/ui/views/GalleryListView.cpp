#include "GalleryListView.hpp"
#include "GalleryView.hpp"
#include "../UIManager.hpp"
#include "../UiMetrics.hpp"
#include "../themes/DefaultTheme.h"
#include "cbdos/storage.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>

#if __has_include(<src/image/lv_image_decoder_private.h>)
#include <src/image/lv_image_decoder_private.h>
#elif __has_include(<src/draw/lv_image_decoder_private.h>)
#include <src/draw/lv_image_decoder_private.h>
#endif
#include <src/misc/cache/instance/lv_image_cache.h>

namespace cbdos {
namespace ui {

namespace {

std::string toLowerCopy(const std::string& input) {
    std::string out = input;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

const char* sortModeLabel(GalleryListView::SortMode mode) {
    return (mode == GalleryListView::SortMode::SizeDesc) ? "Tam" : "A-Z";
}

inline uint16_t packRgb565(uint8_t r, uint8_t g, uint8_t b) {
    return static_cast<uint16_t>(((r & 0xF8u) << 8) | ((g & 0xFCu) << 3) | (b >> 3));
}

inline uint16_t samplePixelAsRgb565(const uint8_t* rowPtr, int32_t localX, lv_color_format_t cf) {
    switch (cf) {
        case LV_COLOR_FORMAT_RGB565: {
            uint16_t px;
            std::memcpy(&px, rowPtr + localX * 2, sizeof(px));
            return px;
        }
        case LV_COLOR_FORMAT_RGB888: {
            const uint8_t* p = rowPtr + localX * 3; // LVGL 9: B, G, R
            return packRgb565(p[2], p[1], p[0]);
        }
        case LV_COLOR_FORMAT_ARGB8888:
        case LV_COLOR_FORMAT_XRGB8888: {
            const uint8_t* p = rowPtr + localX * 4; // LVGL 9: B, G, R, A/X
            return packRgb565(p[2], p[1], p[0]);
        }
        default:
            return 0x18E4; // Gris azulado oscuro neutro para formatos no soportados
    }
}

void copyScaledBandToThumb(const lv_draw_buf_t* srcBuf,
                           int32_t bufOriginX,
                           int32_t bufOriginY,
                           const lv_area_t& decodedArea,
                           lv_draw_buf_t* thumbBuf,
                           uint32_t thumbSize,
                           int32_t cropX,
                           int32_t cropY,
                           int32_t cropSize) {
    if (!srcBuf || !srcBuf->data || !thumbBuf || !thumbBuf->data) return;
    if (cropSize <= 0 || thumbSize == 0) return;

    const lv_color_format_t cf = static_cast<lv_color_format_t>(srcBuf->header.cf);
    const uint32_t srcStride = srcBuf->header.stride;
    const uint32_t dstStride = thumbBuf->header.stride;

    const int32_t cropEndX = cropX + cropSize;
    const int32_t cropEndY = cropY + cropSize;

    // Intersección entre la banda decodificada y el recorte cuadrado centrado
    if (decodedArea.x2 < cropX || decodedArea.x1 >= cropEndX ||
        decodedArea.y2 < cropY || decodedArea.y1 >= cropEndY) {
        return;
    }

    int32_t interY1 = std::max<int32_t>(decodedArea.y1, cropY);
    int32_t interY2 = std::min<int32_t>(decodedArea.y2, cropEndY - 1);

    // Rango de filas destino que mapean dentro de [interY1, interY2]
    int32_t dstY1 = static_cast<int32_t>((static_cast<int64_t>(interY1 - cropY) * thumbSize) / cropSize);
    int32_t dstY2 = static_cast<int32_t>((static_cast<int64_t>(interY2 - cropY) * thumbSize) / cropSize) + 1;
    if (dstY1 < 0) dstY1 = 0;
    if (dstY2 >= static_cast<int32_t>(thumbSize)) dstY2 = static_cast<int32_t>(thumbSize) - 1;

    for (int32_t dy = dstY1; dy <= dstY2; ++dy) {
        int32_t srcY = cropY + static_cast<int32_t>((static_cast<int64_t>(dy) * cropSize) / thumbSize);
        if (srcY < decodedArea.y1 || srcY > decodedArea.y2) continue;

        int32_t localY = srcY - bufOriginY;
        if (localY < 0 || localY >= static_cast<int32_t>(srcBuf->header.h)) continue;

        const uint8_t* srcRow = srcBuf->data + static_cast<size_t>(localY) * srcStride;
        uint16_t* dstRow = reinterpret_cast<uint16_t*>(thumbBuf->data + static_cast<size_t>(dy) * dstStride);

        for (uint32_t dx = 0; dx < thumbSize; ++dx) {
            int32_t srcX = cropX + static_cast<int32_t>((static_cast<int64_t>(dx) * cropSize) / thumbSize);
            if (srcX < decodedArea.x1 || srcX > decodedArea.x2) continue;

            int32_t localX = srcX - bufOriginX;
            if (localX < 0 || localX >= static_cast<int32_t>(srcBuf->header.w)) continue;

            dstRow[dx] = samplePixelAsRgb565(srcRow, localX, cf);
        }
    }
}

} // namespace

GalleryListView::GalleryListView()
    : BaseView("Galeria", ViewMode::Solid) {
    auto metrics = UiMetrics::current();
    m_thumbSize = metrics.isCompact() ? 96u : 128u;
    m_maxCachedThumbs = metrics.isCompact() ? 16u : 48u;
}

std::string GalleryListView::formatFileSize(size_t bytes) {
    char buf[32];
    if (bytes >= 1024u * 1024u) {
        snprintf(buf, sizeof(buf), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    } else if (bytes >= 1024u) {
        snprintf(buf, sizeof(buf), "%u KB", static_cast<unsigned>(bytes / 1024u));
    } else {
        snprintf(buf, sizeof(buf), "%u B", static_cast<unsigned>(bytes));
    }
    return std::string(buf);
}

bool GalleryListView::isSystemOrHiddenName(const std::string& name) {
    if (name.empty() || name[0] == '.') {
        return true;
    }
    std::string lower = toLowerCopy(name);
    if (lower == "system volume information" ||
        lower == "$recycle.bin" ||
        lower == "found.000") {
        return true;
    }
    return false;
}

void GalleryListView::loadDataFromSD() {
    m_mediaItems.clear();

    auto checkAndAddFile = [this](const std::string& folderName,
                                  const cbdos::storage::FileEntry& entry,
                                  int& fileId) {
        if (isSystemOrHiddenName(entry.name)) return;

        std::string lowerName = toLowerCopy(entry.name);

        bool isGif = (lowerName.length() >= 4 && lowerName.substr(lowerName.length() - 4) == ".gif");
        bool isImg = (lowerName.length() >= 4 && (
            lowerName.substr(lowerName.length() - 4) == ".jpg" ||
            lowerName.substr(lowerName.length() - 4) == ".png" ||
            lowerName.substr(lowerName.length() - 4) == ".bmp"
        )) || (lowerName.length() >= 5 && lowerName.substr(lowerName.length() - 5) == ".jpeg");

        if (!isGif && !isImg) return;

        std::string lvglPath;
        std::string sdPath;
        if (folderName == "Raiz" || folderName == "sdcard") {
            lvglPath = "A:/" + entry.name;
            sdPath = "/sdcard/" + entry.name;
        } else {
            lvglPath = "A:/" + folderName + "/" + entry.name;
            sdPath = "/sdcard/" + folderName + "/" + entry.name;
        }

        m_mediaItems.emplace_back(
            std::to_string(fileId++),
            entry.name,
            folderName,
            lvglPath,
            sdPath,
            entry.size,
            isGif,
            isGif ? LV_SYMBOL_PLAY : LV_SYMBOL_IMAGE
        );
    };

    int fileId = 1;

    // 1. Escanear raíz de MicroSD
    auto rootEntries = cbdos::storage::listDir("/sdcard");
    for (const auto& entry : rootEntries) {
        if (isSystemOrHiddenName(entry.name)) continue;

        if (!entry.isDirectory) {
            checkAndAddFile("Raiz", entry, fileId);
        } else {
            // 2. Escanear subcarpetas de primer nivel (ej: /DCIM, /camera, /fotos, /wallpapers)
            std::string subDirPath = std::string("/sdcard/") + entry.name;
            auto subEntries = cbdos::storage::listDir(subDirPath.c_str());
            for (const auto& subEntry : subEntries) {
                if (!subEntry.isDirectory) {
                    checkAndAddFile(entry.name, subEntry, fileId);
                }
            }
        }
    }

    sortMediaItems();
    buildAlbums();

    // Si el álbum abierto dejó de existir tras refrescar, volver a la vista de álbumes
    if (!m_activeAlbum.empty()) {
        bool exists = false;
        for (const auto& album : m_albums) {
            if (album.name == m_activeAlbum) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            m_activeAlbum.clear();
        }
    }

    buildVisibleIndices();
    printf("[Galeria] MicroSD escaneada. Medios: %d, Albumes: %d\n",
           static_cast<int>(m_mediaItems.size()),
           static_cast<int>(m_albums.size()));
}

void GalleryListView::sortMediaItems() {
    std::sort(m_mediaItems.begin(), m_mediaItems.end(),
              [this](const GalleryMediaItem& a, const GalleryMediaItem& b) {
                  std::string aName = toLowerCopy(a.name);
                  std::string bName = toLowerCopy(b.name);
                  if (m_sortMode == SortMode::SizeDesc) {
                      if (a.sizeBytes != b.sizeBytes) return a.sizeBytes > b.sizeBytes;
                      return aName < bName;
                  }
                  return aName < bName;
              });
}

void GalleryListView::buildAlbums() {
    m_albums.clear();
    std::map<std::string, GalleryAlbum> byFolder;

    for (const auto& item : m_mediaItems) {
        auto& album = byFolder[item.folder];
        if (album.name.empty()) {
            album.name = item.folder;
        }
        album.itemCount++;
        if (item.isGif) {
            album.gifCount++;
        }
        // Priorizar la primera imagen estática como portada del álbum
        if (!item.isGif && (album.coverPath.empty() || album.coverIsGif)) {
            album.coverPath = item.path;
            album.coverIsGif = false;
        } else if (album.coverPath.empty()) {
            album.coverPath = item.path;
            album.coverIsGif = item.isGif;
        }
    }

    m_albums.reserve(byFolder.size());
    for (auto& kv : byFolder) {
        m_albums.push_back(std::move(kv.second));
    }
}

void GalleryListView::buildVisibleIndices() {
    m_visibleIndices.clear();
    m_visibleIndices.reserve(m_mediaItems.size());

    for (size_t i = 0; i < m_mediaItems.size(); ++i) {
        if (m_activeAlbum.empty() || m_mediaItems[i].folder == m_activeAlbum) {
            m_visibleIndices.push_back(static_cast<int>(i));
        }
    }
}

void GalleryListView::updateHeaderBar() {
    auto& header = UIManager::getInstance().getHeaderBar();
    header.showWifi(false);
    header.setRightAction(LV_SYMBOL_REFRESH, [this]() {
        this->refreshGallery();
    });

    if (!m_activeAlbum.empty()) {
        header.setTitle(m_activeAlbum.c_str());
        header.showBackButton(true, [this]() {
            this->exitAlbum();
        });
    } else {
        header.setTitle("Galeria");
        header.showBackButton(true, []() {
            UIManager::getInstance().popView();
        });
    }
}

bool GalleryListView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    auto metrics = UiMetrics::current();
    m_thumbSize = metrics.isCompact() ? 96u : 128u;
    m_maxCachedThumbs = metrics.isCompact() ? 16u : 48u;

    if (m_mediaItems.empty()) {
        loadDataFromSD();
    } else {
        buildAlbums();
        buildVisibleIndices();
    }

    updateHeaderBar();

    // Contenedor raíz limpio
    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    DefaultTheme::disableScroll(m_container);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_container, 8, 0);
    lv_obj_set_style_pad_row(m_container, 8, 0);

    // Barra superior fija: [ Fotos | Albumes ]  ...  [ conteo ] [ A-Z/Tam ]
    m_topBar = lv_obj_create(m_container);
    lv_obj_set_width(m_topBar, LV_PCT(100));
    lv_obj_set_height(m_topBar, 40);
    lv_obj_set_style_bg_opa(m_topBar, 0, 0);
    lv_obj_set_style_border_width(m_topBar, 0, 0);
    lv_obj_set_style_pad_all(m_topBar, 0, 0);
    lv_obj_set_flex_flow(m_topBar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_topBar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(m_topBar);

    // Selector segmentado fijo de 2 pestañas (Fotos | Albumes)
    m_tabGroup = lv_obj_create(m_topBar);
    lv_obj_set_size(m_tabGroup, LV_SIZE_CONTENT, 36);
    DefaultTheme::applySunkenCard(m_tabGroup, 12);
    lv_obj_set_style_pad_all(m_tabGroup, 3, 0);
    lv_obj_set_style_pad_column(m_tabGroup, 3, 0);
    lv_obj_set_flex_flow(m_tabGroup, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_tabGroup, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(m_tabGroup);

    m_tabPhotosBtn = lv_button_create(m_tabGroup);
    lv_obj_set_height(m_tabPhotosBtn, 30);
    lv_obj_set_style_pad_hor(m_tabPhotosBtn, metrics.isCompact() ? 10 : 16, 0);
    lv_obj_set_style_radius(m_tabPhotosBtn, 9, 0);
    lv_obj_set_style_shadow_width(m_tabPhotosBtn, 0, 0);
    lv_obj_set_style_border_width(m_tabPhotosBtn, 0, 0);
    lv_obj_add_event_cb(m_tabPhotosBtn, tabPhotosBtnCb, LV_EVENT_CLICKED, this);
    m_tabPhotosLbl = lv_label_create(m_tabPhotosBtn);
    lv_label_set_text(m_tabPhotosLbl, "Fotos");
    lv_obj_set_style_text_font(m_tabPhotosLbl, &lv_font_montserrat_12, 0);
    lv_obj_center(m_tabPhotosLbl);
    lv_obj_remove_flag(m_tabPhotosLbl, LV_OBJ_FLAG_CLICKABLE);

    m_tabAlbumsBtn = lv_button_create(m_tabGroup);
    lv_obj_set_height(m_tabAlbumsBtn, 30);
    lv_obj_set_style_pad_hor(m_tabAlbumsBtn, metrics.isCompact() ? 10 : 16, 0);
    lv_obj_set_style_radius(m_tabAlbumsBtn, 9, 0);
    lv_obj_set_style_shadow_width(m_tabAlbumsBtn, 0, 0);
    lv_obj_set_style_border_width(m_tabAlbumsBtn, 0, 0);
    lv_obj_add_event_cb(m_tabAlbumsBtn, tabAlbumsBtnCb, LV_EVENT_CLICKED, this);
    m_tabAlbumsLbl = lv_label_create(m_tabAlbumsBtn);
    lv_label_set_text(m_tabAlbumsLbl, "Albumes");
    lv_obj_set_style_text_font(m_tabAlbumsLbl, &lv_font_montserrat_12, 0);
    lv_obj_center(m_tabAlbumsLbl);
    lv_obj_remove_flag(m_tabAlbumsLbl, LV_OBJ_FLAG_CLICKABLE);

    // Indicador textual mostrado solo cuando estamos dentro de un álbum
    m_albumInfoLbl = lv_label_create(m_topBar);
    lv_label_set_text(m_albumInfoLbl, "");
    lv_obj_set_style_text_color(m_albumInfoLbl, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(m_albumInfoLbl, &lv_font_montserrat_12, 0);
    lv_obj_add_flag(m_albumInfoLbl, LV_OBJ_FLAG_HIDDEN);

    // Controles derechos compactos (conteo + orden)
    m_rightControls = lv_obj_create(m_topBar);
    lv_obj_set_size(m_rightControls, LV_SIZE_CONTENT, 36);
    lv_obj_set_style_bg_opa(m_rightControls, 0, 0);
    lv_obj_set_style_border_width(m_rightControls, 0, 0);
    lv_obj_set_style_pad_all(m_rightControls, 0, 0);
    lv_obj_set_style_pad_column(m_rightControls, 8, 0);
    lv_obj_set_flex_flow(m_rightControls, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_rightControls, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(m_rightControls);

    m_countLbl = lv_label_create(m_rightControls);
    lv_label_set_text(m_countLbl, "0");
    lv_obj_set_style_text_color(m_countLbl, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(m_countLbl, &lv_font_montserrat_12, 0);

    m_sortBtn = lv_button_create(m_rightControls);
    lv_obj_set_height(m_sortBtn, 32);
    lv_obj_set_style_pad_hor(m_sortBtn, 10, 0);
    DefaultTheme::applyButton(m_sortBtn, 10);
    lv_obj_add_event_cb(m_sortBtn, sortToggleBtnCb, LV_EVENT_CLICKED, this);
    m_sortBtnLbl = lv_label_create(m_sortBtn);
    lv_label_set_text(m_sortBtnLbl, sortModeLabel(m_sortMode));
    lv_obj_set_style_text_color(m_sortBtnLbl, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(m_sortBtnLbl, &lv_font_montserrat_12, 0);
    lv_obj_center(m_sortBtnLbl);
    lv_obj_remove_flag(m_sortBtnLbl, LV_OBJ_FLAG_CLICKABLE);

    // Contenedor de cuadrícula scrollable
    m_gridContainer = lv_obj_create(m_container);
    lv_obj_set_width(m_gridContainer, LV_PCT(100));
    lv_obj_set_flex_grow(m_gridContainer, 1);
    lv_obj_set_style_bg_opa(m_gridContainer, 0, 0);
    lv_obj_set_style_border_width(m_gridContainer, 0, 0);
    lv_obj_set_style_pad_all(m_gridContainer, 2, 0);
    lv_obj_add_flag(m_gridContainer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(m_gridContainer, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(m_gridContainer, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_flex_flow(m_gridContainer, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(m_gridContainer, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_update_layout(m_container);
    renderTopBar();
    renderContent();

    return true;
}

void GalleryListView::onShow() {
    BaseView::onShow();
    updateHeaderBar();

    if (m_needsRefresh) {
        m_needsRefresh = false;
        refreshGallery();
    }
}

void GalleryListView::onHide() {
    stopThumbLoader();
    BaseView::onHide();
}

void GalleryListView::onDestroy() {
    stopThumbLoader();
    clearThumbCache();

    UIManager::getInstance().getHeaderBar().showWifi(true);

    m_topBar = nullptr;
    m_tabGroup = nullptr;
    m_tabPhotosBtn = nullptr;
    m_tabPhotosLbl = nullptr;
    m_tabAlbumsBtn = nullptr;
    m_tabAlbumsLbl = nullptr;
    m_albumInfoLbl = nullptr;
    m_rightControls = nullptr;
    m_countLbl = nullptr;
    m_sortBtn = nullptr;
    m_sortBtnLbl = nullptr;
    m_gridContainer = nullptr;

    BaseView::onDestroy();
}

void GalleryListView::renderTopBar() {
    if (!m_topBar || !lv_obj_is_valid(m_topBar)) return;

    const bool insideAlbum = !m_activeAlbum.empty();

    if (m_tabGroup) {
        if (insideAlbum) lv_obj_add_flag(m_tabGroup, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_remove_flag(m_tabGroup, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_albumInfoLbl) {
        if (insideAlbum) {
            lv_label_set_text_fmt(m_albumInfoLbl, "%d elementos", static_cast<int>(m_visibleIndices.size()));
            lv_obj_remove_flag(m_albumInfoLbl, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_albumInfoLbl, LV_OBJ_FLAG_HIDDEN);
        }
    }

    auto applyTabStyle = [](lv_obj_t* btn, lv_obj_t* lbl, bool active) {
        if (!btn || !lbl) return;
        if (active) {
            lv_obj_set_style_bg_color(btn, DefaultTheme::getPrimaryAccent(), 0);
            lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
            lv_obj_set_style_text_color(lbl, lv_color_hex(0x0D1117), 0);
        } else {
            lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
            lv_obj_set_style_text_color(lbl, DefaultTheme::getMutedTextColor(), 0);
        }
    };

    applyTabStyle(m_tabPhotosBtn, m_tabPhotosLbl, m_mainTab == MainTab::Photos);
    applyTabStyle(m_tabAlbumsBtn, m_tabAlbumsLbl, m_mainTab == MainTab::Albums);

    const bool showSort = (m_mainTab == MainTab::Photos) || insideAlbum;
    if (m_sortBtn) {
        if (showSort) lv_obj_remove_flag(m_sortBtn, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(m_sortBtn, LV_OBJ_FLAG_HIDDEN);
    }
    if (m_sortBtnLbl) {
        lv_label_set_text(m_sortBtnLbl, sortModeLabel(m_sortMode));
    }

    if (m_countLbl) {
        if (insideAlbum) {
            lv_label_set_text(m_countLbl, "");
        } else if (m_mainTab == MainTab::Albums) {
            lv_label_set_text_fmt(m_countLbl, "%d", static_cast<int>(m_albums.size()));
        } else {
            lv_label_set_text_fmt(m_countLbl, "%d", static_cast<int>(m_visibleIndices.size()));
        }
    }
}

void GalleryListView::renderContent() {
    if (!m_gridContainer || !lv_obj_is_valid(m_gridContainer)) return;

    stopThumbLoader();
    lv_obj_clean(m_gridContainer);
    lv_obj_scroll_to(m_gridContainer, 0, 0, LV_ANIM_OFF);

    if (m_mainTab == MainTab::Albums && m_activeAlbum.empty()) {
        renderAlbumsGrid();
    } else {
        renderPhotosGrid();
    }
}

void GalleryListView::renderEmptyState(const char* message) {
    lv_obj_t* box = lv_obj_create(m_gridContainer);
    lv_obj_set_width(box, LV_PCT(100));
    lv_obj_set_height(box, 160);
    DefaultTheme::applySunkenCard(box, 14);
    DefaultTheme::disableScroll(box);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(box, 10, 0);

    lv_obj_t* ico = lv_label_create(box);
    lv_label_set_text(ico, LV_SYMBOL_IMAGE);
    lv_obj_set_style_text_color(ico, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(ico, &lv_font_montserrat_24, 0);

    lv_obj_t* lbl = lv_label_create(box);
    lv_label_set_text(lbl, message);
    lv_obj_set_style_text_color(lbl, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
}

void GalleryListView::renderPhotosGrid() {
    if (m_visibleIndices.empty()) {
        renderEmptyState(m_mediaItems.empty()
                             ? "Sin imagenes en MicroSD"
                             : "Este album esta vacio");
        return;
    }

    auto metrics = UiMetrics::current();
    const int32_t cols = metrics.isWide() ? 5 : 3;
    const int32_t gap = metrics.isWide() ? 8 : 6;

    lv_obj_set_style_pad_column(m_gridContainer, gap, 0);
    lv_obj_set_style_pad_row(m_gridContainer, gap, 0);

    int32_t availW = lv_obj_get_content_width(m_gridContainer);
    if (availW <= 0) {
        availW = static_cast<int32_t>(metrics.width) - 24;
    }
    int32_t tilePx = (availW - (cols - 1) * gap) / cols;
    if (tilePx < 64) tilePx = 64;

    for (size_t pos = 0; pos < m_visibleIndices.size(); ++pos) {
        const auto& item = m_mediaItems[m_visibleIndices[pos]];

        lv_obj_t* tile = lv_obj_create(m_gridContainer);
        lv_obj_set_size(tile, tilePx, tilePx);
        lv_obj_set_style_bg_color(tile, lv_color_hex(0x1A1E2A), 0);
        lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(tile, 1, 0);
        lv_obj_set_style_border_color(tile, lv_color_hex(0x283044), 0);
        lv_obj_set_style_border_color(tile, DefaultTheme::getPrimaryAccent(), LV_STATE_PRESSED);
        lv_obj_set_style_radius(tile, 10, 0);
        lv_obj_set_style_pad_all(tile, 0, 0);
        lv_obj_set_style_clip_corner(tile, true, 0);
        DefaultTheme::disableScroll(tile);

        lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(tile, this);
        lv_obj_add_event_cb(tile, photoTileCb, LV_EVENT_CLICKED, (void*)(intptr_t)pos);

        if (item.isGif) {
            lv_obj_t* playIco = lv_label_create(tile);
            lv_label_set_text(playIco, LV_SYMBOL_PLAY);
            lv_obj_set_style_text_color(playIco, DefaultTheme::getSecondaryAccent(), 0);
            lv_obj_set_style_text_font(playIco, &lv_font_montserrat_24, 0);
            lv_obj_center(playIco);
            lv_obj_remove_flag(playIco, LV_OBJ_FLAG_CLICKABLE);

            lv_obj_t* badge = lv_obj_create(tile);
            lv_obj_set_size(badge, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
            lv_obj_set_style_bg_color(badge, lv_color_hex(0x000000), 0);
            lv_obj_set_style_bg_opa(badge, LV_OPA_70, 0);
            lv_obj_set_style_border_width(badge, 0, 0);
            lv_obj_set_style_radius(badge, 5, 0);
            lv_obj_set_style_pad_hor(badge, 5, 0);
            lv_obj_set_style_pad_ver(badge, 2, 0);
            lv_obj_align(badge, LV_ALIGN_BOTTOM_RIGHT, -5, -5);
            lv_obj_remove_flag(badge, LV_OBJ_FLAG_CLICKABLE);
            DefaultTheme::disableScroll(badge);

            lv_obj_t* badgeLbl = lv_label_create(badge);
            lv_label_set_text(badgeLbl, "GIF");
            lv_obj_set_style_text_color(badgeLbl, DefaultTheme::getTextColor(), 0);
            lv_obj_set_style_text_font(badgeLbl, &lv_font_montserrat_12, 0);
            lv_obj_remove_flag(badgeLbl, LV_OBJ_FLAG_CLICKABLE);
        } else {
            lv_obj_t* placeholder = lv_label_create(tile);
            lv_label_set_text(placeholder, LV_SYMBOL_IMAGE);
            lv_obj_set_style_text_color(placeholder, lv_color_hex(0x475569), 0);
#if defined(LV_FONT_MONTSERRAT_20) && LV_FONT_MONTSERRAT_20
            lv_obj_set_style_text_font(placeholder, &lv_font_montserrat_20, 0);
#else
            lv_obj_set_style_text_font(placeholder, &lv_font_montserrat_24, 0);
#endif
            lv_obj_center(placeholder);
            lv_obj_remove_flag(placeholder, LV_OBJ_FLAG_CLICKABLE);

            lv_obj_t* img = lv_image_create(tile);
            lv_obj_add_flag(img, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(img, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_center(img);

            enqueueThumb(item.path, img, placeholder, tilePx, tilePx);
        }
    }
}

void GalleryListView::renderAlbumsGrid() {
    if (m_albums.empty()) {
        renderEmptyState("Sin albumes en MicroSD");
        return;
    }

    auto metrics = UiMetrics::current();
    const int32_t cols = metrics.isWide() ? 4 : 2;
    const int32_t gap = metrics.isWide() ? 10 : 8;

    lv_obj_set_style_pad_column(m_gridContainer, gap, 0);
    lv_obj_set_style_pad_row(m_gridContainer, gap, 0);

    int32_t availW = lv_obj_get_content_width(m_gridContainer);
    if (availW <= 0) {
        availW = static_cast<int32_t>(metrics.width) - 24;
    }
    int32_t cardW = (availW - (cols - 1) * gap) / cols;
    if (cardW < 100) cardW = 100;
    int32_t coverH = (cardW * 3) / 4;
    int32_t cardH = coverH + 46;

    for (size_t i = 0; i < m_albums.size(); ++i) {
        const auto& album = m_albums[i];

        lv_obj_t* card = lv_obj_create(m_gridContainer);
        lv_obj_set_size(card, cardW, cardH);
        DefaultTheme::applyRaisedCard(card, 12);
        lv_obj_set_style_pad_all(card, 0, 0);
        lv_obj_set_style_clip_corner(card, true, 0);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        DefaultTheme::disableScroll(card);

        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(card, this);
        lv_obj_add_event_cb(card, albumCardCb, LV_EVENT_CLICKED, (void*)(intptr_t)i);

        // Portada del álbum
        lv_obj_t* coverBox = lv_obj_create(card);
        lv_obj_set_size(coverBox, LV_PCT(100), coverH);
        lv_obj_set_style_bg_color(coverBox, lv_color_hex(0x161B26), 0);
        lv_obj_set_style_bg_opa(coverBox, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(coverBox, 0, 0);
        lv_obj_set_style_radius(coverBox, 0, 0);
        lv_obj_set_style_pad_all(coverBox, 0, 0);
        lv_obj_set_style_clip_corner(coverBox, true, 0);
        DefaultTheme::disableScroll(coverBox);
        lv_obj_remove_flag(coverBox, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* placeholder = lv_label_create(coverBox);
        lv_label_set_text(placeholder, album.coverIsGif ? LV_SYMBOL_PLAY : LV_SYMBOL_DIRECTORY);
        lv_obj_set_style_text_color(placeholder,
                                    album.coverIsGif ? DefaultTheme::getSecondaryAccent() : DefaultTheme::getPrimaryAccent(),
                                    0);
        lv_obj_set_style_text_font(placeholder, &lv_font_montserrat_24, 0);
        lv_obj_center(placeholder);
        lv_obj_remove_flag(placeholder, LV_OBJ_FLAG_CLICKABLE);

        if (!album.coverPath.empty() && !album.coverIsGif) {
            lv_obj_t* coverImg = lv_image_create(coverBox);
            lv_obj_add_flag(coverImg, LV_OBJ_FLAG_HIDDEN);
            lv_obj_remove_flag(coverImg, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_center(coverImg);
            enqueueThumb(album.coverPath, coverImg, placeholder, cardW, coverH);
        }

        // Pie de tarjeta: nombre + conteo real
        lv_obj_t* footer = lv_obj_create(card);
        lv_obj_set_width(footer, LV_PCT(100));
        lv_obj_set_flex_grow(footer, 1);
        lv_obj_set_style_bg_opa(footer, 0, 0);
        lv_obj_set_style_border_width(footer, 0, 0);
        lv_obj_set_style_pad_hor(footer, 8, 0);
        lv_obj_set_style_pad_ver(footer, 4, 0);
        lv_obj_set_style_pad_row(footer, 1, 0);
        lv_obj_set_flex_flow(footer, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(footer, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        DefaultTheme::disableScroll(footer);
        lv_obj_remove_flag(footer, LV_OBJ_FLAG_CLICKABLE);

        lv_obj_t* nameLbl = lv_label_create(footer);
        lv_label_set_text(nameLbl, album.name.c_str());
        lv_obj_set_width(nameLbl, LV_PCT(100));
        lv_label_set_long_mode(nameLbl, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_color(nameLbl, DefaultTheme::getTextColor(), 0);
        lv_obj_set_style_text_font(nameLbl, &lv_font_montserrat_12, 0);
        lv_obj_remove_flag(nameLbl, LV_OBJ_FLAG_CLICKABLE);

        char countBuf[32];
        snprintf(countBuf, sizeof(countBuf),
                 album.itemCount == 1 ? "1 elemento" : "%u elementos",
                 static_cast<unsigned>(album.itemCount));
        lv_obj_t* countLbl = lv_label_create(footer);
        lv_label_set_text(countLbl, countBuf);
        lv_obj_set_style_text_color(countLbl, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(countLbl, &lv_font_montserrat_12, 0);
        lv_obj_remove_flag(countLbl, LV_OBJ_FLAG_CLICKABLE);
    }
}

// ────────────────────────────────────────────────────────────────
//  Motor progresivo de miniaturas (RGB565 en PSRAM / RAM)
// ────────────────────────────────────────────────────────────────
lv_draw_buf_t* GalleryListView::getCachedThumb(const std::string& lvglPath) {
    auto it = m_thumbCache.find(lvglPath);
    if (it == m_thumbCache.end()) return nullptr;

    // Actualizar LRU
    auto lruIt = std::find(m_thumbLru.begin(), m_thumbLru.end(), lvglPath);
    if (lruIt != m_thumbLru.end()) {
        m_thumbLru.erase(lruIt);
    }
    m_thumbLru.push_back(lvglPath);
    return it->second;
}

void GalleryListView::putCachedThumb(const std::string& lvglPath, lv_draw_buf_t* buf) {
    if (!buf) return;

    auto existing = m_thumbCache.find(lvglPath);
    if (existing != m_thumbCache.end()) {
        if (existing->second != buf) {
            lv_image_cache_drop(existing->second);
            lv_draw_buf_destroy(existing->second);
            existing->second = buf;
        }
        return;
    }

    while (m_thumbCache.size() >= m_maxCachedThumbs && !m_thumbLru.empty()) {
        std::string oldestKey = m_thumbLru.front();
        m_thumbLru.pop_front();
        auto oldIt = m_thumbCache.find(oldestKey);
        if (oldIt != m_thumbCache.end()) {
            if (oldIt->second) {
                lv_image_cache_drop(oldIt->second);
                lv_draw_buf_destroy(oldIt->second);
            }
            m_thumbCache.erase(oldIt);
        }
    }

    m_thumbCache[lvglPath] = buf;
    m_thumbLru.push_back(lvglPath);
}

void GalleryListView::clearThumbCache() {
    for (auto& kv : m_thumbCache) {
        if (kv.second) {
            lv_image_cache_drop(kv.second);
            lv_draw_buf_destroy(kv.second);
        }
    }
    m_thumbCache.clear();
    m_thumbLru.clear();
}

void GalleryListView::applyThumbToImage(lv_draw_buf_t* buf,
                                        lv_obj_t* imgObj,
                                        lv_obj_t* placeholderObj,
                                        int32_t targetW,
                                        int32_t targetH) {
    if (!buf || !imgObj || !lv_obj_is_valid(imgObj)) return;

    lv_image_set_src(imgObj, buf);

    // Escalar para cubrir completamente la celda cuadrada/rectangular ("cover")
    int32_t maxDim = std::max(targetW, targetH);
    uint32_t scale = (static_cast<uint32_t>(maxDim) * 256u) / m_thumbSize;
    if (scale < 16u) scale = 16u;
    if (scale > 1024u) scale = 1024u;

    lv_image_set_scale(imgObj, scale);
    lv_obj_center(imgObj);
    lv_obj_remove_flag(imgObj, LV_OBJ_FLAG_HIDDEN);

    if (placeholderObj && lv_obj_is_valid(placeholderObj)) {
        lv_obj_add_flag(placeholderObj, LV_OBJ_FLAG_HIDDEN);
    }
}

void GalleryListView::enqueueThumb(const std::string& lvglPath,
                                   lv_obj_t* imgObj,
                                   lv_obj_t* placeholderObj,
                                   int32_t targetW,
                                   int32_t targetH) {
    if (lvglPath.empty() || !imgObj) return;

    // Si ya está en caché, aplicarla al instante sin esperar al timer
    if (lv_draw_buf_t* cached = getCachedThumb(lvglPath)) {
        applyThumbToImage(cached, imgObj, placeholderObj, targetW, targetH);
        return;
    }

    m_thumbQueue.push_back(ThumbJob{lvglPath, imgObj, placeholderObj, targetW, targetH});
    ensureThumbTimer();
}

void GalleryListView::ensureThumbTimer() {
    if (m_thumbTimer || m_thumbQueue.empty()) return;
    m_thumbTimer = lv_timer_create(thumbTimerCb, 20, this);
}

void GalleryListView::stopThumbLoader() {
    if (m_thumbTimer) {
        lv_timer_delete(m_thumbTimer);
        m_thumbTimer = nullptr;
    }
    m_thumbQueue.clear();
}

lv_draw_buf_t* GalleryListView::generateSquareThumbnail(const std::string& lvglPath, uint32_t thumbSize) {
    lv_image_decoder_dsc_t dsc{};
    lv_image_decoder_args_t args{};
    args.no_cache = true;

    if (lv_image_decoder_open(&dsc, lvglPath.c_str(), &args) != LV_RESULT_OK) {
        return nullptr;
    }

    const int32_t srcW = static_cast<int32_t>(dsc.header.w);
    const int32_t srcH = static_cast<int32_t>(dsc.header.h);
    if (srcW <= 0 || srcH <= 0) {
        lv_image_decoder_close(&dsc);
        return nullptr;
    }

    const int32_t cropSize = std::min(srcW, srcH);
    const int32_t cropX = (srcW - cropSize) / 2;
    const int32_t cropY = (srcH - cropSize) / 2;

    lv_draw_buf_t* thumb = lv_draw_buf_create(thumbSize, thumbSize, LV_COLOR_FORMAT_RGB565, 0);
    if (!thumb) {
        lv_image_decoder_close(&dsc);
        return nullptr;
    }
    lv_draw_buf_clear(thumb, nullptr);

    if (dsc.decoded && dsc.decoded->data) {
        // Caso 1: decodificador entregó imagen completa (ej. PNG)
        lv_area_t fullDecoded{0, 0, srcW - 1, srcH - 1};
        copyScaledBandToThumb(dsc.decoded, 0, 0, fullDecoded,
                              thumb, thumbSize, cropX, cropY, cropSize);
    } else {
        // Caso 2: decodificador incremental por bandas (ej. TJPGD / BMP)
        lv_area_t fullArea{cropX, cropY, cropX + cropSize - 1, cropY + cropSize - 1};
        lv_area_t decodedArea{LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN, LV_COORD_MIN};

        int maxIters = cropSize + 64;
        while (maxIters-- > 0) {
            lv_result_t res = lv_image_decoder_get_area(&dsc, &fullArea, &decodedArea);
            if (res != LV_RESULT_OK || !dsc.decoded || !dsc.decoded->data) {
                break;
            }
            if (decodedArea.y2 < decodedArea.y1 || decodedArea.x2 < decodedArea.x1) {
                break;
            }
            copyScaledBandToThumb(dsc.decoded,
                                  decodedArea.x1, decodedArea.y1,
                                  decodedArea,
                                  thumb, thumbSize,
                                  cropX, cropY, cropSize);
        }
    }

    lv_image_decoder_close(&dsc);
    lv_draw_buf_flush_cache(thumb, nullptr);
    return thumb;
}

void GalleryListView::processNextThumbJob() {
    while (!m_thumbQueue.empty()) {
        ThumbJob job = std::move(m_thumbQueue.front());
        m_thumbQueue.pop_front();

        if (!job.imgObj || !lv_obj_is_valid(job.imgObj)) {
            continue;
        }

        lv_draw_buf_t* thumb = getCachedThumb(job.lvglPath);
        if (!thumb) {
            thumb = generateSquareThumbnail(job.lvglPath, m_thumbSize);
            if (thumb) {
                putCachedThumb(job.lvglPath, thumb);
            }
        }

        if (thumb) {
            applyThumbToImage(thumb, job.imgObj, job.placeholderObj, job.targetW, job.targetH);
        }
        break; // Procesar 1 imagen nueva por tick para mantener la UI fluida
    }

    if (m_thumbQueue.empty() && m_thumbTimer) {
        lv_timer_delete(m_thumbTimer);
        m_thumbTimer = nullptr;
    }
}

// ────────────────────────────────────────────────────────────────
//  Navegación y acciones
// ────────────────────────────────────────────────────────────────
void GalleryListView::enterAlbum(const std::string& albumName) {
    m_activeAlbum = albumName;
    buildVisibleIndices();
    updateHeaderBar();
    renderTopBar();
    renderContent();
}

void GalleryListView::exitAlbum() {
    m_activeAlbum.clear();
    m_mainTab = MainTab::Albums;
    buildVisibleIndices();
    updateHeaderBar();
    renderTopBar();
    renderContent();
}

void GalleryListView::refreshGallery() {
    stopThumbLoader();
    clearThumbCache();
    loadDataFromSD();
    updateHeaderBar();
    renderTopBar();
    renderContent();
}

void GalleryListView::openViewerAtVisibleIndex(int visibleIndex) {
    if (visibleIndex < 0 || visibleIndex >= static_cast<int>(m_visibleIndices.size())) return;

    std::vector<GalleryMediaItem> items;
    items.reserve(m_visibleIndices.size());
    for (int idx : m_visibleIndices) {
        if (idx >= 0 && idx < static_cast<int>(m_mediaItems.size())) {
            items.push_back(m_mediaItems[idx]);
        }
    }
    if (items.empty()) return;

    stopThumbLoader();
    UIManager::getInstance().pushView(std::make_shared<GalleryView>(
        std::move(items),
        visibleIndex,
        [this]() { m_needsRefresh = true; }
    ));
}

// ────────────────────────────────────────────────────────────────
//  Callbacks de eventos
// ────────────────────────────────────────────────────────────────
void GalleryListView::tabPhotosBtnCb(lv_event_t* e) {
    GalleryListView* self = static_cast<GalleryListView*>(lv_event_get_user_data(e));
    if (!self) return;
    if (self->m_mainTab == MainTab::Photos && self->m_activeAlbum.empty()) return;

    self->m_mainTab = MainTab::Photos;
    self->m_activeAlbum.clear();
    self->buildVisibleIndices();
    self->updateHeaderBar();
    self->renderTopBar();
    self->renderContent();
}

void GalleryListView::tabAlbumsBtnCb(lv_event_t* e) {
    GalleryListView* self = static_cast<GalleryListView*>(lv_event_get_user_data(e));
    if (!self) return;
    if (self->m_mainTab == MainTab::Albums && self->m_activeAlbum.empty()) return;

    self->m_mainTab = MainTab::Albums;
    self->m_activeAlbum.clear();
    self->buildVisibleIndices();
    self->updateHeaderBar();
    self->renderTopBar();
    self->renderContent();
}

void GalleryListView::sortToggleBtnCb(lv_event_t* e) {
    GalleryListView* self = static_cast<GalleryListView*>(lv_event_get_user_data(e));
    if (!self) return;

    self->m_sortMode = (self->m_sortMode == SortMode::NameAsc)
                           ? SortMode::SizeDesc
                           : SortMode::NameAsc;

    self->sortMediaItems();
    self->buildVisibleIndices();
    self->renderTopBar();
    self->renderContent();
}

void GalleryListView::photoTileCb(lv_event_t* e) {
    lv_obj_t* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
    GalleryListView* self = static_cast<GalleryListView*>(lv_obj_get_user_data(target));
    int pos = static_cast<int>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    if (!self) return;

    self->openViewerAtVisibleIndex(pos);
}

void GalleryListView::albumCardCb(lv_event_t* e) {
    lv_obj_t* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
    GalleryListView* self = static_cast<GalleryListView*>(lv_obj_get_user_data(target));
    size_t idx = static_cast<size_t>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
    if (!self || idx >= self->m_albums.size()) return;

    self->enterAlbum(self->m_albums[idx].name);
}

void GalleryListView::thumbTimerCb(lv_timer_t* t) {
    GalleryListView* self = static_cast<GalleryListView*>(lv_timer_get_user_data(t));
    if (self) {
        self->processNextThumbJob();
    }
}

void GalleryListView::onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) {
    (void)theme;
    (void)palette;
    if (m_container && lv_obj_is_valid(m_container)) {
        lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
        renderTopBar();
        renderContent();
    }
}

} // namespace ui
} // namespace cbdos
