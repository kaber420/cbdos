#include "../RestProberView.hpp"
#include "RestProberCommon.hpp"
#include "../../UIManager.hpp"
#include "../../themes/DefaultTheme.h"
#include "../../../network/RestProberService.hpp"

namespace cbdos {
namespace ui {

namespace {

void applyChipStyle(lv_obj_t* btn, uint32_t borderCol = 0x3B4252) {
    DefaultTheme::applyButton(btn, 6);
    lv_obj_set_height(btn, 26);
    lv_obj_set_style_pad_hor(btn, 8, 0);
    lv_obj_set_style_pad_ver(btn, 0, 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(borderCol), 0);
}

} // namespace

void RestProberView::createControlBar(lv_obj_t* parent) {
    using namespace restprober;

    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(card, 6, 0);
    lv_obj_set_style_pad_gap(card, 5, 0);
    DefaultTheme::applyRaisedCard(card, 10);

    // Fila 1: Método + URL + Send
    lv_obj_t* row1 = lv_obj_create(card);
    lv_obj_set_size(row1, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row1, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row1, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(row1, 0, 0);
    lv_obj_set_style_pad_gap(row1, 5, 0);
    lv_obj_set_style_bg_opa(row1, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row1, 0, 0);
    DefaultTheme::disableScroll(row1);

    m_dropdownMethod = lv_dropdown_create(row1);
    lv_dropdown_set_options(m_dropdownMethod, "GET\nPOST\nPUT\nDELETE\nPATCH\nHEAD");
    lv_obj_set_size(m_dropdownMethod, 82, 38);
    lv_obj_set_style_radius(m_dropdownMethod, 8, 0);
    lv_obj_set_style_bg_color(m_dropdownMethod, lv_color_hex(kColBgSunken), 0);
    lv_obj_set_style_text_color(m_dropdownMethod, lv_color_hex(kColGreen), 0);
    lv_obj_set_style_border_color(m_dropdownMethod, lv_color_hex(kColGreen), 0);
    lv_obj_set_style_border_width(m_dropdownMethod, 1, 0);
    lv_obj_add_event_cb(m_dropdownMethod, methodDropdownCb, LV_EVENT_VALUE_CHANGED, this);

    m_taUrl = lv_textarea_create(row1);
    lv_textarea_set_one_line(m_taUrl, true);
    lv_obj_set_height(m_taUrl, 38);
    lv_obj_set_flex_grow(m_taUrl, 1);
    lv_textarea_set_placeholder_text(m_taUrl, "http://... o {{gateway}}");
    std::string defaultUrl = m_initialUrl.empty() ? "http://" : m_initialUrl;
    lv_textarea_set_text(m_taUrl, defaultUrl.c_str());
    DefaultTheme::applyTextArea(m_taUrl, 8);
    UIManager::attachKeyboard(m_taUrl);

    m_btnSend = lv_button_create(row1);
    lv_obj_set_size(m_btnSend, 54, 38);
    lv_obj_set_style_radius(m_btnSend, 8, 0);
    lv_obj_set_style_bg_color(m_btnSend, lv_color_hex(kColAccent), 0);
    lv_obj_set_style_bg_opa(m_btnSend, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(m_btnSend, 0, 0);
    lv_obj_add_event_cb(m_btnSend, sendBtnCb, LV_EVENT_CLICKED, this);

    m_lblSend = lv_label_create(m_btnSend);
    lv_label_set_text(m_lblSend, LV_SYMBOL_PLAY);
    lv_obj_set_style_text_color(m_lblSend, lv_color_hex(0x0A0F1D), 0);
    lv_obj_center(m_lblSend);

    // Fila 2: Chips rápidos para URL (http://, https://, Router, Limpiar)
    lv_obj_t* row2 = lv_obj_create(card);
    lv_obj_set_size(row2, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row2, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(row2, 0, 0);
    lv_obj_set_style_pad_gap(row2, 5, 0);
    lv_obj_set_style_bg_opa(row2, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row2, 0, 0);
    DefaultTheme::disableScroll(row2);

    auto makeChip = [&](const char* text, uint32_t textCol, lv_event_cb_t cb) {
        lv_obj_t* btn = lv_button_create(row2);
        applyChipStyle(btn);
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, this);
        lv_obj_t* lbl = lv_label_create(btn);
        lv_label_set_text(lbl, text);
        lv_obj_set_style_text_color(lbl, lv_color_hex(textCol), 0);
        lv_obj_center(lbl);
    };

    makeChip("http://", kColTextMuted, [](lv_event_t* e) {
        auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (!view || !view->m_taUrl) return;
        std::string u = lv_textarea_get_text(view->m_taUrl);
        if (u.rfind("https://", 0) == 0) u = "http://" + u.substr(8);
        else if (u.rfind("http://", 0) != 0) u = "http://" + u;
        lv_textarea_set_text(view->m_taUrl, u.c_str());
    });

    makeChip("https://", kColAccent, [](lv_event_t* e) {
        auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (!view || !view->m_taUrl) return;
        std::string u = lv_textarea_get_text(view->m_taUrl);
        if (u.rfind("http://", 0) == 0) u = "https://" + u.substr(7);
        else if (u.rfind("https://", 0) != 0) u = "https://" + u;
        lv_textarea_set_text(view->m_taUrl, u.c_str());
    });

    makeChip("Router", kColGreen, [](lv_event_t* e) {
        auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (!view || !view->m_taUrl) return;
        std::string gw = cbdos::network::RestProberService::getInstance().getDetectedGatewayIp();
        std::string url = "http://" + gw + "/";
        lv_textarea_set_text(view->m_taUrl, url.c_str());
    });

    makeChip(LV_SYMBOL_CLOSE, kColRed, [](lv_event_t* e) {
        auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (!view || !view->m_taUrl) return;
        lv_textarea_set_text(view->m_taUrl, "");
    });
}

void RestProberView::methodDropdownCb(lv_event_t* e) {
    auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
    if (!view || !view->m_dropdownMethod) return;

    uint16_t sel = lv_dropdown_get_selected(view->m_dropdownMethod);
    http::HttpMethod method = static_cast<http::HttpMethod>(sel);
    uint32_t col = restprober::getMethodColor(method);

    lv_obj_set_style_text_color(view->m_dropdownMethod, lv_color_hex(col), 0);
    lv_obj_set_style_border_color(view->m_dropdownMethod, lv_color_hex(col), 0);
}

void RestProberView::sendBtnCb(lv_event_t* e) {
    auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
    if (view) {
        view->sendRequest();
    }
}

} // namespace ui
} // namespace cbdos
