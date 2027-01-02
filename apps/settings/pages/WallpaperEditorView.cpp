#include "WallpaperEditorView.hpp"
#include "UIManager.hpp"
#include "UiMetrics.hpp"
#include "themes/DefaultTheme.h"
#include "cbdos/display.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace cbdos {
namespace ui {

namespace {

constexpr float MIN_ZOOM = 1.0f;
constexpr float MAX_ZOOM = 3.5f;
constexpr float ZOOM_STEP = 0.25f;

inline float clampF(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

const char* modeName(WallpaperFitMode mode) {
    switch (mode) {
        case WallpaperFitMode::Cover:   return "Cubrir";
        case WallpaperFitMode::Contain: return "Ajustar";
        case WallpaperFitMode::Stretch: return "Estirar";
        default:                        return "Cubrir";
    }
}

lv_obj_t* createCompactBtn(lv_obj_t* parent, const char* text, int32_t height,
                           lv_event_cb_t cb, void* userData, int32_t radius = 10) {
    lv_obj_t* btn = lv_button_create(parent);
    lv_obj_set_height(btn, height);
    DefaultTheme::applyButton(btn, radius);
    lv_obj_set_style_pad_hor(btn, 8, 0);
    lv_obj_set_style_pad_ver(btn, 0, 0);
    DefaultTheme::disableScroll(btn);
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

WallpaperEditorView::WallpaperEditorView(const std::string& imagePath,
                                         std::function<void(bool)> onApplied)
    : BaseView("Ajustar Fondo", ViewMode::Solid),
      m_imagePath(imagePath),
      m_onApplied(std::move(onApplied)) {
}

WallpaperEditorView::~WallpaperEditorView() {
    cleanupResources();
}

void WallpaperEditorView::cleanupResources() {
    if (m_previewImg && lv_obj_is_valid(m_previewImg) && m_previewBuf) {
        lv_image_set_src(m_previewImg, nullptr);
    }
    if (m_previewBuf) {
        lv_draw_buf_destroy(m_previewBuf);
        m_previewBuf = nullptr;
    }
    m_previewW = 0;
    m_previewH = 0;
    WallpaperManager::freeDecodedImage(m_srcImg);
}

bool WallpaperEditorView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(m_container, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_bg_color(m_container, lv_color_hex(0x0B0E14), 0);
    lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 8, 0);
    lv_obj_set_style_pad_row(m_container, 6, 0);
    DefaultTheme::disableScroll(m_container);

    WallpaperManager::getTargetResolution(m_targetW, m_targetH);
    const auto caps = cbdos::display::getCapabilities();
    const uint32_t maxDim = caps.hasHardware2D ? 960u : 640u;

    if (!WallpaperManager::decodeImageCapped(m_imagePath, maxDim, m_srcImg)) {
        buildErrorState("No se pudo decodificar la imagen\n(JPG progresivo o formato invalido)");
        return true;
    }

    buildEditorUi();
    updateModeButtons();
    updateInfoLabel();
    refreshPreview();
    return true;
}

void WallpaperEditorView::buildErrorState(const char* message) {
    lv_obj_set_flex_align(m_container, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* card = lv_obj_create(m_container);
    lv_obj_set_width(card, LV_PCT(92));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(card, 14);
    lv_obj_set_style_pad_all(card, 18, 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(card, 12, 0);

    lv_obj_t* icon = lv_label_create(card);
    lv_label_set_text(icon, LV_SYMBOL_WARNING);
    lv_obj_set_style_text_color(icon, lv_color_hex(0xF87171), 0);
#if defined(LV_FONT_MONTSERRAT_20) && LV_FONT_MONTSERRAT_20
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_20, 0);
#else
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_16, 0);
#endif

    lv_obj_t* lbl = lv_label_create(card);
    lv_label_set_text(lbl, message);
    lv_obj_set_style_text_color(lbl, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_width(lbl, LV_PCT(100));

    lv_obj_t* backBtn = createCompactBtn(card, "Volver", 40, cancelBtnCb, this, 10);
    lv_obj_set_width(backBtn, 140);
}

void WallpaperEditorView::buildEditorUi() {
    const auto metrics = UiMetrics::current();
    lv_obj_update_layout(m_container);
    const int32_t containerH = lv_obj_get_content_height(m_container);
    const int32_t usableH = (containerH > 0) ? containerH : (static_cast<int32_t>(metrics.height) - 64);
    const int32_t btnH = metrics.isCompact() ? 34 : 40;
    const int32_t infoH = 18;
    const int32_t controlsH = btnH * 2 + 18;
    const int32_t availW = std::max<int32_t>(120, metrics.width - 24);
    const int32_t availH = std::max<int32_t>(120, usableH - controlsH - infoH - 28);

    // Calcular rectangulo de vista previa respetando la proporcion real de la pantalla
    const float targetAspect = (m_targetH > 0)
        ? (static_cast<float>(m_targetW) / static_cast<float>(m_targetH))
        : (320.0f / 480.0f);

    int32_t prevW = availW;
    int32_t prevH = static_cast<int32_t>(std::lround(static_cast<float>(prevW) / targetAspect));
    if (prevH > availH) {
        prevH = availH;
        prevW = static_cast<int32_t>(std::lround(static_cast<float>(prevH) * targetAspect));
    }
    prevW = std::max<int32_t>(64, prevW);
    prevH = std::max<int32_t>(64, prevH);

    m_previewW = static_cast<uint32_t>(prevW);
    m_previewH = static_cast<uint32_t>(prevH);

    // 1. Etiqueta superior con dimensiones originales y modo
    m_infoLbl = lv_label_create(m_container);
    lv_label_set_text(m_infoLbl, "");
    lv_obj_set_style_text_color(m_infoLbl, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(m_infoLbl, &lv_font_montserrat_12, 0);
    lv_obj_set_height(m_infoLbl, infoH);

    // 2. Contenedor central para la vista previa
    lv_obj_t* stage = lv_obj_create(m_container);
    lv_obj_set_width(stage, LV_PCT(100));
    lv_obj_set_flex_grow(stage, 1);
    lv_obj_set_style_bg_opa(stage, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(stage, 0, 0);
    lv_obj_set_style_pad_all(stage, 0, 0);
    DefaultTheme::disableScroll(stage);

    m_previewFrame = lv_obj_create(stage);
    lv_obj_set_size(m_previewFrame, prevW + 4, prevH + 4);
    lv_obj_center(m_previewFrame);
    lv_obj_set_style_bg_color(m_previewFrame, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(m_previewFrame, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m_previewFrame, 2, 0);
    lv_obj_set_style_border_color(m_previewFrame, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_set_style_radius(m_previewFrame, 6, 0);
    lv_obj_set_style_pad_all(m_previewFrame, 0, 0);
    lv_obj_add_flag(m_previewFrame, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(m_previewFrame, LV_OBJ_FLAG_GESTURE_BUBBLE);
    DefaultTheme::disableScroll(m_previewFrame);
    lv_obj_add_event_cb(m_previewFrame, previewTouchCb, LV_EVENT_PRESSED, this);
    lv_obj_add_event_cb(m_previewFrame, previewTouchCb, LV_EVENT_PRESSING, this);
    lv_obj_add_event_cb(m_previewFrame, previewTouchCb, LV_EVENT_RELEASED, this);
    lv_obj_add_event_cb(m_previewFrame, previewTouchCb, LV_EVENT_PRESS_LOST, this);

    m_previewBuf = lv_draw_buf_create(m_previewW, m_previewH, LV_COLOR_FORMAT_RGB565, 0);
    if (m_previewBuf) {
        lv_draw_buf_clear(m_previewBuf, nullptr);
    }

    m_previewImg = lv_image_create(m_previewFrame);
    lv_obj_set_size(m_previewImg, prevW, prevH);
    lv_obj_center(m_previewImg);
    lv_obj_remove_flag(m_previewImg, LV_OBJ_FLAG_CLICKABLE);

    // 3. Barra inferior de controles (2 filas compactas)
    lv_obj_t* controls = lv_obj_create(m_container);
    lv_obj_set_width(controls, LV_PCT(100));
    lv_obj_set_height(controls, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(controls, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(controls, 0, 0);
    lv_obj_set_style_pad_all(controls, 0, 0);
    lv_obj_set_style_pad_row(controls, 6, 0);
    lv_obj_set_flex_flow(controls, LV_FLEX_FLOW_COLUMN);
    DefaultTheme::disableScroll(controls);

    // Fila 1: Modos de adaptacion
    lv_obj_t* modeRow = lv_obj_create(controls);
    lv_obj_set_width(modeRow, LV_PCT(100));
    lv_obj_set_height(modeRow, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(modeRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(modeRow, 0, 0);
    lv_obj_set_style_pad_all(modeRow, 0, 0);
    lv_obj_set_style_pad_column(modeRow, 6, 0);
    lv_obj_set_flex_flow(modeRow, LV_FLEX_FLOW_ROW);
    DefaultTheme::disableScroll(modeRow);

    m_btnCover = createCompactBtn(modeRow, "Cubrir", btnH, modeBtnCb, this, 10);
    lv_obj_set_user_data(m_btnCover, reinterpret_cast<void*>(static_cast<uintptr_t>(WallpaperFitMode::Cover)));
    lv_obj_set_flex_grow(m_btnCover, 1);

    m_btnContain = createCompactBtn(modeRow, "Ajustar", btnH, modeBtnCb, this, 10);
    lv_obj_set_user_data(m_btnContain, reinterpret_cast<void*>(static_cast<uintptr_t>(WallpaperFitMode::Contain)));
    lv_obj_set_flex_grow(m_btnContain, 1);

    m_btnStretch = createCompactBtn(modeRow, "Estirar", btnH, modeBtnCb, this, 10);
    lv_obj_set_user_data(m_btnStretch, reinterpret_cast<void*>(static_cast<uintptr_t>(WallpaperFitMode::Stretch)));
    lv_obj_set_flex_grow(m_btnStretch, 1);

    // Fila 2: Zoom / Centrar / Cancelar / Aplicar
    lv_obj_t* actionRow = lv_obj_create(controls);
    lv_obj_set_width(actionRow, LV_PCT(100));
    lv_obj_set_height(actionRow, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(actionRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(actionRow, 0, 0);
    lv_obj_set_style_pad_all(actionRow, 0, 0);
    lv_obj_set_style_pad_column(actionRow, 6, 0);
    lv_obj_set_flex_flow(actionRow, LV_FLEX_FLOW_ROW);
    DefaultTheme::disableScroll(actionRow);

    m_btnZoomOut = createCompactBtn(actionRow, "-", btnH, zoomOutBtnCb, this, 10);
    lv_obj_set_width(m_btnZoomOut, btnH + 4);

    m_btnZoomIn = createCompactBtn(actionRow, "+", btnH, zoomInBtnCb, this, 10);
    lv_obj_set_width(m_btnZoomIn, btnH + 4);

    m_btnCenter = createCompactBtn(actionRow, LV_SYMBOL_GPS, btnH, centerBtnCb, this, 10);
    lv_obj_set_width(m_btnCenter, btnH + 4);

    lv_obj_t* cancelBtn = createCompactBtn(actionRow, "Cancelar", btnH, cancelBtnCb, this, 10);
    lv_obj_set_flex_grow(cancelBtn, 1);

    lv_obj_t* applyBtn = createCompactBtn(actionRow, "Aplicar", btnH, applyBtnCb, this, 10);
    lv_obj_set_flex_grow(applyBtn, 1);
    lv_obj_set_style_bg_color(applyBtn, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_set_style_border_color(applyBtn, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_t* applyLbl = lv_obj_get_child(applyBtn, 0);
    if (applyLbl) {
        lv_obj_set_style_text_color(applyLbl, lv_color_hex(0x0B0E14), 0);
    }
}

void WallpaperEditorView::refreshPreview() {
    if (!m_srcImg.pixels || !m_previewBuf || !m_previewBuf->data || !m_previewImg) {
        return;
    }

    WallpaperManager::renderFittedFromRgb565(
        m_srcImg.pixels, m_srcImg.width, m_srcImg.height,
        reinterpret_cast<uint16_t*>(m_previewBuf->data),
        m_previewW, m_previewH,
        m_opts
    );

    lv_draw_buf_flush_cache(m_previewBuf, nullptr);
    lv_image_set_src(m_previewImg, m_previewBuf);
    lv_obj_invalidate(m_previewImg);
}

void WallpaperEditorView::updateModeButtons() {
    auto styleModeBtn = [this](lv_obj_t* btn, WallpaperFitMode mode) {
        if (!btn) return;
        const bool active = (m_opts.mode == mode);
        lv_obj_set_style_border_color(btn, active ? DefaultTheme::getPrimaryAccent() : lv_color_hex(0x3B4259), 0);
        lv_obj_set_style_border_width(btn, active ? 2 : 1, 0);
        lv_obj_t* lbl = lv_obj_get_child(btn, 0);
        if (lbl) {
            lv_obj_set_style_text_color(lbl, active ? DefaultTheme::getPrimaryAccent() : DefaultTheme::getTextColor(), 0);
        }
    };

    styleModeBtn(m_btnCover, WallpaperFitMode::Cover);
    styleModeBtn(m_btnContain, WallpaperFitMode::Contain);
    styleModeBtn(m_btnStretch, WallpaperFitMode::Stretch);

    const bool coverActive = (m_opts.mode == WallpaperFitMode::Cover);
    auto setEnabled = [coverActive](lv_obj_t* btn) {
        if (!btn) return;
        if (coverActive) {
            lv_obj_remove_state(btn, LV_STATE_DISABLED);
        } else {
            lv_obj_add_state(btn, LV_STATE_DISABLED);
        }
    };
    setEnabled(m_btnZoomOut);
    setEnabled(m_btnZoomIn);
    setEnabled(m_btnCenter);
}

void WallpaperEditorView::updateInfoLabel() {
    if (!m_infoLbl) return;
    char buf[96];
    if (m_opts.mode == WallpaperFitMode::Cover) {
        std::snprintf(buf, sizeof(buf), "%ux%u  |  %s  %.2fx  (arrastra)",
                      static_cast<unsigned>(m_srcImg.origWidth),
                      static_cast<unsigned>(m_srcImg.origHeight),
                      modeName(m_opts.mode),
                      static_cast<double>(m_opts.zoom));
    } else {
        std::snprintf(buf, sizeof(buf), "%ux%u  |  %s  ->  %ux%u",
                      static_cast<unsigned>(m_srcImg.origWidth),
                      static_cast<unsigned>(m_srcImg.origHeight),
                      modeName(m_opts.mode),
                      static_cast<unsigned>(m_targetW),
                      static_cast<unsigned>(m_targetH));
    }
    lv_label_set_text(m_infoLbl, buf);
}

void WallpaperEditorView::setMode(WallpaperFitMode mode) {
    if (m_opts.mode == mode) return;
    m_opts.mode = mode;
    updateModeButtons();
    updateInfoLabel();
    refreshPreview();
}

void WallpaperEditorView::adjustZoom(float delta) {
    if (m_opts.mode != WallpaperFitMode::Cover) return;
    const float next = clampF(m_opts.zoom + delta, MIN_ZOOM, MAX_ZOOM);
    if (std::fabs(next - m_opts.zoom) < 0.001f) return;
    m_opts.zoom = next;
    updateInfoLabel();
    refreshPreview();
}

void WallpaperEditorView::resetCrop() {
    if (m_opts.mode != WallpaperFitMode::Cover) return;
    m_opts.zoom = 1.0f;
    m_opts.panX = 0.0f;
    m_opts.panY = 0.0f;
    updateInfoLabel();
    refreshPreview();
}

void WallpaperEditorView::applyWallpaper() {
    // Liberar primero la vista previa en PSRAM para minimizar pico de memoria al decodificar a resolucion nativa
    cleanupResources();

    const bool ok = WallpaperManager::getInstance().setWallpaper(m_imagePath, m_opts);
    if (ok) {
        UIManager::showToast("Fondo adaptado y guardado en Flash", 2200);
    } else {
        UIManager::showToast("Error al guardar el fondo", 2600);
    }

    auto cb = std::move(m_onApplied);
    UIManager::getInstance().popView();
    if (cb) {
        cb(ok);
    }
}

void WallpaperEditorView::onDestroy() {
    cleanupResources();
    m_previewFrame = nullptr;
    m_previewImg = nullptr;
    m_infoLbl = nullptr;
    m_btnCover = nullptr;
    m_btnContain = nullptr;
    m_btnStretch = nullptr;
    m_btnZoomOut = nullptr;
    m_btnZoomIn = nullptr;
    m_btnCenter = nullptr;
}

void WallpaperEditorView::modeBtnCb(lv_event_t* e) {
    auto* self = static_cast<WallpaperEditorView*>(lv_event_get_user_data(e));
    auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!self || !btn) return;
    const auto mode = static_cast<WallpaperFitMode>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(btn)));
    self->setMode(mode);
}

void WallpaperEditorView::zoomOutBtnCb(lv_event_t* e) {
    auto* self = static_cast<WallpaperEditorView*>(lv_event_get_user_data(e));
    if (self) self->adjustZoom(-ZOOM_STEP);
}

void WallpaperEditorView::zoomInBtnCb(lv_event_t* e) {
    auto* self = static_cast<WallpaperEditorView*>(lv_event_get_user_data(e));
    if (self) self->adjustZoom(ZOOM_STEP);
}

void WallpaperEditorView::centerBtnCb(lv_event_t* e) {
    auto* self = static_cast<WallpaperEditorView*>(lv_event_get_user_data(e));
    if (self) self->resetCrop();
}

void WallpaperEditorView::cancelBtnCb(lv_event_t* e) {
    auto* self = static_cast<WallpaperEditorView*>(lv_event_get_user_data(e));
    if (self) {
        UIManager::getInstance().popView();
    }
}

void WallpaperEditorView::applyBtnCb(lv_event_t* e) {
    auto* self = static_cast<WallpaperEditorView*>(lv_event_get_user_data(e));
    if (self) {
        self->applyWallpaper();
    }
}

void WallpaperEditorView::previewTouchCb(lv_event_t* e) {
    auto* self = static_cast<WallpaperEditorView*>(lv_event_get_user_data(e));
    if (!self || self->m_opts.mode != WallpaperFitMode::Cover || self->m_previewW == 0 || self->m_previewH == 0) {
        return;
    }

    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        self->m_dragging = false;
        return;
    }

    lv_indev_t* indev = lv_indev_active();
    if (!indev) return;

    lv_point_t pt{};
    lv_indev_get_point(indev, &pt);

    if (code == LV_EVENT_PRESSED) {
        self->m_dragging = true;
        self->m_lastPoint = pt;
        return;
    }

    if (code == LV_EVENT_PRESSING && self->m_dragging) {
        const int32_t dx = pt.x - self->m_lastPoint.x;
        const int32_t dy = pt.y - self->m_lastPoint.y;
        self->m_lastPoint = pt;

        if (dx == 0 && dy == 0) return;

        // Sensibilidad proporcional al tamano de la vista previa (invertido para que la imagen siga al dedo)
        const float sensX = 2.0f / static_cast<float>(self->m_previewW);
        const float sensY = 2.0f / static_cast<float>(self->m_previewH);
        self->m_opts.panX = clampF(self->m_opts.panX - static_cast<float>(dx) * sensX, -1.0f, 1.0f);
        self->m_opts.panY = clampF(self->m_opts.panY - static_cast<float>(dy) * sensY, -1.0f, 1.0f);
        self->refreshPreview();
    }
}

} // namespace ui
} // namespace cbdos
