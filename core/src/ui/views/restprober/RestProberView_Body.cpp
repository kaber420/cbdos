#include "../RestProberView.hpp"
#include "RestProberCommon.hpp"
#include "../../UIManager.hpp"
#include "../../themes/DefaultTheme.h"
#include "../../../network/RestProberService.hpp"

namespace cbdos {
namespace ui {

void RestProberView::setupBodySubPane(lv_obj_t* pane) {
    using namespace restprober;

    lv_obj_set_flex_flow(pane, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(pane, 0, 0);
    lv_obj_set_style_pad_gap(pane, 6, 0);
    DefaultTheme::disableScroll(pane);

    lv_obj_t* btnRow = lv_obj_create(pane);
    lv_obj_set_size(btnRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(btnRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(btnRow, 0, 0);
    lv_obj_set_style_pad_gap(btnRow, 6, 0);
    lv_obj_set_style_bg_opa(btnRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btnRow, 0, 0);
    DefaultTheme::disableScroll(btnRow);

    lv_obj_t* btnFmt = lv_button_create(btnRow);
    lv_obj_set_height(btnFmt, 30);
    lv_obj_set_flex_grow(btnFmt, 1);
    DefaultTheme::applyButton(btnFmt, 6);
    lv_obj_set_style_border_color(btnFmt, lv_color_hex(kColAccent), 0);
    lv_obj_add_event_cb(btnFmt, [](lv_event_t* e) {
        auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (!view || !view->m_taBody) return;
        std::string raw = lv_textarea_get_text(view->m_taBody);
        std::string pretty, err;
        if (cbdos::network::RestProberService::formatJsonPretty(raw, pretty, err)) {
            lv_textarea_set_text(view->m_taBody, pretty.c_str());
            UIManager::showToast("JSON valido y formateado");
        } else {
            UIManager::showToast(err.c_str());
        }
    }, LV_EVENT_CLICKED, this);
    lv_obj_t* lblFmt = lv_label_create(btnFmt);
    lv_label_set_text(lblFmt, "Formatear JSON");
    lv_obj_set_style_text_color(lblFmt, lv_color_hex(kColAccent), 0);
    lv_obj_center(lblFmt);

    lv_obj_t* btnTpl = lv_button_create(btnRow);
    lv_obj_set_height(btnTpl, 30);
    lv_obj_set_width(btnTpl, 84);
    DefaultTheme::applyButton(btnTpl, 6);
    lv_obj_add_event_cb(btnTpl, [](lv_event_t* e) {
        auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (view && view->m_taBody) {
            lv_textarea_set_text(view->m_taBody, "{\n  \"key\": \"value\"\n}");
            view->updateTabLabels();
        }
    }, LV_EVENT_CLICKED, this);
    lv_obj_t* lblTpl = lv_label_create(btnTpl);
    lv_label_set_text(lblTpl, "{ } Tpl");
    lv_obj_center(lblTpl);

    lv_obj_t* btnClr = lv_button_create(btnRow);
    lv_obj_set_height(btnClr, 30);
    lv_obj_set_width(btnClr, 44);
    DefaultTheme::applyButton(btnClr, 6);
    lv_obj_set_style_border_color(btnClr, lv_color_hex(kColRed), 0);
    lv_obj_add_event_cb(btnClr, [](lv_event_t* e) {
        auto* view = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (view && view->m_taBody) {
            lv_textarea_set_text(view->m_taBody, "");
            view->updateTabLabels();
        }
    }, LV_EVENT_CLICKED, this);
    lv_obj_t* lblClr = lv_label_create(btnClr);
    lv_label_set_text(lblClr, LV_SYMBOL_TRASH);
    lv_obj_set_style_text_color(lblClr, lv_color_hex(kColRed), 0);
    lv_obj_center(lblClr);

    m_taBody = lv_textarea_create(pane);
    lv_obj_set_size(m_taBody, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(m_taBody, 1);
    lv_textarea_set_placeholder_text(m_taBody, "Cuerpo JSON, texto plano o form-urlencoded...");
    DefaultTheme::applyTextArea(m_taBody, 8);
    UIManager::attachKeyboard(m_taBody);
}

} // namespace ui
} // namespace cbdos
