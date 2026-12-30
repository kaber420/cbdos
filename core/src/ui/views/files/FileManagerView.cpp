#include "FileManagerView.hpp"
#include "FileManagerLanguage.hpp"
#include "GalleryView.hpp"
#include "TextEditorView.hpp"
#include "LuaRunnerView.hpp"
#include "MusicPlayerView.hpp"
#if CBDOS_FEATURE_CARTRIDGE
#include "CartridgeView.hpp"
#endif
#include "../UIManager.hpp"
#include "../UiMetrics.hpp"
#include "../themes/DefaultTheme.h"
#include "cbdos/display.hpp"
#include "cbdos/storage.hpp"
#include "cbdos/language.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace cbdos {
namespace ui {

namespace {

constexpr uint32_t kPanelInactiveBorder = 0x28334A;
constexpr uint32_t kChipInactiveBg      = 0x1B1E29;
constexpr uint32_t kChipActiveBg        = 0x242838;
constexpr uint32_t kListBg              = 0x12151E;
constexpr uint32_t kRowSelectedBg       = 0x1E2D3D;
constexpr uint32_t kRowSelectedInactive = 0x475569;
constexpr uint32_t kForensicBg          = 0x2E1B11;
constexpr uint32_t kForensicAccent      = 0xF59E0B;
constexpr uint32_t kDangerBg            = 0x3B1D22;
constexpr uint32_t kDangerAccent        = 0xFF453A;

struct UnitClickContext {
    FileManagerView* view;
    int paneIdx;
    cbdos::storage::StorageType storage;
};

struct PaneActionContext {
    FileManagerView* view;
    int paneIdx;
};

struct RowClickContext {
    FileManagerView* view;
    int paneIdx;
    int rowIdx;
};

struct ModalContext {
    FileManagerView* view;
    int paneIdx;
    cbdos::storage::FileEntry fileEntry;
    std::string fullPath;
    lv_obj_t* mask;
};

static std::string formatBytes(uint64_t bytes) {
    char buf[32];
    if (bytes < 1024) {
        snprintf(buf, sizeof(buf), "%llu B", (unsigned long long)bytes);
    } else if (bytes < 1024ULL * 1024) {
        snprintf(buf, sizeof(buf), "%.1f KB", (float)bytes / 1024.0f);
    } else if (bytes < 1024ULL * 1024 * 1024) {
        snprintf(buf, sizeof(buf), "%.1f MB", (float)bytes / (1024.0f * 1024.0f));
    } else {
        snprintf(buf, sizeof(buf), "%.2f GB", (float)bytes / (1024.0f * 1024.0f * 1024.0f));
    }
    return std::string(buf);
}

static std::string formatBytesCompact(uint64_t bytes) {
    char buf[24];
    if (bytes < 1024) {
        snprintf(buf, sizeof(buf), "%lluB", (unsigned long long)bytes);
    } else if (bytes < 1024ULL * 1024) {
        snprintf(buf, sizeof(buf), "%.0fK", (float)bytes / 1024.0f);
    } else if (bytes < 1024ULL * 1024 * 1024) {
        snprintf(buf, sizeof(buf), "%.1fM", (float)bytes / (1024.0f * 1024.0f));
    } else {
        snprintf(buf, sizeof(buf), "%.1fG", (float)bytes / (1024.0f * 1024.0f * 1024.0f));
    }
    return std::string(buf);
}

static std::string toLowerCopy(const std::string& s) {
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

static std::string getExtensionLower(const std::string& name) {
    size_t dotPos = name.rfind('.');
    if (dotPos == std::string::npos || dotPos == name.size() - 1) return "";
    return toLowerCopy(name.substr(dotPos));
}

static std::string getUnitPrefix(cbdos::storage::StorageType type) {
    switch (type) {
        case cbdos::storage::StorageType::SdCard:        return "/sdcard";
        case cbdos::storage::StorageType::InternalFlash: return "/spiffs";
        case cbdos::storage::StorageType::UsbDrive:      return "/usb";
    }
    return "/sdcard";
}

static std::string getUnitShortName(cbdos::storage::StorageType type) {
    switch (type) {
        case cbdos::storage::StorageType::SdCard:        return "SD";
        case cbdos::storage::StorageType::InternalFlash: return "Flash";
        case cbdos::storage::StorageType::UsbDrive:      return "USB";
    }
    return "SD";
}

static std::string normalizeRelPath(const std::string& path) {
    if (path.empty() || path == "/") return "/";
    std::string out = (path[0] == '/') ? path : ("/" + path);
    while (out.size() > 1 && out.back() == '/') {
        out.pop_back();
    }
    return out;
}

static std::string buildFullPath(cbdos::storage::StorageType type,
                                 const std::string& dirPath,
                                 const std::string& name = "") {
    std::string prefix = getUnitPrefix(type);
    std::string rel = normalizeRelPath(dirPath);

    std::string base;
    if (rel == "/") {
        base = prefix;
    } else if (rel.rfind(prefix, 0) == 0 && (rel.size() == prefix.size() || rel[prefix.size()] == '/')) {
        base = rel;
    } else {
        base = prefix + rel;
    }

    if (name.empty()) {
        return base;
    }
    if (!base.empty() && base.back() == '/') {
        return base + name;
    }
    return base + "/" + name;
}

static void getFileIconAndColor(const std::string& name, bool isDir, const char** outIcon, uint32_t* outColor) {
    if (isDir) {
        *outIcon = LV_SYMBOL_DIRECTORY;
        *outColor = 0xFFB800;
        return;
    }

    std::string ext = getExtensionLower(name);
    if (ext == ".mp3" || ext == ".wav") {
        *outIcon = LV_SYMBOL_AUDIO;
        *outColor = 0x70E000;
    } else if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".gif") {
        *outIcon = LV_SYMBOL_IMAGE;
        *outColor = 0xFF2E93;
    } else if (ext == ".gbc" || ext == ".gb" || ext == ".wad") {
        *outIcon = LV_SYMBOL_PLAY;
        *outColor = 0xE50000;
    } else if (ext == ".lua") {
        *outIcon = LV_SYMBOL_FILE;
        *outColor = 0x06B6D4;
    } else if (ext == ".txt" || ext == ".json" || ext == ".ini" || ext == ".enc" ||
               ext == ".log" || ext == ".csv" || ext == ".md" || ext == ".c" ||
               ext == ".h" || ext == ".cpp") {
        *outIcon = LV_SYMBOL_FILE;
        *outColor = 0x00F5D4;
    } else {
        *outIcon = LV_SYMBOL_FILE;
        *outColor = 0x9D4EDD;
    }
}

static cbdos::storage::StorageStats getStatsForStorage(cbdos::storage::StorageType type) {
    switch (type) {
        case cbdos::storage::StorageType::SdCard:        return cbdos::storage::getSdCardStats();
        case cbdos::storage::StorageType::InternalFlash: return cbdos::storage::getFlashStats();
        case cbdos::storage::StorageType::UsbDrive:      return cbdos::storage::getUsbStats();
    }
    return cbdos::storage::getSdCardStats();
}

static void freeUnitCtxCb(lv_event_t* e) {
    delete static_cast<UnitClickContext*>(lv_event_get_user_data(e));
}

static void freePaneCtxCb(lv_event_t* e) {
    delete static_cast<PaneActionContext*>(lv_event_get_user_data(e));
}

static void freeRowCtxCb(lv_event_t* e) {
    delete static_cast<RowClickContext*>(lv_event_get_user_data(e));
}

static void freeModalCtxCb(lv_event_t* e) {
    delete static_cast<ModalContext*>(lv_event_get_user_data(e));
}

static lv_obj_t* makeActionButton(lv_obj_t* parent, const char* icon, const char* text,
                                  lv_event_cb_t cb, void* userData) {
    lv_obj_t* btn = lv_button_create(parent);
    lv_obj_set_height(btn, LV_PCT(100));
    lv_obj_set_flex_grow(btn, 1);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(kChipActiveBg), 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(kPanelInactiveBorder), 0);
    lv_obj_set_style_border_width(btn, 1, 0);
    lv_obj_set_style_pad_hor(btn, 2, 0);
    lv_obj_set_style_pad_ver(btn, 0, 0);
    lv_obj_set_style_shadow_width(btn, 0, 0);
    lv_obj_set_flex_flow(btn, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(btn, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(btn, 3, 0);

    lv_obj_t* lbl = lv_label_create(btn);
    if (icon && icon[0] != '\0') {
        lv_label_set_text_fmt(lbl, "%s %s", icon, text);
    } else {
        lv_label_set_text(lbl, text);
    }
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lbl, DefaultTheme::getTextColor(), 0);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);

    if (cb) {
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, userData);
    }
    return btn;
}

static void setActionButtonEnabled(lv_obj_t* btn, bool enabled, uint32_t bgHex, uint32_t borderHex, uint32_t textHex) {
    if (!btn || !lv_obj_is_valid(btn)) return;
    if (enabled) {
        lv_obj_remove_state(btn, LV_STATE_DISABLED);
        lv_obj_set_style_opa(btn, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(btn, lv_color_hex(bgHex), 0);
        lv_obj_set_style_border_color(btn, lv_color_hex(borderHex), 0);
    } else {
        lv_obj_add_state(btn, LV_STATE_DISABLED);
        lv_obj_set_style_opa(btn, LV_OPA_40, 0);
        lv_obj_set_style_bg_color(btn, lv_color_hex(kChipInactiveBg), 0);
        lv_obj_set_style_border_color(btn, lv_color_hex(kPanelInactiveBorder), 0);
    }
    lv_obj_t* lbl = lv_obj_get_child(btn, 0);
    if (lbl) {
        lv_obj_set_style_text_color(lbl, enabled ? lv_color_hex(textHex) : DefaultTheme::getMutedTextColor(), 0);
    }
}

} // namespace

// ── Ciclo de vida ────────────────────────────────────────────────────────────

FileManagerView::FileManagerView(const std::string& initialPath)
    : BaseView(cbdos::files::lang::tr(cbdos::files::lang::Str::TITLE)) {
    m_panes[0].storage = cbdos::storage::StorageType::SdCard;
    m_panes[0].currentPath = normalizeRelPath(initialPath);
    m_panes[1].storage = cbdos::storage::StorageType::InternalFlash;
    m_panes[1].currentPath = "/";
}

bool FileManagerView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_radius(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 6, 0);
    lv_obj_set_style_pad_row(m_container, 5, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    DefaultTheme::disableScroll(m_container);

    // 1. Barra superior compacta (1P/2P, Ordenar, Forense)
    buildToolbar(m_container);

    // 2. Contenedor de paneles adaptativo (Row en Landscape, Column en Portrait)
    m_panesContainer = lv_obj_create(m_container);
    lv_obj_set_width(m_panesContainer, LV_PCT(100));
    lv_obj_set_flex_grow(m_panesContainer, 1);
    lv_obj_set_style_bg_opa(m_panesContainer, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_panesContainer, 0, 0);
    lv_obj_set_style_pad_all(m_panesContainer, 0, 0);
    lv_obj_set_style_pad_gap(m_panesContainer, 6, 0);
    DefaultTheme::disableScroll(m_panesContainer);

    buildPane(m_panesContainer, 0);
    buildPane(m_panesContainer, 1);

    // 3. Barra inferior de acciones estilo Commander
    buildActionBar(m_container);

    applyDualPaneLayout();
    updateToolbarState();
    refreshAll();
    return true;
}

void FileManagerView::onShow() {
    BaseView::onShow();
    auto& header = UIManager::getInstance().getHeaderBar();
    header.setTitle(cbdos::files::lang::tr(cbdos::files::lang::Str::TITLE));
    header.showWifi(false);
    header.showBackButton(true, [this]() {
        if (m_modalMask && lv_obj_is_valid(m_modalMask)) {
            closeActiveModal();
            return;
        }
        UIManager::closeKeyboard();
        UIManager::getInstance().popView();
    });
    header.setRightAction(LV_SYMBOL_REFRESH, [this]() {
        this->refreshAll();
        UIManager::showToast("Paneles actualizados");
    });

    if (m_panesContainer && lv_obj_is_valid(m_panesContainer)) {
        applyDualPaneLayout();
        refreshAll();
    }
}

void FileManagerView::onHide() {
    closeActiveModal();
    UIManager::closeKeyboard();
    auto& header = UIManager::getInstance().getHeaderBar();
    header.clearRightAction();
    header.showWifi(true);
    BaseView::onHide();
}

void FileManagerView::onDestroy() {
    closeActiveModal();
    UIManager::closeKeyboard();
    auto& header = UIManager::getInstance().getHeaderBar();
    header.clearRightAction();
    header.showWifi(true);

    for (int i = 0; i < 2; ++i) {
        m_panes[i].card = nullptr;
        m_panes[i].btnSd = nullptr;
        m_panes[i].btnFlash = nullptr;
        m_panes[i].btnUsb = nullptr;
        m_panes[i].btnUp = nullptr;
        m_panes[i].pathLabel = nullptr;
        m_panes[i].usageBar = nullptr;
        m_panes[i].usageLabel = nullptr;
        m_panes[i].listContainer = nullptr;
        m_panes[i].rowObjs.clear();
    }

    m_panesContainer = nullptr;
    m_btnToggleDual = nullptr;
    m_lblToggleDual = nullptr;
    m_btnSort = nullptr;
    m_lblSort = nullptr;
    m_btnForensic = nullptr;
    m_btnOpen = nullptr;
    m_btnCopy = nullptr;
    m_btnMove = nullptr;
    m_btnMkdir = nullptr;
    m_btnDelete = nullptr;

    BaseView::onDestroy();
}

void FileManagerView::onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) {
    (void)theme;
    (void)palette;
    if (m_container && lv_obj_is_valid(m_container)) {
        lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
        updatePaneVisuals(0);
        updatePaneVisuals(1);
    }
}

void FileManagerView::refreshCurrentView() {
    refreshAll();
}

// ── Construcción de UI ───────────────────────────────────────────────────────

void FileManagerView::buildToolbar(lv_obj_t* parent) {
    lv_obj_t* bar = lv_obj_create(parent);
    lv_obj_set_width(bar, LV_PCT(100));
    lv_obj_set_height(bar, 32);
    DefaultTheme::applySunkenCard(bar, 8);
    DefaultTheme::disableScroll(bar);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(bar, 4, 0);
    lv_obj_set_style_pad_ver(bar, 2, 0);
    lv_obj_set_style_pad_column(bar, 4, 0);

    // Toggle 1/2 paneles
    m_btnToggleDual = lv_button_create(bar);
    lv_obj_set_height(m_btnToggleDual, 26);
    lv_obj_set_width(m_btnToggleDual, LV_SIZE_CONTENT);
    DefaultTheme::applyButton(m_btnToggleDual, 6);
    lv_obj_set_style_pad_hor(m_btnToggleDual, 8, 0);
    lv_obj_set_style_border_width(m_btnToggleDual, 1, 0);
    lv_obj_add_event_cb(m_btnToggleDual, btnToggleDualCb, LV_EVENT_CLICKED, this);

    m_lblToggleDual = lv_label_create(m_btnToggleDual);
    lv_obj_set_style_text_font(m_lblToggleDual, &lv_font_montserrat_12, 0);
    lv_obj_center(m_lblToggleDual);

    // Grupo derecho: Ordenar + Modo Forense
    lv_obj_t* rightGroup = lv_obj_create(bar);
    lv_obj_set_size(rightGroup, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(rightGroup, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(rightGroup, 0, 0);
    lv_obj_set_style_pad_all(rightGroup, 0, 0);
    lv_obj_set_style_pad_column(rightGroup, 4, 0);
    lv_obj_set_flex_flow(rightGroup, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(rightGroup, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(rightGroup);

    m_btnSort = lv_button_create(rightGroup);
    lv_obj_set_height(m_btnSort, 26);
    lv_obj_set_width(m_btnSort, LV_SIZE_CONTENT);
    DefaultTheme::applyButton(m_btnSort, 6);
    lv_obj_set_style_pad_hor(m_btnSort, 8, 0);
    lv_obj_set_style_bg_color(m_btnSort, lv_color_hex(kChipInactiveBg), 0);
    lv_obj_set_style_border_color(m_btnSort, lv_color_hex(kPanelInactiveBorder), 0);
    lv_obj_set_style_border_width(m_btnSort, 1, 0);
    lv_obj_add_event_cb(m_btnSort, btnSortCb, LV_EVENT_CLICKED, this);

    m_lblSort = lv_label_create(m_btnSort);
    lv_obj_set_style_text_font(m_lblSort, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(m_lblSort, DefaultTheme::getTextColor(), 0);
    lv_obj_center(m_lblSort);

    m_btnForensic = lv_button_create(rightGroup);
    lv_obj_set_size(m_btnForensic, 32, 26);
    DefaultTheme::applyButton(m_btnForensic, 6);
    lv_obj_add_event_cb(m_btnForensic, btnForensicCb, LV_EVENT_CLICKED, this);

    lv_obj_t* lblForen = lv_label_create(m_btnForensic);
    lv_label_set_text(lblForen, LV_SYMBOL_EYE_OPEN);
    lv_obj_set_style_text_font(lblForen, &lv_font_montserrat_12, 0);
    lv_obj_center(lblForen);
}

void FileManagerView::buildPane(lv_obj_t* parent, int paneIdx) {
    PaneState& pane = m_panes[paneIdx];

    pane.card = lv_obj_create(parent);
    lv_obj_set_flex_grow(pane.card, 1);
    lv_obj_set_width(pane.card, LV_PCT(100));
    lv_obj_set_height(pane.card, LV_PCT(100));
    DefaultTheme::applyRaisedCard(pane.card, 12);
    lv_obj_set_style_border_width(pane.card, 1, 0);
    lv_obj_set_style_border_color(pane.card, lv_color_hex(kPanelInactiveBorder), 0);
    lv_obj_set_style_pad_all(pane.card, 5, 0);
    lv_obj_set_style_pad_row(pane.card, 4, 0);
    lv_obj_set_flex_flow(pane.card, LV_FLEX_FLOW_COLUMN);
    DefaultTheme::disableScroll(pane.card);
    lv_obj_add_flag(pane.card, LV_OBJ_FLAG_CLICKABLE);

    auto* focusCtx = new PaneActionContext{this, paneIdx};
    lv_obj_add_event_cb(pane.card, paneFocusCb, LV_EVENT_CLICKED, focusCtx);
    lv_obj_add_event_cb(pane.card, freePaneCtxCb, LV_EVENT_DELETE, focusCtx);

    // Fila 1: Selector compacto de unidad + botón subir + ruta
    lv_obj_t* headerRow = lv_obj_create(pane.card);
    lv_obj_set_width(headerRow, LV_PCT(100));
    lv_obj_set_height(headerRow, 28);
    lv_obj_set_style_bg_opa(headerRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(headerRow, 0, 0);
    lv_obj_set_style_pad_all(headerRow, 0, 0);
    lv_obj_set_style_pad_column(headerRow, 3, 0);
    lv_obj_set_flex_flow(headerRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(headerRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(headerRow);

    auto makeUnitPill = [&](cbdos::storage::StorageType type, const char* label) -> lv_obj_t* {
        lv_obj_t* btn = lv_button_create(headerRow);
        lv_obj_set_height(btn, 24);
        lv_obj_set_width(btn, LV_SIZE_CONTENT);
        DefaultTheme::applyButton(btn, 6);
        lv_obj_set_style_pad_hor(btn, 6, 0);
        lv_obj_set_style_border_width(btn, 1, 0);
        auto* ctx = new UnitClickContext{this, paneIdx, type};
        lv_obj_add_event_cb(btn, unitClickCb, LV_EVENT_CLICKED, ctx);
        lv_obj_add_event_cb(btn, freeUnitCtxCb, LV_EVENT_DELETE, ctx);

        lv_obj_t* lbl = lv_label_create(btn);
        lv_label_set_text(lbl, label);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
        lv_obj_center(lbl);
        return btn;
    };

    pane.btnSd = makeUnitPill(cbdos::storage::StorageType::SdCard, "SD");
    pane.btnFlash = makeUnitPill(cbdos::storage::StorageType::InternalFlash, "Flash");
    pane.btnUsb = makeUnitPill(cbdos::storage::StorageType::UsbDrive,
                               cbdos::files::lang::tr(cbdos::files::lang::Str::TAB_USB));

    // Botón subir nivel
    pane.btnUp = lv_button_create(headerRow);
    lv_obj_set_size(pane.btnUp, 26, 24);
    DefaultTheme::applyButton(pane.btnUp, 6);
    lv_obj_set_style_bg_color(pane.btnUp, lv_color_hex(kChipInactiveBg), 0);
    lv_obj_set_style_border_color(pane.btnUp, lv_color_hex(kPanelInactiveBorder), 0);
    lv_obj_set_style_border_width(pane.btnUp, 1, 0);
    auto* upCtx = new PaneActionContext{this, paneIdx};
    lv_obj_add_event_cb(pane.btnUp, btnUpClickCb, LV_EVENT_CLICKED, upCtx);
    lv_obj_add_event_cb(pane.btnUp, freePaneCtxCb, LV_EVENT_DELETE, upCtx);

    lv_obj_t* lblUp = lv_label_create(pane.btnUp);
    lv_label_set_text(lblUp, LV_SYMBOL_UP);
    lv_obj_set_style_text_font(lblUp, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblUp, DefaultTheme::getTextColor(), 0);
    lv_obj_center(lblUp);

    // Ruta del panel
    pane.pathLabel = lv_label_create(headerRow);
    lv_obj_set_flex_grow(pane.pathLabel, 1);
    lv_label_set_long_mode(pane.pathLabel, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(pane.pathLabel, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(pane.pathLabel, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_pad_left(pane.pathLabel, 2, 0);

    // Fila 2: Barra de uso de almacenamiento
    lv_obj_t* storageRow = lv_obj_create(pane.card);
    lv_obj_set_width(storageRow, LV_PCT(100));
    lv_obj_set_height(storageRow, 14);
    lv_obj_set_style_bg_opa(storageRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(storageRow, 0, 0);
    lv_obj_set_style_pad_all(storageRow, 0, 0);
    lv_obj_set_style_pad_column(storageRow, 6, 0);
    lv_obj_set_flex_flow(storageRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(storageRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    DefaultTheme::disableScroll(storageRow);

    pane.usageBar = lv_bar_create(storageRow);
    lv_obj_set_flex_grow(pane.usageBar, 1);
    lv_obj_set_height(pane.usageBar, 5);
    lv_bar_set_range(pane.usageBar, 0, 100);
    lv_obj_set_style_radius(pane.usageBar, 3, 0);
    lv_obj_set_style_radius(pane.usageBar, 3, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(pane.usageBar, lv_color_hex(kChipInactiveBg), 0);
    lv_obj_set_style_bg_opa(pane.usageBar, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(pane.usageBar, DefaultTheme::getPrimaryAccent(), LV_PART_INDICATOR);

    pane.usageLabel = lv_label_create(storageRow);
    lv_obj_set_width(pane.usageLabel, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(pane.usageLabel, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(pane.usageLabel, DefaultTheme::getMutedTextColor(), 0);
    lv_label_set_text(pane.usageLabel, cbdos::files::lang::tr(cbdos::files::lang::Str::CALC));

    // Fila 3: Lista de archivos scrollable y limpia
    pane.listContainer = lv_obj_create(pane.card);
    lv_obj_set_width(pane.listContainer, LV_PCT(100));
    lv_obj_set_flex_grow(pane.listContainer, 1);
    lv_obj_set_style_bg_color(pane.listContainer, lv_color_hex(kListBg), 0);
    lv_obj_set_style_bg_opa(pane.listContainer, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(pane.listContainer, lv_color_hex(kPanelInactiveBorder), 0);
    lv_obj_set_style_border_width(pane.listContainer, 1, 0);
    lv_obj_set_style_radius(pane.listContainer, 8, 0);
    lv_obj_set_style_pad_all(pane.listContainer, 3, 0);
    lv_obj_set_style_pad_row(pane.listContainer, 2, 0);
    lv_obj_set_flex_flow(pane.listContainer, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_flag(pane.listContainer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(pane.listContainer, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(pane.listContainer, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_add_flag(pane.listContainer, LV_OBJ_FLAG_CLICKABLE);

    auto* listFocusCtx = new PaneActionContext{this, paneIdx};
    lv_obj_add_event_cb(pane.listContainer, paneFocusCb, LV_EVENT_CLICKED, listFocusCtx);
    lv_obj_add_event_cb(pane.listContainer, freePaneCtxCb, LV_EVENT_DELETE, listFocusCtx);
}

void FileManagerView::buildActionBar(lv_obj_t* parent) {
    UiMetrics m = UiMetrics::current();

    lv_obj_t* bar = lv_obj_create(parent);
    lv_obj_set_width(bar, LV_PCT(100));
    lv_obj_set_height(bar, m.isCompact() ? 34 : 38);
    DefaultTheme::applySunkenCard(bar, 10);
    DefaultTheme::disableScroll(bar);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(bar, 3, 0);
    lv_obj_set_style_pad_column(bar, 4, 0);

    using cbdos::files::lang::Str;
    using cbdos::files::lang::tr;

    m_btnOpen = makeActionButton(bar, LV_SYMBOL_PLAY, tr(Str::BTN_OPEN), btnOpenCb, this);
    m_btnCopy = makeActionButton(bar, LV_SYMBOL_COPY, tr(Str::BTN_COPY), btnCopyCb, this);
    m_btnMove = makeActionButton(bar, LV_SYMBOL_RIGHT, tr(Str::BTN_MOVE), btnMoveCb, this);
    m_btnMkdir = makeActionButton(bar, "", tr(Str::BTN_MKDIR), btnMkdirCb, this);
    m_btnDelete = makeActionButton(bar, LV_SYMBOL_TRASH, tr(Str::BTN_DEL), btnDeleteCb, this);
}

// ── Actualización de estado y layout ─────────────────────────────────────────

void FileManagerView::applyDualPaneLayout() {
    if (!m_panesContainer || !lv_obj_is_valid(m_panesContainer)) return;

    UiMetrics m = UiMetrics::current();
    bool landscape = (m.width >= m.height);
    lv_obj_set_flex_flow(m_panesContainer, landscape ? LV_FLEX_FLOW_ROW : LV_FLEX_FLOW_COLUMN);

    for (int i = 0; i < 2; ++i) {
        if (!m_panes[i].card || !lv_obj_is_valid(m_panes[i].card)) continue;
        if (m_dualPane || i == m_activePane) {
            lv_obj_remove_flag(m_panes[i].card, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(m_panes[i].card, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void FileManagerView::updateToolbarState() {
    if (m_lblToggleDual && lv_obj_is_valid(m_lblToggleDual)) {
        lv_label_set_text_fmt(m_lblToggleDual, "%s %s",
                              LV_SYMBOL_LIST,
                              m_dualPane ? "2P" : "1P");
    }
    if (m_btnToggleDual && lv_obj_is_valid(m_btnToggleDual)) {
        if (m_dualPane) {
            lv_obj_set_style_bg_color(m_btnToggleDual, lv_color_hex(kChipActiveBg), 0);
            lv_obj_set_style_border_color(m_btnToggleDual, DefaultTheme::getPrimaryAccent(), 0);
            if (m_lblToggleDual) lv_obj_set_style_text_color(m_lblToggleDual, DefaultTheme::getPrimaryAccent(), 0);
        } else {
            lv_obj_set_style_bg_color(m_btnToggleDual, lv_color_hex(kChipInactiveBg), 0);
            lv_obj_set_style_border_color(m_btnToggleDual, lv_color_hex(kPanelInactiveBorder), 0);
            if (m_lblToggleDual) lv_obj_set_style_text_color(m_lblToggleDual, DefaultTheme::getTextColor(), 0);
        }
    }

    if (m_lblSort && lv_obj_is_valid(m_lblSort)) {
        const char* sortTxt = cbdos::files::lang::tr(cbdos::files::lang::Str::SORT_NAME);
        if (m_sortMode == SortMode::Size) {
            sortTxt = cbdos::files::lang::tr(cbdos::files::lang::Str::SORT_SIZE);
        } else if (m_sortMode == SortMode::Type) {
            sortTxt = cbdos::files::lang::tr(cbdos::files::lang::Str::SORT_TYPE);
        }
        lv_label_set_text_fmt(m_lblSort, "%s %s", LV_SYMBOL_SHUFFLE, sortTxt);
    }

    if (m_btnForensic && lv_obj_is_valid(m_btnForensic)) {
        lv_obj_t* icon = lv_obj_get_child(m_btnForensic, 0);
        if (m_forensicMode) {
            lv_obj_set_style_bg_color(m_btnForensic, lv_color_hex(0x5C2B09), 0);
            lv_obj_set_style_border_color(m_btnForensic, lv_color_hex(kForensicAccent), 0);
            lv_obj_set_style_border_width(m_btnForensic, 1, 0);
            if (icon) lv_obj_set_style_text_color(icon, lv_color_hex(kForensicAccent), 0);
        } else {
            lv_obj_set_style_bg_color(m_btnForensic, lv_color_hex(kChipInactiveBg), 0);
            lv_obj_set_style_border_color(m_btnForensic, lv_color_hex(kPanelInactiveBorder), 0);
            lv_obj_set_style_border_width(m_btnForensic, 1, 0);
            if (icon) lv_obj_set_style_text_color(icon, DefaultTheme::getMutedTextColor(), 0);
        }
    }
}

void FileManagerView::updatePaneVisuals(int paneIdx) {
    if (paneIdx < 0 || paneIdx > 1) return;
    PaneState& pane = m_panes[paneIdx];
    bool isActive = (paneIdx == m_activePane);

    if (pane.card && lv_obj_is_valid(pane.card)) {
        lv_obj_set_style_border_color(pane.card,
                                      isActive ? DefaultTheme::getPrimaryAccent() : lv_color_hex(kPanelInactiveBorder),
                                      0);
        lv_obj_set_style_border_width(pane.card, 1, 0);
    }

    bool usbMounted = cbdos::storage::getUsbStats().isMounted;
    if (pane.btnUsb && lv_obj_is_valid(pane.btnUsb)) {
        if (usbMounted) {
            lv_obj_remove_flag(pane.btnUsb, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(pane.btnUsb, LV_OBJ_FLAG_HIDDEN);
        }
    }

    auto styleUnitPill = [&](lv_obj_t* btn, bool selected) {
        if (!btn || !lv_obj_is_valid(btn)) return;
        lv_obj_t* lbl = lv_obj_get_child(btn, 0);
        if (selected) {
            lv_obj_set_style_bg_color(btn, lv_color_hex(kChipActiveBg), 0);
            lv_obj_set_style_border_color(btn, DefaultTheme::getPrimaryAccent(), 0);
            if (lbl) lv_obj_set_style_text_color(lbl, DefaultTheme::getPrimaryAccent(), 0);
        } else {
            lv_obj_set_style_bg_color(btn, lv_color_hex(kChipInactiveBg), 0);
            lv_obj_set_style_border_color(btn, lv_color_hex(kPanelInactiveBorder), 0);
            if (lbl) lv_obj_set_style_text_color(lbl, DefaultTheme::getMutedTextColor(), 0);
        }
    };

    styleUnitPill(pane.btnSd, pane.storage == cbdos::storage::StorageType::SdCard);
    styleUnitPill(pane.btnFlash, pane.storage == cbdos::storage::StorageType::InternalFlash);
    styleUnitPill(pane.btnUsb, pane.storage == cbdos::storage::StorageType::UsbDrive);

    if (pane.selectedIndex >= 0 && pane.selectedIndex < static_cast<int>(pane.rowObjs.size())) {
        applyRowSelectionStyle(paneIdx, pane.selectedIndex, true);
    }
}

void FileManagerView::updatePanePathLabel(int paneIdx) {
    PaneState& pane = m_panes[paneIdx];
    if (!pane.pathLabel || !lv_obj_is_valid(pane.pathLabel)) return;
    std::string text = pane.currentPath;
    if (m_forensicMode) {
        text += " [REC]";
    }
    lv_label_set_text(pane.pathLabel, text.c_str());
    lv_obj_set_style_text_color(pane.pathLabel,
                                m_forensicMode ? lv_color_hex(kForensicAccent) : DefaultTheme::getTextColor(),
                                0);
}

void FileManagerView::updatePaneStorageBar(int paneIdx) {
    PaneState& pane = m_panes[paneIdx];
    if (!pane.usageBar || !pane.usageLabel ||
        !lv_obj_is_valid(pane.usageBar) || !lv_obj_is_valid(pane.usageLabel)) {
        return;
    }

    cbdos::storage::StorageStats stats = getStatsForStorage(pane.storage);
    if (!stats.isMounted || stats.totalBytes == 0) {
        lv_bar_set_value(pane.usageBar, 0, LV_ANIM_OFF);
        std::string msg = "Sin " + getUnitShortName(pane.storage);
        lv_label_set_text(pane.usageLabel, msg.c_str());
        lv_obj_set_style_bg_color(pane.usageBar, lv_color_hex(kPanelInactiveBorder), LV_PART_INDICATOR);
        return;
    }

    int pct = static_cast<int>((stats.usedBytes * 100ULL) / stats.totalBytes);
    pct = std::clamp(pct, 0, 100);
    lv_bar_set_value(pane.usageBar, pct, LV_ANIM_OFF);

    lv_color_t barColor = DefaultTheme::getPrimaryAccent();
    if (pct > 92) {
        barColor = lv_color_hex(kDangerAccent);
    } else if (pct > 80) {
        barColor = lv_color_hex(kForensicAccent);
    }
    lv_obj_set_style_bg_color(pane.usageBar, barColor, LV_PART_INDICATOR);

    std::string info = formatBytesCompact(stats.freeBytes) + " / " + formatBytesCompact(stats.totalBytes);
    lv_label_set_text(pane.usageLabel, info.c_str());
}

void FileManagerView::sortEntries(std::vector<cbdos::storage::FileEntry>& entries) const {
    std::sort(entries.begin(), entries.end(), [this](const cbdos::storage::FileEntry& a,
                                                     const cbdos::storage::FileEntry& b) {
        if (a.isDirectory != b.isDirectory) {
            return a.isDirectory > b.isDirectory;
        }
        if (m_sortMode == SortMode::Size && !a.isDirectory) {
            if (a.size != b.size) return a.size > b.size;
        } else if (m_sortMode == SortMode::Type && !a.isDirectory) {
            std::string extA = getExtensionLower(a.name);
            std::string extB = getExtensionLower(b.name);
            if (extA != extB) return extA < extB;
        }
        return toLowerCopy(a.name) < toLowerCopy(b.name);
    });
}

void FileManagerView::refreshPane(int paneIdx) {
    if (paneIdx < 0 || paneIdx > 1) return;
    PaneState& pane = m_panes[paneIdx];
    if (!pane.listContainer || !lv_obj_is_valid(pane.listContainer)) return;

    lv_obj_clean(pane.listContainer);
    pane.rowObjs.clear();
    pane.entries.clear();
    pane.selectedIndex = -1;

    std::string queryPath = buildFullPath(pane.storage, pane.currentPath);
    pane.entries = cbdos::storage::listDir(queryPath.c_str(), m_forensicMode);
    sortEntries(pane.entries);

    updatePanePathLabel(paneIdx);
    updatePaneStorageBar(paneIdx);
    updatePaneVisuals(paneIdx);

    if (pane.entries.empty()) {
        lv_obj_t* emptyLbl = lv_label_create(pane.listContainer);
        lv_label_set_text(emptyLbl,
                          m_forensicMode ? cbdos::files::lang::tr(cbdos::files::lang::Str::EMPTY_DEL)
                                         : cbdos::files::lang::tr(cbdos::files::lang::Str::EMPTY));
        lv_obj_set_style_text_color(emptyLbl, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(emptyLbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_margin_top(emptyLbl, 16, 0);
        lv_obj_align(emptyLbl, LV_ALIGN_CENTER, 0, 0);
        updateActionBarState();
        return;
    }

    pane.rowObjs.reserve(pane.entries.size());

    for (size_t i = 0; i < pane.entries.size(); ++i) {
        const auto& item = pane.entries[i];

        lv_obj_t* row = lv_obj_create(pane.listContainer);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_height(row, 32);
        lv_obj_set_style_radius(row, 6, 0);
        lv_obj_set_style_pad_hor(row, 6, 0);
        lv_obj_set_style_pad_ver(row, 2, 0);
        lv_obj_set_style_pad_column(row, 6, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        DefaultTheme::disableScroll(row);

        if (item.isDeleted) {
            lv_obj_set_style_bg_color(row, lv_color_hex(kForensicBg), 0);
            lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
            lv_obj_set_style_border_color(row, lv_color_hex(kForensicAccent), 0);
            lv_obj_set_style_border_width(row, 1, 0);
        } else {
            lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(row, 0, 0);
        }

        const char* icon = LV_SYMBOL_FILE;
        uint32_t iconColor = 0xFFFFFF;
        if (item.isDeleted) {
            icon = LV_SYMBOL_TRASH;
            iconColor = kForensicAccent;
        } else {
            getFileIconAndColor(item.name, item.isDirectory, &icon, &iconColor);
        }

        lv_obj_t* iconLbl = lv_label_create(row);
        lv_label_set_text(iconLbl, icon);
        lv_obj_set_width(iconLbl, 18);
        lv_obj_set_style_text_align(iconLbl, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_color(iconLbl, lv_color_hex(iconColor), 0);
        lv_obj_set_style_text_font(iconLbl, &lv_font_montserrat_14, 0);

        lv_obj_t* nameLbl = lv_label_create(row);
        std::string displayName = item.isDeleted ? ("[REC] " + item.name) : item.name;
        lv_label_set_text(nameLbl, displayName.c_str());
        lv_obj_set_flex_grow(nameLbl, 1);
        lv_label_set_long_mode(nameLbl, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_color(nameLbl,
                                    item.isDeleted ? lv_color_hex(kForensicAccent) : DefaultTheme::getTextColor(),
                                    0);
        lv_obj_set_style_text_font(nameLbl, &lv_font_montserrat_12, 0);

        lv_obj_t* sizeLbl = lv_label_create(row);
        lv_obj_set_width(sizeLbl, LV_SIZE_CONTENT);
        if (item.isDirectory) {
            lv_label_set_text(sizeLbl, cbdos::files::lang::tr(cbdos::files::lang::Str::DIR));
        } else {
            lv_label_set_text(sizeLbl, formatBytesCompact(item.size).c_str());
        }
        lv_obj_set_style_text_color(sizeLbl, DefaultTheme::getMutedTextColor(), 0);
        lv_obj_set_style_text_font(sizeLbl, &lv_font_montserrat_12, 0);

        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        auto* ctx = new RowClickContext{this, paneIdx, static_cast<int>(i)};
        lv_obj_add_event_cb(row, rowClickCb, LV_EVENT_CLICKED, ctx);
        lv_obj_add_event_cb(row, freeRowCtxCb, LV_EVENT_DELETE, ctx);

        pane.rowObjs.push_back(row);
    }

    updateActionBarState();
}

void FileManagerView::refreshAll() {
    refreshPane(0);
    refreshPane(1);
    updateToolbarState();
    updateActionBarState();
}

void FileManagerView::applyRowSelectionStyle(int paneIdx, int rowIdx, bool selected) {
    if (paneIdx < 0 || paneIdx > 1) return;
    PaneState& pane = m_panes[paneIdx];
    if (rowIdx < 0 || rowIdx >= static_cast<int>(pane.rowObjs.size())) return;

    lv_obj_t* row = pane.rowObjs[rowIdx];
    if (!row || !lv_obj_is_valid(row)) return;

    bool isDeleted = (rowIdx < static_cast<int>(pane.entries.size())) && pane.entries[rowIdx].isDeleted;
    if (selected) {
        lv_obj_set_style_bg_color(row, lv_color_hex(isDeleted ? 0x4A2B12 : kRowSelectedBg), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_border_color(row,
                                      (paneIdx == m_activePane) ? DefaultTheme::getPrimaryAccent()
                                                                : lv_color_hex(kRowSelectedInactive),
                                      0);
    } else if (isDeleted) {
        lv_obj_set_style_bg_color(row, lv_color_hex(kForensicBg), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(kForensicAccent), 0);
        lv_obj_set_style_border_width(row, 1, 0);
    } else {
        lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(row, 0, 0);
    }
}

void FileManagerView::setActivePane(int paneIdx) {
    if (paneIdx < 0 || paneIdx > 1) return;
    if (m_activePane == paneIdx) return;

    int prev = m_activePane;
    m_activePane = paneIdx;
    updatePaneVisuals(prev);
    updatePaneVisuals(m_activePane);
    updateActionBarState();
}

void FileManagerView::selectRow(int paneIdx, int rowIdx) {
    if (paneIdx < 0 || paneIdx > 1) return;
    PaneState& pane = m_panes[paneIdx];
    if (rowIdx < 0 || rowIdx >= static_cast<int>(pane.entries.size())) return;

    if (pane.selectedIndex != rowIdx) {
        if (pane.selectedIndex >= 0) {
            applyRowSelectionStyle(paneIdx, pane.selectedIndex, false);
        }
        pane.selectedIndex = rowIdx;
    }
    applyRowSelectionStyle(paneIdx, rowIdx, true);
    updateActionBarState();
}

void FileManagerView::updateActionBarState() {
    PaneState& pane = m_panes[m_activePane];
    bool hasSel = (pane.selectedIndex >= 0 && pane.selectedIndex < static_cast<int>(pane.entries.size()));
    bool isDir = hasSel && pane.entries[pane.selectedIndex].isDirectory;
    bool isDel = hasSel && pane.entries[pane.selectedIndex].isDeleted;

    bool canFileTransfer = hasSel && !isDir && !isDel;
    bool canDelete = hasSel && !isDel;
    bool canMkdir = getStatsForStorage(pane.storage).isMounted;

    setActionButtonEnabled(m_btnOpen, hasSel, kChipActiveBg, 0x00F5D4, 0x00F5D4);
    setActionButtonEnabled(m_btnCopy, canFileTransfer, kChipActiveBg, 0x38BDF8, 0xF1F5F9);
    setActionButtonEnabled(m_btnMove, canFileTransfer, kChipActiveBg, 0xA855F7, 0xF1F5F9);
    setActionButtonEnabled(m_btnMkdir, canMkdir, kChipActiveBg, kPanelInactiveBorder, 0xF1F5F9);
    setActionButtonEnabled(m_btnDelete, canDelete, kDangerBg, kDangerAccent, kDangerAccent);
}

// ── Navegación y acciones ────────────────────────────────────────────────────

void FileManagerView::switchPaneStorage(int paneIdx, cbdos::storage::StorageType type) {
    if (paneIdx < 0 || paneIdx > 1) return;
    setActivePane(paneIdx);
    if (m_panes[paneIdx].storage != type) {
        m_panes[paneIdx].storage = type;
        m_panes[paneIdx].currentPath = "/";
        refreshPane(paneIdx);
    }
}

void FileManagerView::navigateUp(int paneIdx) {
    if (paneIdx < 0 || paneIdx > 1) return;
    setActivePane(paneIdx);

    PaneState& pane = m_panes[paneIdx];
    if (pane.currentPath == "/" || pane.currentPath.empty()) {
        UIManager::showToast("Ya estas en la raiz");
        return;
    }

    size_t lastSlash = pane.currentPath.rfind('/');
    if (lastSlash == 0 || lastSlash == std::string::npos) {
        pane.currentPath = "/";
    } else {
        pane.currentPath = pane.currentPath.substr(0, lastSlash);
    }
    refreshPane(paneIdx);
}

void FileManagerView::openSelectedInActivePane() {
    PaneState& pane = m_panes[m_activePane];
    if (pane.selectedIndex < 0 || pane.selectedIndex >= static_cast<int>(pane.entries.size())) {
        UIManager::showToast(cbdos::files::lang::tr(cbdos::files::lang::Str::NO_SELECTION));
        return;
    }

    const cbdos::storage::FileEntry item = pane.entries[pane.selectedIndex];

    if (item.isDeleted) {
        showRecoveryModal(m_activePane, item);
        return;
    }

    if (item.isDirectory) {
        if (pane.currentPath == "/") {
            pane.currentPath = "/" + item.name;
        } else {
            pane.currentPath = pane.currentPath + "/" + item.name;
        }
        refreshPane(m_activePane);
        return;
    }

    std::string fullFilePath = buildFullPath(pane.storage, pane.currentPath, item.name);
    std::string ext = getExtensionLower(item.name);

    if (ext == ".jpg" || ext == ".jpeg" || ext == ".bin" || ext == ".raw") {
        if (pane.storage == cbdos::storage::StorageType::SdCard) {
            std::string relPath = (pane.currentPath == "/") ? ("/" + item.name) : (pane.currentPath + "/" + item.name);
            std::string lvglPath = "A:" + relPath;
            UIManager::getInstance().pushView(std::make_shared<GalleryView>(lvglPath, item.name));
        } else {
            UIManager::getInstance().pushView(std::make_shared<GalleryView>(fullFilePath, item.name));
        }
    } else if (ext == ".txt" || ext == ".json" || ext == ".ini" || ext == ".enc" ||
               ext == ".log" || ext == ".csv" || ext == ".md" || ext == ".c" ||
               ext == ".h" || ext == ".cpp") {
        UIManager::showToast("Abriendo en Editor...");
        UIManager::getInstance().pushView(std::make_shared<TextEditorView>(fullFilePath));
    } else if (ext == ".lua") {
        UIManager::showToast("Abriendo en Lua Runner...");
        UIManager::getInstance().pushView(std::make_shared<LuaRunnerView>(fullFilePath));
    } else if (ext == ".mp3" || ext == ".wav") {
        UIManager::showToast("Abriendo reproductor de musica...");
        UIManager::getInstance().pushView(std::make_shared<MusicPlayerView>());
    } else if (ext == ".wad" || ext == ".gbc" || ext == ".gb") {
#if CBDOS_FEATURE_CARTRIDGE
        UIManager::showToast("Abriendo Cartuchos...");
        UIManager::getInstance().pushView(std::make_shared<CartridgeView>());
#else
        UIManager::showToast("Cartuchos no disponibles en este perfil");
#endif
    } else {
        char msg[96];
        snprintf(msg, sizeof(msg), "%s (%s)", item.name.c_str(), formatBytes(item.size).c_str());
        UIManager::showToast(msg);
    }
}

void FileManagerView::copySelectedToOtherPane() {
    int srcIdx = m_activePane;
    int dstIdx = 1 - srcIdx;
    PaneState& src = m_panes[srcIdx];
    PaneState& dst = m_panes[dstIdx];

    if (src.selectedIndex < 0 || src.selectedIndex >= static_cast<int>(src.entries.size())) {
        UIManager::showToast(cbdos::files::lang::tr(cbdos::files::lang::Str::NO_SELECTION));
        return;
    }

    const auto& entry = src.entries[src.selectedIndex];
    if (entry.isDeleted) return;
    if (entry.isDirectory) {
        UIManager::showToast(cbdos::files::lang::tr(cbdos::files::lang::Str::DIR_OP_UNSUPPORTED));
        return;
    }

    std::string srcPath = buildFullPath(src.storage, src.currentPath, entry.name);
    std::string dstPath = buildFullPath(dst.storage, dst.currentPath, entry.name);
    if (srcPath == dstPath) {
        UIManager::showToast(cbdos::files::lang::tr(cbdos::files::lang::Str::SAME_PATH_ERR));
        return;
    }

    if (cbdos::storage::copyFile(srcPath.c_str(), dstPath.c_str())) {
        UIManager::showToast(cbdos::files::lang::tr(cbdos::files::lang::Str::COPY_OK));
        refreshPane(dstIdx);
    } else {
        UIManager::showToast("Error al copiar archivo");
    }
}

void FileManagerView::moveSelectedToOtherPane() {
    int srcIdx = m_activePane;
    int dstIdx = 1 - srcIdx;
    PaneState& src = m_panes[srcIdx];
    PaneState& dst = m_panes[dstIdx];

    if (src.selectedIndex < 0 || src.selectedIndex >= static_cast<int>(src.entries.size())) {
        UIManager::showToast(cbdos::files::lang::tr(cbdos::files::lang::Str::NO_SELECTION));
        return;
    }

    const auto& entry = src.entries[src.selectedIndex];
    if (entry.isDeleted) return;
    if (entry.isDirectory) {
        UIManager::showToast(cbdos::files::lang::tr(cbdos::files::lang::Str::DIR_OP_UNSUPPORTED));
        return;
    }

    std::string srcPath = buildFullPath(src.storage, src.currentPath, entry.name);
    std::string dstPath = buildFullPath(dst.storage, dst.currentPath, entry.name);
    if (srcPath == dstPath) {
        UIManager::showToast(cbdos::files::lang::tr(cbdos::files::lang::Str::SAME_PATH_ERR));
        return;
    }

    if (!cbdos::storage::copyFile(srcPath.c_str(), dstPath.c_str())) {
        UIManager::showToast("Error al mover (copia fallida)");
        return;
    }

    if (!cbdos::storage::deleteFile(srcPath.c_str())) {
        UIManager::showToast("Copiado, pero no se pudo borrar origen");
        refreshAll();
        return;
    }

    UIManager::showToast(cbdos::files::lang::tr(cbdos::files::lang::Str::MOVE_OK));
    refreshAll();
}

void FileManagerView::cycleSortMode() {
    if (m_sortMode == SortMode::Name) {
        m_sortMode = SortMode::Size;
    } else if (m_sortMode == SortMode::Size) {
        m_sortMode = SortMode::Type;
    } else {
        m_sortMode = SortMode::Name;
    }
    refreshAll();
}

void FileManagerView::toggleDualPane() {
    m_dualPane = !m_dualPane;
    applyDualPaneLayout();
    updateToolbarState();
    UIManager::showToast(m_dualPane ? cbdos::files::lang::tr(cbdos::files::lang::Str::PANE_DUAL)
                                    : cbdos::files::lang::tr(cbdos::files::lang::Str::PANE_SINGLE));
}

void FileManagerView::toggleForensicMode() {
    m_forensicMode = !m_forensicMode;
    refreshAll();
    UIManager::showToast(m_forensicMode ? "Modo Forense: Escaneo activado" : "Modo Normal: Vista limpia");
}

void FileManagerView::closeActiveModal() {
    UIManager::closeKeyboard();
    m_mkdirTa = nullptr;
    if (m_modalMask && lv_obj_is_valid(m_modalMask)) {
        lv_obj_delete(m_modalMask);
        m_modalMask = nullptr;
    }
}

// ── Modales ──────────────────────────────────────────────────────────────────

void FileManagerView::showDeleteConfirmModal(int paneIdx, const cbdos::storage::FileEntry& file) {
    closeActiveModal();

    auto caps = cbdos::display::getCapabilities();
    UiMetrics m = UiMetrics::current();
    std::string itemFullPath = buildFullPath(m_panes[paneIdx].storage, m_panes[paneIdx].currentPath, file.name);

    m_modalMask = lv_obj_create(lv_layer_top());
    lv_obj_set_size(m_modalMask, caps.width, caps.height);
    lv_obj_set_pos(m_modalMask, 0, 0);
    lv_obj_set_style_bg_color(m_modalMask, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_modalMask, LV_OPA_80, 0);
    lv_obj_set_style_border_width(m_modalMask, 0, 0);
    lv_obj_set_style_pad_all(m_modalMask, 0, 0);

    lv_obj_t* modal = lv_obj_create(m_modalMask);
    applyAdaptiveModalSize(modal, m, 400, 300);
    DefaultTheme::applyRaisedCard(modal, 16);
    lv_obj_center(modal);
    lv_obj_set_flex_flow(modal, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(modal, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(modal, 16, 0);
    lv_obj_set_style_pad_row(modal, 12, 0);
    DefaultTheme::disableScroll(modal);

    lv_obj_t* title = lv_label_create(modal);
    lv_label_set_text_fmt(title, "%s %s", LV_SYMBOL_WARNING, cbdos::files::lang::tr(cbdos::files::lang::Str::DEL_TITLE));
    lv_obj_set_style_text_color(title, lv_color_hex(kDangerAccent), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);

    char msgBuf[220];
    snprintf(msgBuf, sizeof(msgBuf), "Eliminar permanentemente?\n%s", itemFullPath.c_str());
    lv_obj_t* msg = lv_label_create(modal);
    lv_label_set_text(msg, msgBuf);
    lv_label_set_long_mode(msg, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(msg, LV_PCT(100));
    lv_obj_set_style_text_align(msg, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(msg, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(msg, &lv_font_montserrat_12, 0);

    lv_obj_t* btnCont = lv_obj_create(modal);
    lv_obj_set_width(btnCont, LV_PCT(100));
    lv_obj_set_height(btnCont, 38);
    lv_obj_set_style_bg_opa(btnCont, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btnCont, 0, 0);
    lv_obj_set_flex_flow(btnCont, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(btnCont, 0, 0);
    lv_obj_set_style_pad_column(btnCont, 8, 0);
    DefaultTheme::disableScroll(btnCont);

    auto* ctx = new ModalContext{this, paneIdx, file, itemFullPath, m_modalMask};
    lv_obj_add_event_cb(m_modalMask, freeModalCtxCb, LV_EVENT_DELETE, ctx);

    lv_obj_t* btnCancel = lv_button_create(btnCont);
    lv_obj_set_flex_grow(btnCancel, 1);
    lv_obj_set_height(btnCancel, 36);
    DefaultTheme::applyButton(btnCancel, 8);
    lv_obj_t* lblC = lv_label_create(btnCancel);
    lv_label_set_text(lblC, cbdos::files::lang::tr(cbdos::files::lang::Str::CANCEL));
    lv_obj_set_style_text_color(lblC, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(lblC, &lv_font_montserrat_12, 0);
    lv_obj_center(lblC);
    lv_obj_add_event_cb(btnCancel, modalCancelCb, LV_EVENT_CLICKED, ctx);

    lv_obj_t* btnDel = lv_button_create(btnCont);
    lv_obj_set_flex_grow(btnDel, 1);
    lv_obj_set_height(btnDel, 36);
    DefaultTheme::applyButton(btnDel, 8);
    lv_obj_set_style_bg_color(btnDel, lv_color_hex(kDangerAccent), 0);
    lv_obj_t* lblD = lv_label_create(btnDel);
    lv_label_set_text(lblD, cbdos::files::lang::tr(cbdos::files::lang::Str::DEL_BTN));
    lv_obj_set_style_text_color(lblD, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(lblD, &lv_font_montserrat_12, 0);
    lv_obj_center(lblD);
    lv_obj_add_event_cb(btnDel, modalConfirmDeleteCb, LV_EVENT_CLICKED, ctx);
}

void FileManagerView::showRecoveryModal(int paneIdx, const cbdos::storage::FileEntry& file) {
    closeActiveModal();

    auto caps = cbdos::display::getCapabilities();
    UiMetrics m = UiMetrics::current();
    std::string itemFullPath = buildFullPath(m_panes[paneIdx].storage, m_panes[paneIdx].currentPath, file.name);

    m_modalMask = lv_obj_create(lv_layer_top());
    lv_obj_set_size(m_modalMask, caps.width, caps.height);
    lv_obj_set_pos(m_modalMask, 0, 0);
    lv_obj_set_style_bg_color(m_modalMask, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_modalMask, LV_OPA_80, 0);
    lv_obj_set_style_border_width(m_modalMask, 0, 0);
    lv_obj_set_style_pad_all(m_modalMask, 0, 0);

    lv_obj_t* modal = lv_obj_create(m_modalMask);
    applyAdaptiveModalSize(modal, m, 400, 360);
    DefaultTheme::applyRaisedCard(modal, 16);
    lv_obj_center(modal);
    lv_obj_set_flex_flow(modal, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(modal, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(modal, 16, 0);
    lv_obj_set_style_pad_row(modal, 10, 0);
    DefaultTheme::disableScroll(modal);

    lv_obj_t* title = lv_label_create(modal);
    lv_label_set_text_fmt(title, "%s %s", LV_SYMBOL_EYE_OPEN, cbdos::files::lang::tr(cbdos::files::lang::Str::FOR_TITLE));
    lv_obj_set_style_text_color(title, lv_color_hex(kForensicAccent), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);

    char msgBuf[220];
    snprintf(msgBuf, sizeof(msgBuf), "Archivo eliminado detectado:\n%s\nTamano: %s\nCluster FAT: #%u",
             file.name.c_str(), formatBytes(file.size).c_str(), (unsigned)file.startCluster);
    lv_obj_t* msg = lv_label_create(modal);
    lv_label_set_text(msg, msgBuf);
    lv_label_set_long_mode(msg, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(msg, LV_PCT(100));
    lv_obj_set_style_text_align(msg, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_color(msg, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(msg, &lv_font_montserrat_12, 0);

    auto* ctx = new ModalContext{this, paneIdx, file, itemFullPath, m_modalMask};
    lv_obj_add_event_cb(m_modalMask, freeModalCtxCb, LV_EVENT_DELETE, ctx);

    lv_obj_t* btnBackup = lv_button_create(modal);
    lv_obj_set_width(btnBackup, LV_PCT(100));
    lv_obj_set_height(btnBackup, 36);
    DefaultTheme::applyButton(btnBackup, 8);
    lv_obj_set_style_bg_color(btnBackup, lv_color_hex(0x0284C7), 0);
    lv_obj_t* lblB = lv_label_create(btnBackup);
    lv_label_set_text_fmt(lblB, "%s %s", LV_SYMBOL_SAVE, cbdos::files::lang::tr(cbdos::files::lang::Str::BACKUP_FLASH));
    lv_obj_set_style_text_font(lblB, &lv_font_montserrat_12, 0);
    lv_obj_center(lblB);
    lv_obj_add_event_cb(btnBackup, [](lv_event_t* e) {
        auto* pCtx = static_cast<ModalContext*>(lv_event_get_user_data(e));
        if (!pCtx) return;
        std::string dst = "/spiffs/" + pCtx->fileEntry.name;
        if (cbdos::storage::recoverFile(pCtx->fullPath.c_str(), dst.c_str())) {
            UIManager::showToast("Copiado con exito a Flash!");
            if (pCtx->view) pCtx->view->refreshAll();
        } else {
            UIManager::showToast("Error al volcar backup a Flash");
        }
        if (pCtx->view) pCtx->view->m_modalMask = nullptr;
        if (pCtx->mask && lv_obj_is_valid(pCtx->mask)) lv_obj_delete_async(pCtx->mask);
    }, LV_EVENT_CLICKED, ctx);

    lv_obj_t* btnUndelete = lv_button_create(modal);
    lv_obj_set_width(btnUndelete, LV_PCT(100));
    lv_obj_set_height(btnUndelete, 36);
    DefaultTheme::applyButton(btnUndelete, 8);
    lv_obj_set_style_bg_color(btnUndelete, lv_color_hex(0x059669), 0);
    lv_obj_t* lblU = lv_label_create(btnUndelete);
    lv_label_set_text_fmt(lblU, "%s %s", LV_SYMBOL_REFRESH, cbdos::files::lang::tr(cbdos::files::lang::Str::RESTORE_SD));
    lv_obj_set_style_text_font(lblU, &lv_font_montserrat_12, 0);
    lv_obj_center(lblU);
    lv_obj_add_event_cb(btnUndelete, [](lv_event_t* e) {
        auto* pCtx = static_cast<ModalContext*>(lv_event_get_user_data(e));
        if (!pCtx) return;
        if (cbdos::storage::undeleteFile(pCtx->fullPath.c_str())) {
            UIManager::showToast("Entrada FAT restaurada con exito!");
            if (pCtx->view) pCtx->view->refreshPane(pCtx->paneIdx);
        } else {
            UIManager::showToast("Error al restaurar entrada FAT");
        }
        if (pCtx->view) pCtx->view->m_modalMask = nullptr;
        if (pCtx->mask && lv_obj_is_valid(pCtx->mask)) lv_obj_delete_async(pCtx->mask);
    }, LV_EVENT_CLICKED, ctx);

    lv_obj_t* btnClose = lv_button_create(modal);
    lv_obj_set_width(btnClose, LV_PCT(100));
    lv_obj_set_height(btnClose, 36);
    DefaultTheme::applyButton(btnClose, 8);
    lv_obj_t* lblCl = lv_label_create(btnClose);
    lv_label_set_text(lblCl, cbdos::files::lang::tr(cbdos::files::lang::Str::CLOSE));
    lv_obj_set_style_text_font(lblCl, &lv_font_montserrat_12, 0);
    lv_obj_center(lblCl);
    lv_obj_add_event_cb(btnClose, modalCancelCb, LV_EVENT_CLICKED, ctx);
}

void FileManagerView::showMkdirModal() {
    closeActiveModal();

    auto caps = cbdos::display::getCapabilities();
    UiMetrics m = UiMetrics::current();

    m_modalMask = lv_obj_create(lv_layer_top());
    lv_obj_set_size(m_modalMask, caps.width, caps.height);
    lv_obj_set_pos(m_modalMask, 0, 0);
    lv_obj_set_style_bg_color(m_modalMask, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_modalMask, LV_OPA_80, 0);
    lv_obj_set_style_border_width(m_modalMask, 0, 0);
    lv_obj_set_style_pad_all(m_modalMask, 0, 0);

    lv_obj_t* modal = lv_obj_create(m_modalMask);
    applyAdaptiveModalSize(modal, m, 380, 220);
    DefaultTheme::applyRaisedCard(modal, 14);
    lv_obj_align(modal, LV_ALIGN_TOP_MID, 0, 20);
    lv_obj_set_flex_flow(modal, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(modal, 14, 0);
    lv_obj_set_style_pad_row(modal, 10, 0);
    DefaultTheme::disableScroll(modal);

    lv_obj_t* title = lv_label_create(modal);
    lv_label_set_text_fmt(title, "%s %s", LV_SYMBOL_DIRECTORY,
                          cbdos::files::lang::tr(cbdos::files::lang::Str::NEW_DIR_TITLE));
    lv_obj_set_style_text_color(title, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_14, 0);

    m_mkdirTa = lv_textarea_create(modal);
    lv_obj_set_width(m_mkdirTa, LV_PCT(100));
    lv_textarea_set_one_line(m_mkdirTa, true);
    lv_textarea_set_placeholder_text(m_mkdirTa,
                                     cbdos::files::lang::tr(cbdos::files::lang::Str::NEW_DIR_PLACEHOLDER));
    DefaultTheme::applyTextArea(m_mkdirTa, 8);
    lv_obj_set_style_text_font(m_mkdirTa, &lv_font_montserrat_12, 0);

    lv_obj_t* btnRow = lv_obj_create(modal);
    lv_obj_set_width(btnRow, LV_PCT(100));
    lv_obj_set_height(btnRow, 36);
    lv_obj_set_style_bg_opa(btnRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btnRow, 0, 0);
    lv_obj_set_style_pad_all(btnRow, 0, 0);
    lv_obj_set_style_pad_column(btnRow, 8, 0);
    lv_obj_set_flex_flow(btnRow, LV_FLEX_FLOW_ROW);
    DefaultTheme::disableScroll(btnRow);

    auto* ctx = new ModalContext{this, m_activePane, {}, "", m_modalMask};
    lv_obj_add_event_cb(m_modalMask, freeModalCtxCb, LV_EVENT_DELETE, ctx);

    lv_obj_t* btnCancel = lv_button_create(btnRow);
    lv_obj_set_flex_grow(btnCancel, 1);
    lv_obj_set_height(btnCancel, 34);
    DefaultTheme::applyButton(btnCancel, 8);
    lv_obj_t* lblC = lv_label_create(btnCancel);
    lv_label_set_text(lblC, cbdos::files::lang::tr(cbdos::files::lang::Str::CANCEL));
    lv_obj_set_style_text_color(lblC, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(lblC, &lv_font_montserrat_12, 0);
    lv_obj_center(lblC);
    lv_obj_add_event_cb(btnCancel, modalCancelCb, LV_EVENT_CLICKED, ctx);

    lv_obj_t* btnCreate = lv_button_create(btnRow);
    lv_obj_set_flex_grow(btnCreate, 1);
    lv_obj_set_height(btnCreate, 34);
    DefaultTheme::applyButton(btnCreate, 8);
    lv_obj_set_style_bg_color(btnCreate, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_t* lblCr = lv_label_create(btnCreate);
    lv_label_set_text(lblCr, cbdos::files::lang::tr(cbdos::files::lang::Str::CREATE));
    lv_obj_set_style_text_color(lblCr, lv_color_hex(0x000000), 0);
    lv_obj_set_style_text_font(lblCr, &lv_font_montserrat_12, 0);
    lv_obj_center(lblCr);
    lv_obj_add_event_cb(btnCreate, modalConfirmMkdirCb, LV_EVENT_CLICKED, ctx);

    UIManager::attachKeyboard(m_mkdirTa, {
        .autoCloseOnSubmit = true,
        .onSubmit = [this](const char*) {
            this->confirmMkdir();
        }
    });
    UIManager::openKeyboard(m_mkdirTa);
}

void FileManagerView::confirmMkdir() {
    if (!m_mkdirTa || !lv_obj_is_valid(m_mkdirTa)) return;

    const char* raw = lv_textarea_get_text(m_mkdirTa);
    std::string name = raw ? raw : "";
    while (!name.empty() && std::isspace(static_cast<unsigned char>(name.front()))) name.erase(name.begin());
    while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back()))) name.pop_back();

    if (name.empty() || name.find('/') != std::string::npos || name == "." || name == "..") {
        UIManager::showToast("Nombre de carpeta invalido");
        return;
    }

    PaneState& pane = m_panes[m_activePane];
    std::string fullPath = buildFullPath(pane.storage, pane.currentPath, name);
    bool ok = cbdos::storage::makeDir(fullPath.c_str());

    UIManager::closeKeyboard();
    m_mkdirTa = nullptr;
    if (m_modalMask && lv_obj_is_valid(m_modalMask)) {
        lv_obj_delete_async(m_modalMask);
        m_modalMask = nullptr;
    }

    if (ok) {
        UIManager::showToast("Carpeta creada");
        refreshPane(m_activePane);
    } else {
        UIManager::showToast("Error al crear carpeta");
    }
}

// ── Callbacks estáticos ──────────────────────────────────────────────────────

void FileManagerView::paneFocusCb(lv_event_t* e) {
    auto* ctx = static_cast<PaneActionContext*>(lv_event_get_user_data(e));
    if (ctx && ctx->view) {
        ctx->view->setActivePane(ctx->paneIdx);
    }
}

void FileManagerView::unitClickCb(lv_event_t* e) {
    auto* ctx = static_cast<UnitClickContext*>(lv_event_get_user_data(e));
    if (ctx && ctx->view) {
        ctx->view->switchPaneStorage(ctx->paneIdx, ctx->storage);
    }
}

void FileManagerView::btnUpClickCb(lv_event_t* e) {
    auto* ctx = static_cast<PaneActionContext*>(lv_event_get_user_data(e));
    if (ctx && ctx->view) {
        ctx->view->navigateUp(ctx->paneIdx);
    }
}

void FileManagerView::rowClickCb(lv_event_t* e) {
    auto* ctx = static_cast<RowClickContext*>(lv_event_get_user_data(e));
    if (!ctx || !ctx->view) return;

    FileManagerView* self = ctx->view;
    if (self->m_activePane == ctx->paneIdx &&
        self->m_panes[ctx->paneIdx].selectedIndex == ctx->rowIdx) {
        // 2do tap sobre el elemento ya seleccionado -> abrir / entrar
        self->openSelectedInActivePane();
        return;
    }

    self->setActivePane(ctx->paneIdx);
    self->selectRow(ctx->paneIdx, ctx->rowIdx);
}

void FileManagerView::btnToggleDualCb(lv_event_t* e) {
    auto* self = static_cast<FileManagerView*>(lv_event_get_user_data(e));
    if (self) self->toggleDualPane();
}

void FileManagerView::btnSortCb(lv_event_t* e) {
    auto* self = static_cast<FileManagerView*>(lv_event_get_user_data(e));
    if (self) self->cycleSortMode();
}

void FileManagerView::btnForensicCb(lv_event_t* e) {
    auto* self = static_cast<FileManagerView*>(lv_event_get_user_data(e));
    if (self) self->toggleForensicMode();
}

void FileManagerView::btnOpenCb(lv_event_t* e) {
    auto* self = static_cast<FileManagerView*>(lv_event_get_user_data(e));
    if (self) self->openSelectedInActivePane();
}

void FileManagerView::btnCopyCb(lv_event_t* e) {
    auto* self = static_cast<FileManagerView*>(lv_event_get_user_data(e));
    if (self) self->copySelectedToOtherPane();
}

void FileManagerView::btnMoveCb(lv_event_t* e) {
    auto* self = static_cast<FileManagerView*>(lv_event_get_user_data(e));
    if (self) self->moveSelectedToOtherPane();
}

void FileManagerView::btnMkdirCb(lv_event_t* e) {
    auto* self = static_cast<FileManagerView*>(lv_event_get_user_data(e));
    if (self) self->showMkdirModal();
}

void FileManagerView::btnDeleteCb(lv_event_t* e) {
    auto* self = static_cast<FileManagerView*>(lv_event_get_user_data(e));
    if (!self) return;
    PaneState& pane = self->m_panes[self->m_activePane];
    if (pane.selectedIndex < 0 || pane.selectedIndex >= static_cast<int>(pane.entries.size())) {
        UIManager::showToast(cbdos::files::lang::tr(cbdos::files::lang::Str::NO_SELECTION));
        return;
    }
    const auto& entry = pane.entries[pane.selectedIndex];
    if (entry.isDeleted) return;
    self->showDeleteConfirmModal(self->m_activePane, entry);
}

void FileManagerView::modalCancelCb(lv_event_t* e) {
    auto* ctx = static_cast<ModalContext*>(lv_event_get_user_data(e));
    if (!ctx) return;
    UIManager::closeKeyboard();
    if (ctx->view) {
        ctx->view->m_modalMask = nullptr;
        ctx->view->m_mkdirTa = nullptr;
    }
    if (ctx->mask && lv_obj_is_valid(ctx->mask)) {
        lv_obj_delete_async(ctx->mask);
    }
}

void FileManagerView::modalConfirmDeleteCb(lv_event_t* e) {
    auto* ctx = static_cast<ModalContext*>(lv_event_get_user_data(e));
    if (!ctx) return;
    bool ok = cbdos::storage::deleteFile(ctx->fullPath.c_str());
    if (ok) {
        UIManager::showToast("Elemento eliminado con exito");
        if (ctx->view) ctx->view->refreshPane(ctx->paneIdx);
    } else {
        UIManager::showToast("Error al eliminar elemento");
    }
    if (ctx->view) ctx->view->m_modalMask = nullptr;
    if (ctx->mask && lv_obj_is_valid(ctx->mask)) {
        lv_obj_delete_async(ctx->mask);
    }
}

void FileManagerView::modalConfirmMkdirCb(lv_event_t* e) {
    auto* ctx = static_cast<ModalContext*>(lv_event_get_user_data(e));
    if (ctx && ctx->view) {
        ctx->view->confirmMkdir();
    }
}

} // namespace ui
} // namespace cbdos
