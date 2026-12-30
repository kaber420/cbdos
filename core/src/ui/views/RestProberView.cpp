#include "RestProberView.hpp"
#include "restprober/RestProberCommon.hpp"
#include "../UIManager.hpp"
#include "../themes/DefaultTheme.h"
#include "../../network/RestProberService.hpp"

#include <cstdio>

namespace cbdos {
namespace ui {

RestProberView::RestProberView(const std::string& initialUrl)
    : BaseView("RestProberView"), m_initialUrl(initialUrl) {
}

RestProberView::~RestProberView() {
    onDestroy();
}

bool RestProberView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_container, 6, 0);
    lv_obj_set_style_pad_gap(m_container, 6, 0);
    DefaultTheme::applyFlatBg(m_container);

    createControlBar(m_container);
    createTabBarAndPanes(m_container);

    switchMainTab(0);
    updateTabLabels();

    return true;
}

void RestProberView::onDestroy() {
    closeActiveModal();
    UIManager::closeKeyboard();
    m_headerRows.clear();
    BaseView::onDestroy();
}

void RestProberView::onShow() {
    BaseView::onShow();
    auto& header = UIManager::getInstance().getHeaderBar();
    header.setTitle("RestProber");
    header.showWifi(true);
    header.showBackButton(true, [this]() {
        if (m_activeModal) {
            closeActiveModal();
            return;
        }
        UIManager::closeKeyboard();
        UIManager::getInstance().popView();
    });
    header.setRightAction(LV_SYMBOL_SAVE, [this]() {
        openSaveModal();
    });

    rebuildCollectionsList();
    updateTabLabels();
}

void RestProberView::onHide() {
    closeActiveModal();
    UIManager::closeKeyboard();
    UIManager::getInstance().getHeaderBar().clearRightAction();
    BaseView::onHide();
}

void RestProberView::setTargetUrl(const std::string& url) {
    m_initialUrl = url;
    if (m_taUrl && lv_obj_is_valid(m_taUrl)) {
        lv_textarea_set_text(m_taUrl, url.c_str());
    }
}

// ── Barra de pestañas segmentada estilo DefaultTheme ─────────────────────────

void RestProberView::createTabBarAndPanes(lv_obj_t* parent) {
    using namespace restprober;

    lv_obj_t* tabBar = lv_obj_create(parent);
    lv_obj_set_size(tabBar, LV_PCT(100), 38);
    lv_obj_set_flex_flow(tabBar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(tabBar, 3, 0);
    lv_obj_set_style_pad_gap(tabBar, 4, 0);
    DefaultTheme::applySunkenCard(tabBar, 10);

    static const char* kTabNames[3] = {"Pruebas", "Respuesta", "Avanzado"};
    for (int i = 0; i < 3; ++i) {
        lv_obj_t* btn = lv_button_create(tabBar);
        lv_obj_set_height(btn, LV_PCT(100));
        lv_obj_set_flex_grow(btn, 1);
        lv_obj_set_style_radius(btn, 8, 0);
        lv_obj_set_style_border_width(btn, 1, 0);
        lv_obj_set_style_pad_all(btn, 0, 0);
        lv_obj_set_user_data(btn, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
            lv_obj_t* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
            if (!self || !target) return;
            int idx = static_cast<int>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target)));
            self->switchMainTab(idx);
        }, LV_EVENT_CLICKED, this);

        lv_obj_t* lbl = lv_label_create(btn);
        lv_label_set_text(lbl, kTabNames[i]);
        lv_obj_center(lbl);

        m_tabBtns[i] = btn;
        m_tabLbls[i] = lbl;
    }

    // Contenedor de paneles
    lv_obj_t* content = lv_obj_create(parent);
    lv_obj_set_size(content, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(content, 1);
    lv_obj_set_style_pad_all(content, 0, 0);
    lv_obj_set_style_bg_opa(content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(content, 0, 0);
    DefaultTheme::disableScroll(content);

    m_panePruebas = lv_obj_create(content);
    lv_obj_set_size(m_panePruebas, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_panePruebas, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_panePruebas, 0, 0);
    lv_obj_set_style_pad_all(m_panePruebas, 0, 0);

    m_paneResponse = lv_obj_create(content);
    lv_obj_set_size(m_paneResponse, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_paneResponse, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_paneResponse, 0, 0);
    lv_obj_set_style_pad_all(m_paneResponse, 0, 0);

    m_paneAdvanced = lv_obj_create(content);
    lv_obj_set_size(m_paneAdvanced, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_paneAdvanced, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_paneAdvanced, 0, 0);
    lv_obj_set_style_pad_all(m_paneAdvanced, 0, 0);

    setupCollectionsTab(m_panePruebas);
    setupResponseTab(m_paneResponse);
    setupAdvancedTab(m_paneAdvanced);
}

void RestProberView::switchMainTab(int index) {
    using namespace restprober;
    UIManager::closeKeyboard();
    m_activeMainTab = index;

    setHidden(m_panePruebas, index != 0);
    setHidden(m_paneResponse, index != 1);
    setHidden(m_paneAdvanced, index != 2);

    for (int i = 0; i < 3; ++i) {
        if (!m_tabBtns[i] || !m_tabLbls[i]) continue;
        if (i == index) {
            lv_obj_set_style_bg_color(m_tabBtns[i], lv_color_hex(0x1E293B), 0);
            lv_obj_set_style_bg_opa(m_tabBtns[i], LV_OPA_COVER, 0);
            lv_obj_set_style_border_color(m_tabBtns[i], lv_color_hex(kColAccent), 0);
            lv_obj_set_style_text_color(m_tabLbls[i], lv_color_hex(kColAccent), 0);
        } else {
            lv_obj_set_style_bg_color(m_tabBtns[i], lv_color_hex(kColBgSunken), 0);
            lv_obj_set_style_bg_opa(m_tabBtns[i], LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_color(m_tabBtns[i], lv_color_hex(kColBgSunken), 0);
            lv_obj_set_style_text_color(m_tabLbls[i], lv_color_hex(kColTextMuted), 0);
        }
    }

    if (index == 0) {
        rebuildCollectionsList();
    }
}

void RestProberView::updateTabLabels() {
    char buf[32];
    if (m_tabLbls[1] && lv_obj_is_valid(m_tabLbls[1])) {
        if (!m_hasResponse) {
            lv_label_set_text(m_tabLbls[1], "Respuesta");
        } else if (m_lastResponse.statusCode > 0) {
            snprintf(buf, sizeof(buf), "Resp %d", m_lastResponse.statusCode);
            lv_label_set_text(m_tabLbls[1], buf);
        } else {
            lv_label_set_text(m_tabLbls[1], "Resp ERR");
        }
    }
    if (m_tabLbls[2] && lv_obj_is_valid(m_tabLbls[2])) {
        int count = 0;
        for (const auto& r : m_headerRows) {
            if (r.taKey && lv_obj_is_valid(r.taKey) && lv_textarea_get_text(r.taKey)[0] != '\0') {
                count++;
            }
        }
        bool hasBody = (m_taBody && lv_obj_is_valid(m_taBody) && lv_textarea_get_text(m_taBody)[0] != '\0');
        if (count > 0 || hasBody) {
            snprintf(buf, sizeof(buf), "Avanz (%d%s)", count, hasBody ? "+" : "");
            lv_label_set_text(m_tabLbls[2], buf);
        } else {
            lv_label_set_text(m_tabLbls[2], "Avanzado");
        }
    }
}

void RestProberView::setSendBusy(bool busy) {
    using namespace restprober;
    if (m_lblSend && lv_obj_is_valid(m_lblSend)) {
        lv_label_set_text(m_lblSend, busy ? "..." : LV_SYMBOL_PLAY);
    }
    if (m_btnSend && lv_obj_is_valid(m_btnSend)) {
        lv_obj_set_style_bg_color(m_btnSend, lv_color_hex(busy ? kColGray : kColAccent), 0);
        if (busy) {
            lv_obj_add_state(m_btnSend, LV_STATE_DISABLED);
        } else {
            lv_obj_remove_state(m_btnSend, LV_STATE_DISABLED);
        }
    }
}

http::HttpRequest RestProberView::buildRequestFromUi() const {
    http::HttpRequest req;
    req.timeoutMs = m_timeoutMs;
    req.insecure = m_tlsInsecure;

    if (m_taUrl && lv_obj_is_valid(m_taUrl)) {
        req.url = lv_textarea_get_text(m_taUrl);
    }
    if (m_dropdownMethod && lv_obj_is_valid(m_dropdownMethod)) {
        uint16_t sel = lv_dropdown_get_selected(m_dropdownMethod);
        if (sel <= 5) {
            req.method = static_cast<http::HttpMethod>(sel);
        }
    }
    for (const auto& row : m_headerRows) {
        if (!row.taKey || !lv_obj_is_valid(row.taKey) ||
            !row.taVal || !lv_obj_is_valid(row.taVal)) {
            continue;
        }
        std::string k = lv_textarea_get_text(row.taKey);
        std::string v = lv_textarea_get_text(row.taVal);
        if (!k.empty()) {
            req.headers.push_back({k, v});
        }
    }
    if (m_taBody && lv_obj_is_valid(m_taBody)) {
        req.body = lv_textarea_get_text(m_taBody);
    }
    return req;
}

void RestProberView::loadRequestIntoUi(const http::HttpRequest& req, bool autoSend) {
    using namespace restprober;
    if (m_taUrl && lv_obj_is_valid(m_taUrl)) {
        lv_textarea_set_text(m_taUrl, req.url.c_str());
    }
    if (m_dropdownMethod && lv_obj_is_valid(m_dropdownMethod)) {
        uint16_t idx = static_cast<uint16_t>(req.method);
        lv_dropdown_set_selected(m_dropdownMethod, idx);
        uint32_t col = getMethodColor(req.method);
        lv_obj_set_style_text_color(m_dropdownMethod, lv_color_hex(col), 0);
        lv_obj_set_style_border_color(m_dropdownMethod, lv_color_hex(col), 0);
    }

    clearHeaders();
    for (const auto& h : req.headers) {
        addHeaderRow(h.key, h.value);
    }
    if (m_taBody && lv_obj_is_valid(m_taBody)) {
        lv_textarea_set_text(m_taBody, req.body.c_str());
    }

    if (req.timeoutMs > 0) {
        m_timeoutMs = req.timeoutMs;
        updateTimeoutButtons();
    }
    m_tlsInsecure = req.insecure;
    if (m_swTlsInsecure && lv_obj_is_valid(m_swTlsInsecure)) {
        if (m_tlsInsecure) lv_obj_add_state(m_swTlsInsecure, LV_STATE_CHECKED);
        else lv_obj_remove_state(m_swTlsInsecure, LV_STATE_CHECKED);
    }

    updateTabLabels();

    if (autoSend) {
        sendRequest();
    } else {
        UIManager::showToast("Peticion cargada");
    }
}

void RestProberView::sendRequest() {
    UIManager::closeKeyboard();

    http::HttpRequest req = buildRequestFromUi();
    if (req.url.empty() || req.url == "http://" || req.url == "https://") {
        UIManager::showToast("Ingresa una URL valida");
        return;
    }

    setSendBusy(true);
    switchMainTab(1); // Mostrar panel Respuesta

    if (m_taResponseBody && lv_obj_is_valid(m_taResponseBody)) {
        lv_textarea_set_text(m_taResponseBody, "Enviando peticion HTTP...");
    }

    bool started = cbdos::network::RestProberService::getInstance().sendRequestAsync(
        req, [](const http::HttpResponse& resp) {
            auto* pResp = new http::HttpResponse(resp);
            lv_async_call([](void* data) {
                auto* r = static_cast<http::HttpResponse*>(data);
                auto currentView = UIManager::getInstance().getCurrentView();
                if (currentView && currentView->getViewName() == "RestProberView" && r) {
                    auto* self = static_cast<RestProberView*>(currentView.get());
                    self->renderResponse(*r);
                }
                delete r;
            }, pResp);
        });

    if (!started) {
        auto lastErr = cbdos::network::RestProberService::getInstance().getLastResponse();
        renderResponse(lastErr);
    }
}

} // namespace ui
} // namespace cbdos
