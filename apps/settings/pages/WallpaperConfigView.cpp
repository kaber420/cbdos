#include "WallpaperConfigView.hpp"
#include "WallpaperEditorView.hpp"
#include "UIManager.hpp"
#include "WallpaperManager.h"
#include "cbdos/storage.hpp"
#include "main/gallery/GalleryListView.hpp"
#include "themes/DefaultTheme.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace cbdos {
namespace ui {

namespace {

std::string toLowerCopy(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

bool endsWithStr(const std::string& s, const char* suffix) {
    const size_t slen = std::strlen(suffix);
    if (s.size() < slen) return false;
    return s.compare(s.size() - slen, slen, suffix) == 0;
}

bool isWallpaperExt(const std::string& name) {
    const std::string lower = toLowerCopy(name);
    return endsWithStr(lower, ".jpg") ||
           endsWithStr(lower, ".jpeg") ||
           endsWithStr(lower, ".png") ||
           endsWithStr(lower, ".bmp") ||
           endsWithStr(lower, ".bin");
}

bool isHiddenOrSystemDir(const std::string& name) {
    if (name.empty() || name[0] == '.') return true;
    const std::string lower = toLowerCopy(name);
    return lower == "system volume information" || lower == "$recycle.bin";
}

std::string parentDirOf(const std::string& path) {
    if (path.empty() || path == "/sdcard" || path == "/") {
        return "/sdcard";
    }
    std::string trimmed = path;
    while (trimmed.size() > 1 && trimmed.back() == '/') {
        trimmed.pop_back();
    }
    const size_t pos = trimmed.find_last_of('/');
    if (pos == std::string::npos || pos == 0) {
        return "/sdcard";
    }
    std::string parent = trimmed.substr(0, pos);
    if (parent.size() < std::strlen("/sdcard")) {
        return "/sdcard";
    }
    return parent;
}

std::string joinDirEntry(const std::string& dir, const std::string& name) {
    if (dir.empty()) return "/" + name;
    if (dir.back() == '/') return dir + name;
    return dir + "/" + name;
}

lv_obj_t* createNavChip(lv_obj_t* parent, const char* text, lv_event_cb_t cb, void* userData) {
    lv_obj_t* btn = lv_button_create(parent);
    lv_obj_set_height(btn, 36);
    lv_obj_set_flex_grow(btn, 1);
    DefaultTheme::applyButton(btn, 10);
    lv_obj_set_style_pad_hor(btn, 6, 0);
    lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, userData);

    lv_obj_t* lbl = lv_label_create(btn);
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_color(lbl, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    lv_obj_center(lbl);
    lv_obj_remove_flag(lbl, LV_OBJ_FLAG_CLICKABLE);
    return btn;
}

} // namespace

WallpaperConfigView::WallpaperConfigView()
    : BaseView("Fondo de Pantalla") {
}

void WallpaperConfigView::default_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        WallpaperManager::getInstance().restoreDefault();
        UIManager::showToast("Fondo animado por defecto aplicado");
        UIManager::getInstance().popView();
    }
}

void WallpaperConfigView::saved_flash_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        if (WallpaperManager::getInstance().applySavedFlashWallpaper()) {
            UIManager::showToast("Fondo guardado en Flash aplicado");
            UIManager::getInstance().popView();
        } else {
            UIManager::showToast("No se pudo cargar el fondo de Flash");
        }
    }
}

void WallpaperConfigView::animated_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        lv_obj_t* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
        const char* mode = static_cast<const char*>(lv_obj_get_user_data(btn));
        if (!mode) mode = "animated_constellation";
        WallpaperManager::getInstance().setWallpaper(mode);
        UIManager::showToast("Fondo Animado Vectorial activado");
        UIManager::getInstance().popView();
    }
}

void WallpaperConfigView::quick_nav_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        auto* self = static_cast<WallpaperConfigView*>(lv_event_get_user_data(e));
        auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
        if (!self || !btn) return;
        const char* target = static_cast<const char*>(lv_obj_get_user_data(btn));
        if (target) {
            self->navigateTo(target);
        }
    }
}

void WallpaperConfigView::open_gallery_btn_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        UIManager::getInstance().pushView(std::make_shared<GalleryListView>());
    }
}

void WallpaperConfigView::browser_item_cb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
        auto* self = static_cast<WallpaperConfigView*>(lv_event_get_user_data(e));
        auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
        if (!self || !btn) return;
        const size_t idx = static_cast<size_t>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
        if (idx >= self->m_entries.size()) return;

        const BrowserEntry entry = self->m_entries[idx];
        if (entry.isDir) {
            self->navigateTo(entry.path);
        } else {
            const std::string lvglPath = WallpaperManager::normalizeLvglPath(entry.path);
            UIManager::getInstance().pushView(std::make_shared<WallpaperEditorView>(lvglPath));
        }
    }
}

void WallpaperConfigView::navigateTo(const std::string& dir) {
    m_currentDir = dir.empty() ? "/sdcard" : dir;
    refreshBrowserList();
}

void WallpaperConfigView::refreshBrowserList() {
    if (!m_browserContainer || !lv_obj_is_valid(m_browserContainer)) return;

    lv_obj_clean(m_browserContainer);
    m_entries.clear();

    if (m_pathLbl && lv_obj_is_valid(m_pathLbl)) {
        std::string label = "Ruta: " + m_currentDir;
        lv_label_set_text(m_pathLbl, label.c_str());
    }

    auto showEmptyCard = [this](const char* text) {
        lv_obj_t* emptyCard = lv_obj_create(m_browserContainer);
        lv_obj_set_width(emptyCard, lv_pct(100));
        lv_obj_set_height(emptyCard, LV_SIZE_CONTENT);
        DefaultTheme::applyRaisedCard(emptyCard, 12);
        lv_obj_set_style_pad_all(emptyCard, 14, 0);

        lv_obj_t* emptyLbl = lv_label_create(emptyCard);
        lv_label_set_text(emptyLbl, text);
        lv_obj_set_style_text_color(emptyLbl, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_align(emptyLbl, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_width(emptyLbl, lv_pct(100));
        lv_obj_center(emptyLbl);
    };

    if (!cbdos::storage::isSdMounted()) {
        showEmptyCard("MicroSD no detectada.\nInserta una tarjeta SD para explorar imagenes.");
        return;
    }

    // Entrada para subir de nivel cuando no estamos en la raiz
    if (m_currentDir != "/sdcard" && m_currentDir != "/sdcard/") {
        BrowserEntry up;
        up.path = parentDirOf(m_currentDir);
        up.name = "..  (Subir carpeta)";
        up.isDir = true;
        up.isParent = true;
        m_entries.push_back(std::move(up));
    }

    std::vector<BrowserEntry> dirs;
    std::vector<BrowserEntry> files;

    const auto rawEntries = cbdos::storage::listDir(m_currentDir.c_str());
    for (const auto& entry : rawEntries) {
        if (entry.isDeleted || entry.name.empty()) continue;

        if (entry.isDirectory) {
            if (isHiddenOrSystemDir(entry.name)) continue;
            BrowserEntry be;
            be.path = joinDirEntry(m_currentDir, entry.name);
            be.name = entry.name;
            be.isDir = true;
            dirs.push_back(std::move(be));
        } else if (isWallpaperExt(entry.name)) {
            BrowserEntry be;
            be.path = joinDirEntry(m_currentDir, entry.name);
            be.name = entry.name;
            be.isDir = false;
            files.push_back(std::move(be));
        }
    }

    auto byNameAsc = [](const BrowserEntry& a, const BrowserEntry& b) {
        return toLowerCopy(a.name) < toLowerCopy(b.name);
    };
    std::sort(dirs.begin(), dirs.end(), byNameAsc);
    std::sort(files.begin(), files.end(), byNameAsc);

    for (auto& d : dirs) m_entries.push_back(std::move(d));
    for (auto& f : files) m_entries.push_back(std::move(f));

    const bool hasContent = !dirs.empty() || !files.empty();
    for (size_t i = 0; i < m_entries.size(); ++i) {
        const BrowserEntry& item = m_entries[i];

        lv_obj_t* card = lv_button_create(m_browserContainer);
        lv_obj_set_width(card, lv_pct(100));
        lv_obj_set_height(card, 50);
        DefaultTheme::applyButton(card, 12);
        lv_obj_set_user_data(card, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
        lv_obj_add_event_cb(card, browser_item_cb, LV_EVENT_CLICKED, this);

        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_hor(card, 14, 0);

        lv_obj_t* icon = lv_label_create(card);
        if (item.isParent) {
            lv_label_set_text(icon, LV_SYMBOL_UP);
            lv_obj_set_style_text_color(icon, DefaultTheme::getMutedTextColor(), 0);
        } else if (item.isDir) {
            lv_label_set_text(icon, LV_SYMBOL_DIRECTORY);
            lv_obj_set_style_text_color(icon, DefaultTheme::getPrimaryAccent(), 0);
        } else {
            lv_label_set_text(icon, LV_SYMBOL_IMAGE);
            lv_obj_set_style_text_color(icon, DefaultTheme::getSecondaryAccent(), 0);
        }
        lv_obj_set_style_margin_right(icon, 12, 0);

        lv_obj_t* lbl = lv_label_create(card);
        lv_label_set_text(lbl, item.name.c_str());
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_flex_grow(lbl, 1);
        lv_obj_set_style_text_color(lbl, DefaultTheme::getTextColor(), 0);
    }

    if (!hasContent) {
        showEmptyCard("Sin carpetas ni imagenes aqui (*.jpg, *.png, *.bmp, *.bin).\nToca 'MicroSD /' o sube de carpeta.");
    }
}

bool WallpaperConfigView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_container, 8, 0);
    lv_obj_set_style_pad_row(m_container, 10, 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);

    auto addAnimatedCard = [this](const char* symbol, uint32_t colorHex, const char* title, const char* modeId) {
        lv_obj_t* card = lv_button_create(m_container);
        lv_obj_set_width(card, lv_pct(100));
        lv_obj_set_height(card, 50);
        DefaultTheme::applyButton(card, 14);
        lv_obj_set_user_data(card, const_cast<char*>(modeId));
        lv_obj_add_event_cb(card, animated_btn_cb, LV_EVENT_CLICKED, nullptr);

        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_hor(card, 16, 0);

        lv_obj_t* icon = lv_label_create(card);
        lv_label_set_text(icon, symbol);
        lv_obj_set_style_text_color(icon, lv_color_hex(colorHex), 0);
        lv_obj_set_style_margin_right(icon, 12, 0);

        lv_obj_t* lbl = lv_label_create(card);
        lv_label_set_text(lbl, title);
        lv_obj_set_style_text_color(lbl, DefaultTheme::getTextColor(), 0);
    };

    // 1. Fondos animados vectoriales
    addAnimatedCard(LV_SYMBOL_REFRESH,  0x00e5ff, "Animado: Constelacion Neon",     "animated_constellation");
    addAnimatedCard(LV_SYMBOL_CHARGE,   0x9d4edd, "Animado: Ondas Neon",            "animated_waves");
    addAnimatedCard(LV_SYMBOL_DRIVE,    0xef233c, "Animado: Carrito Comic 2D",      "animated_comic");
    addAnimatedCard(LV_SYMBOL_EYE_OPEN, 0xd4ff00, "Animado: Luciernagas Bosque",    "animated_fireflies");
    addAnimatedCard(LV_SYMBOL_EDIT,     0x00f5d4, "Animado: Particulas Touch",      "animated_touch");
    addAnimatedCard(LV_SYMBOL_POWER,    0xff007f, "Animado: Synthwave 80s Grid",    "animated_synthwave");
    addAnimatedCard(LV_SYMBOL_SETTINGS, 0x00ff41, "Animado: Matrix Code Rain",      "animated_matrix");

    // 2. Boton restaurar animado por defecto (borra /spiffs/wallpaper.bin)
    lv_obj_t* defaultCard = lv_button_create(m_container);
    lv_obj_set_width(defaultCard, lv_pct(100));
    lv_obj_set_height(defaultCard, 50);
    DefaultTheme::applyButton(defaultCard, 14);
    lv_obj_add_event_cb(defaultCard, default_btn_cb, LV_EVENT_CLICKED, nullptr);

    lv_obj_set_flex_flow(defaultCard, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(defaultCard, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(defaultCard, 16, 0);

    lv_obj_t* iconDef = lv_label_create(defaultCard);
    lv_label_set_text(iconDef, LV_SYMBOL_IMAGE);
    lv_obj_set_style_text_color(iconDef, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_set_style_margin_right(iconDef, 12, 0);

    lv_obj_t* lblDef = lv_label_create(defaultCard);
    lv_label_set_text(lblDef, "Restaurar animado por defecto");
    lv_obj_set_style_text_color(lblDef, DefaultTheme::getTextColor(), 0);

    // 3. Re-aplicar fondo guardado en Flash interna (si existe)
    if (WallpaperManager::getInstance().hasSavedFlashWallpaper()) {
        lv_obj_t* savedCard = lv_button_create(m_container);
        lv_obj_set_width(savedCard, lv_pct(100));
        lv_obj_set_height(savedCard, 52);
        DefaultTheme::applyButton(savedCard, 14);
        lv_obj_set_style_border_color(savedCard, DefaultTheme::getPrimaryAccent(), 0);
        lv_obj_set_style_border_width(savedCard, 2, 0);
        lv_obj_add_event_cb(savedCard, saved_flash_btn_cb, LV_EVENT_CLICKED, nullptr);

        lv_obj_set_flex_flow(savedCard, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(savedCard, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_hor(savedCard, 16, 0);

        lv_obj_t* iconSaved = lv_label_create(savedCard);
        lv_label_set_text(iconSaved, LV_SYMBOL_SAVE);
        lv_obj_set_style_text_color(iconSaved, DefaultTheme::getPrimaryAccent(), 0);
        lv_obj_set_style_margin_right(iconSaved, 12, 0);

        lv_obj_t* lblSaved = lv_label_create(savedCard);
        lv_label_set_text(lblSaved, "Aplicar fondo guardado en Flash");
        lv_obj_set_style_text_color(lblSaved, DefaultTheme::getTextColor(), 0);
    }

    // 4. Explorador de imagenes en memoria
    lv_obj_t* secLbl = lv_label_create(m_container);
    lv_label_set_text(secLbl, "Explorar imagenes en memoria:");
    lv_obj_set_style_text_color(secLbl, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(secLbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_margin_top(secLbl, 8, 0);

    // Barra de accesos rapidos
    lv_obj_t* navRow = lv_obj_create(m_container);
    lv_obj_set_width(navRow, lv_pct(100));
    lv_obj_set_height(navRow, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(navRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(navRow, 0, 0);
    lv_obj_set_style_pad_all(navRow, 0, 0);
    lv_obj_set_style_pad_column(navRow, 6, 0);
    lv_obj_set_flex_flow(navRow, LV_FLEX_FLOW_ROW);
    DefaultTheme::disableScroll(navRow);

    lv_obj_t* btnRoot = createNavChip(navRow, LV_SYMBOL_SD_CARD " MicroSD /", quick_nav_btn_cb, this);
    lv_obj_set_user_data(btnRoot, const_cast<char*>("/sdcard"));

    lv_obj_t* btnWp = createNavChip(navRow, LV_SYMBOL_DIRECTORY " /wallpapers", quick_nav_btn_cb, this);
    lv_obj_set_user_data(btnWp, const_cast<char*>("/sdcard/wallpapers"));

    createNavChip(navRow, LV_SYMBOL_IMAGE " Galeria", open_gallery_btn_cb, this);

    m_pathLbl = lv_label_create(m_container);
    lv_obj_set_width(m_pathLbl, lv_pct(100));
    lv_label_set_long_mode(m_pathLbl, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_color(m_pathLbl, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(m_pathLbl, &lv_font_montserrat_12, 0);

    m_browserContainer = lv_obj_create(m_container);
    lv_obj_set_width(m_browserContainer, lv_pct(100));
    lv_obj_set_height(m_browserContainer, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(m_browserContainer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_browserContainer, 0, 0);
    lv_obj_set_style_pad_all(m_browserContainer, 0, 0);
    lv_obj_set_style_pad_row(m_browserContainer, 8, 0);
    lv_obj_set_flex_flow(m_browserContainer, LV_FLEX_FLOW_COLUMN);
    DefaultTheme::disableScroll(m_browserContainer);

    // Iniciar en /sdcard/wallpapers si existe y tiene elementos; si no, en la raiz /sdcard
    m_currentDir = "/sdcard";
    if (cbdos::storage::isSdMounted()) {
        const auto wpEntries = cbdos::storage::listDir("/sdcard/wallpapers");
        if (!wpEntries.empty()) {
            m_currentDir = "/sdcard/wallpapers";
        }
    }

    refreshBrowserList();
    return true;
}

void WallpaperConfigView::onDestroy() {
    m_entries.clear();
    m_pathLbl = nullptr;
    m_browserContainer = nullptr;
}

} // namespace ui
} // namespace cbdos
