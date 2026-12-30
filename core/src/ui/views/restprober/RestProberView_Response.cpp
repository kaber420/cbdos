#include "../RestProberView.hpp"
#include "RestProberCommon.hpp"
#include "../../UIManager.hpp"
#include "../../themes/DefaultTheme.h"
#include "../../../network/RestProberService.hpp"

#include <cstdio>

namespace cbdos {
namespace ui {

void RestProberView::setupResponseTab(lv_obj_t* pane) {
    using namespace restprober;

    lv_obj_set_flex_flow(pane, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(pane, 0, 0);
    lv_obj_set_style_pad_gap(pane, 6, 0);
    DefaultTheme::disableScroll(pane);

    // Tarjeta de telemetría de respuesta
    lv_obj_t* bar = lv_obj_create(pane);
    lv_obj_set_size(bar, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(bar, 6, 0);
    lv_obj_set_style_pad_gap(bar, 10, 0);
    DefaultTheme::applyRaisedCard(bar, 8);

    m_badgeStatus = lv_obj_create(bar);
    lv_obj_set_size(m_badgeStatus, LV_SIZE_CONTENT, 28);
    lv_obj_set_style_radius(m_badgeStatus, 6, 0);
    lv_obj_set_style_bg_color(m_badgeStatus, lv_color_hex(kColBgSunken), 0);
    lv_obj_set_style_bg_opa(m_badgeStatus, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(m_badgeStatus, lv_color_hex(kColGray), 0);
    lv_obj_set_style_border_width(m_badgeStatus, 1, 0);
    lv_obj_set_style_pad_hor(m_badgeStatus, 8, 0);
    lv_obj_set_style_pad_ver(m_badgeStatus, 0, 0);
    DefaultTheme::disableScroll(m_badgeStatus);

    m_lblStatusCode = lv_label_create(m_badgeStatus);
    lv_label_set_text(m_lblStatusCode, "LISTO");
    lv_obj_set_style_text_color(m_lblStatusCode, lv_color_hex(kColGray), 0);
    lv_obj_center(m_lblStatusCode);

    m_lblRtt = lv_label_create(bar);
    lv_label_set_text(m_lblRtt, "-- ms");
    lv_obj_set_style_text_color(m_lblRtt, lv_color_hex(kColTextMuted), 0);

    m_lblSize = lv_label_create(bar);
    lv_label_set_text(m_lblSize, "-- B");
    lv_obj_set_style_text_color(m_lblSize, lv_color_hex(kColTextMuted), 0);

    // Aviso TLS opcional (oculto cuando no aplica)
    m_lblTlsWarn = lv_label_create(pane);
    lv_label_set_text(m_lblTlsWarn, "");
    lv_obj_set_width(m_lblTlsWarn, LV_PCT(100));
    lv_label_set_long_mode(m_lblTlsWarn, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(m_lblTlsWarn, lv_color_hex(kColYellow), 0);
    lv_obj_set_style_pad_left(m_lblTlsWarn, 4, 0);
    setHidden(m_lblTlsWarn, true);

    // Barra de modo: Body | Headers (N) | Pretty
    lv_obj_t* modeRow = lv_obj_create(pane);
    lv_obj_set_size(modeRow, LV_PCT(100), 32);
    lv_obj_set_flex_flow(modeRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(modeRow, 0, 0);
    lv_obj_set_style_pad_gap(modeRow, 6, 0);
    lv_obj_set_style_bg_opa(modeRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(modeRow, 0, 0);
    DefaultTheme::disableScroll(modeRow);

    m_btnRespBody = lv_button_create(modeRow);
    lv_obj_set_height(m_btnRespBody, 30);
    lv_obj_set_flex_grow(m_btnRespBody, 1);
    DefaultTheme::applyButton(m_btnRespBody, 6);
    lv_obj_set_style_border_color(m_btnRespBody, lv_color_hex(kColAccent), 0);
    lv_obj_t* lblBody = lv_label_create(m_btnRespBody);
    lv_label_set_text(lblBody, "Body");
    lv_obj_center(lblBody);
    lv_obj_add_event_cb(m_btnRespBody, [](lv_event_t* e) {
        auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (!self) return;
        self->m_respMode = 0;
        lv_obj_set_style_border_color(self->m_btnRespBody, lv_color_hex(kColAccent), 0);
        lv_obj_set_style_border_color(self->m_btnRespHeaders, lv_color_hex(kColBorder), 0);
        self->refreshResponseViewer();
    }, LV_EVENT_CLICKED, this);

    m_btnRespHeaders = lv_button_create(modeRow);
    lv_obj_set_height(m_btnRespHeaders, 30);
    lv_obj_set_flex_grow(m_btnRespHeaders, 1);
    DefaultTheme::applyButton(m_btnRespHeaders, 6);
    m_lblRespHeaders = lv_label_create(m_btnRespHeaders);
    lv_label_set_text(m_lblRespHeaders, "Headers (0)");
    lv_obj_center(m_lblRespHeaders);
    lv_obj_add_event_cb(m_btnRespHeaders, [](lv_event_t* e) {
        auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (!self) return;
        self->m_respMode = 1;
        lv_obj_set_style_border_color(self->m_btnRespHeaders, lv_color_hex(kColAccent), 0);
        lv_obj_set_style_border_color(self->m_btnRespBody, lv_color_hex(kColBorder), 0);
        self->refreshResponseViewer();
    }, LV_EVENT_CLICKED, this);

    m_btnRespPretty = lv_button_create(modeRow);
    lv_obj_set_height(m_btnRespPretty, 30);
    lv_obj_set_width(m_btnRespPretty, 82);
    DefaultTheme::applyButton(m_btnRespPretty, 6);
    lv_obj_set_style_border_color(m_btnRespPretty, lv_color_hex(kColAccent), 0);
    m_lblRespPretty = lv_label_create(m_btnRespPretty);
    lv_label_set_text(m_lblRespPretty, "Pretty");
    lv_obj_set_style_text_color(m_lblRespPretty, lv_color_hex(kColAccent), 0);
    lv_obj_center(m_lblRespPretty);
    lv_obj_add_event_cb(m_btnRespPretty, [](lv_event_t* e) {
        auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (!self) return;
        self->m_respPretty = !self->m_respPretty;
        lv_obj_set_style_border_color(self->m_btnRespPretty,
                                      lv_color_hex(self->m_respPretty ? kColAccent : kColBorder), 0);
        lv_label_set_text(self->m_lblRespPretty, self->m_respPretty ? "Pretty" : "Raw");
        lv_obj_set_style_text_color(self->m_lblRespPretty,
                                    lv_color_hex(self->m_respPretty ? kColAccent : kColTextMuted), 0);
        self->refreshResponseViewer();
    }, LV_EVENT_CLICKED, this);

    // Visor solo lectura
    m_taResponseBody = lv_textarea_create(pane);
    lv_obj_set_size(m_taResponseBody, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(m_taResponseBody, 1);
    lv_textarea_set_placeholder_text(m_taResponseBody,
        "Ejecuta una peticion o elige una de 'Pruebas' para ver la respuesta.");
    DefaultTheme::applySunkenCard(m_taResponseBody, 8);
    lv_obj_set_style_text_color(m_taResponseBody, lv_color_hex(kColText), 0);
    lv_obj_set_style_text_color(m_taResponseBody, lv_color_hex(kColTextMuted), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_remove_flag(m_taResponseBody, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_add_flag(m_taResponseBody, LV_OBJ_FLAG_SCROLLABLE);
}

void RestProberView::renderResponse(const http::HttpResponse& response) {
    using namespace restprober;

    m_lastResponse = response;
    m_hasResponse = true;
    setSendBusy(false);

    char buf[64];
    // 1. Badge de estado
    if (m_lblStatusCode && lv_obj_is_valid(m_lblStatusCode)) {
        uint32_t col = getStatusColor(response.statusCode);
        if (response.statusCode > 0) {
            const char* text = getStatusText(response.statusCode);
            if (text[0] != '\0') {
                snprintf(buf, sizeof(buf), "%d %s", response.statusCode, text);
            } else {
                snprintf(buf, sizeof(buf), "%d", response.statusCode);
            }
            lv_label_set_text(m_lblStatusCode, buf);
        } else {
            lv_label_set_text(m_lblStatusCode, "ERR");
        }
        lv_obj_set_style_text_color(m_lblStatusCode, lv_color_hex(col), 0);
        if (m_badgeStatus && lv_obj_is_valid(m_badgeStatus)) {
            lv_obj_set_style_border_color(m_badgeStatus, lv_color_hex(col), 0);
        }
    }

    // 2. RTT
    if (m_lblRtt && lv_obj_is_valid(m_lblRtt)) {
        snprintf(buf, sizeof(buf), "%u ms", static_cast<unsigned>(response.rttMs));
        lv_label_set_text(m_lblRtt, buf);
    }

    // 3. Tamaño
    if (m_lblSize && lv_obj_is_valid(m_lblSize)) {
        size_t sz = response.body.size();
        if (sz >= 1024) {
            snprintf(buf, sizeof(buf), "%.1f KB%s",
                     static_cast<double>(sz) / 1024.0,
                     response.truncated ? " (Trunc)" : "");
        } else {
            snprintf(buf, sizeof(buf), "%u B%s",
                     static_cast<unsigned>(sz),
                     response.truncated ? " (Trunc)" : "");
        }
        lv_label_set_text(m_lblSize, buf);
    }

    // 4. Aviso TLS
    if (m_lblTlsWarn && lv_obj_is_valid(m_lblTlsWarn)) {
        const char* tlsText = getTlsReasonText(response.tlsReason);
        if (tlsText[0] != '\0') {
            lv_label_set_text(m_lblTlsWarn, tlsText);
            setHidden(m_lblTlsWarn, false);
        } else {
            setHidden(m_lblTlsWarn, true);
        }
    }

    // 5. Contador de cabeceras de respuesta
    if (m_lblRespHeaders && lv_obj_is_valid(m_lblRespHeaders)) {
        snprintf(buf, sizeof(buf), "Headers (%u)", static_cast<unsigned>(response.headers.size()));
        lv_label_set_text(m_lblRespHeaders, buf);
    }

    updateTabLabels();
    refreshResponseViewer();
}

void RestProberView::refreshResponseViewer() {
    if (!m_taResponseBody || !lv_obj_is_valid(m_taResponseBody)) return;
    if (!m_hasResponse) return;

    if (m_respMode == 1) {
        // Mostrar cabeceras HTTP de respuesta
        if (m_lastResponse.headers.empty()) {
            lv_textarea_set_text(m_taResponseBody, "(Sin cabeceras de respuesta)");
            return;
        }
        std::string out;
        for (const auto& h : m_lastResponse.headers) {
            out += h.key + ": " + h.value + "\n";
        }
        lv_textarea_set_text(m_taResponseBody, out.c_str());
        return;
    }

    // Mostrar Body
    if (!m_lastResponse.body.empty()) {
        if (m_respPretty) {
            size_t first = m_lastResponse.body.find_first_not_of(" \t\r\n");
            if (first != std::string::npos &&
                (m_lastResponse.body[first] == '{' || m_lastResponse.body[first] == '[')) {
                std::string pretty, err;
                if (cbdos::network::RestProberService::formatJsonPretty(
                        m_lastResponse.body, pretty, err)) {
                    lv_textarea_set_text(m_taResponseBody, pretty.c_str());
                    return;
                }
            }
        }
        lv_textarea_set_text(m_taResponseBody, m_lastResponse.body.c_str());
    } else if (!m_lastResponse.errorMessage.empty()) {
        std::string errText = "Error: " + m_lastResponse.errorMessage;
        lv_textarea_set_text(m_taResponseBody, errText.c_str());
    } else {
        lv_textarea_set_text(m_taResponseBody, "(Cuerpo de respuesta vacio)");
    }
}

} // namespace ui
} // namespace cbdos
