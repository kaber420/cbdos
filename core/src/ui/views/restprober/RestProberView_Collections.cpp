#include "../RestProberView.hpp"
#include "RestProberCommon.hpp"
#include "../../UIManager.hpp"
#include "../../themes/DefaultTheme.h"
#include "../../../network/RestProberService.hpp"

#include <cstdio>

namespace cbdos {
namespace ui {

namespace {

void addSectionTitle(lv_obj_t* parent, const char* title) {
    lv_obj_t* lbl = lv_label_create(parent);
    lv_label_set_text(lbl, title);
    lv_obj_set_style_text_color(lbl, lv_color_hex(restprober::kColTextMuted), 0);
    lv_obj_set_style_pad_top(lbl, 6, 0);
    lv_obj_set_style_pad_left(lbl, 2, 0);
}

lv_obj_t* createMethodBadge(lv_obj_t* parent, http::HttpMethod method) {
    uint32_t col = restprober::getMethodColor(method);
    lv_obj_t* badge = lv_obj_create(parent);
    lv_obj_set_size(badge, 54, 24);
    lv_obj_set_style_radius(badge, 6, 0);
    lv_obj_set_style_bg_color(badge, lv_color_hex(restprober::kColBgSunken), 0);
    lv_obj_set_style_bg_opa(badge, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(badge, lv_color_hex(col), 0);
    lv_obj_set_style_border_width(badge, 1, 0);
    lv_obj_set_style_pad_all(badge, 0, 0);
    DefaultTheme::disableScroll(badge);

    lv_obj_t* lbl = lv_label_create(badge);
    lv_label_set_text(lbl, http::httpMethodToString(method));
    lv_obj_set_style_text_color(lbl, lv_color_hex(col), 0);
    lv_obj_center(lbl);
    return badge;
}

struct ReqCardData {
    RestProberView* view;
    http::HttpRequest request;
    std::string filename;
    bool autoSend;
};

void deleteCardDataCb(lv_event_t* e) {
    if (lv_event_get_code(e) == LV_EVENT_DELETE) {
        delete static_cast<ReqCardData*>(lv_event_get_user_data(e));
    }
}

} // namespace

void RestProberView::setupCollectionsTab(lv_obj_t* pane) {
    using namespace restprober;

    lv_obj_set_flex_flow(pane, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(pane, 0, 0);
    lv_obj_set_style_pad_gap(pane, 6, 0);
    DefaultTheme::disableScroll(pane);

    // Barra superior de acciones rápidas: SD | URL | Vars
    lv_obj_t* actBar = lv_obj_create(pane);
    lv_obj_set_size(actBar, LV_PCT(100), 36);
    lv_obj_set_flex_flow(actBar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(actBar, 0, 0);
    lv_obj_set_style_pad_gap(actBar, 6, 0);
    lv_obj_set_style_bg_opa(actBar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(actBar, 0, 0);
    DefaultTheme::disableScroll(actBar);

    auto makeActBtn = [&](const char* label, uint32_t col, lv_event_cb_t cb) {
        lv_obj_t* btn = lv_button_create(actBar);
        lv_obj_set_height(btn, 34);
        lv_obj_set_flex_grow(btn, 1);
        DefaultTheme::applyButton(btn, 8);
        lv_obj_set_style_border_color(btn, lv_color_hex(col), 0);
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, this);
        lv_obj_t* lbl = lv_label_create(btn);
        lv_label_set_text(lbl, label);
        lv_obj_set_style_text_color(lbl, lv_color_hex(col), 0);
        lv_obj_center(lbl);
    };

    makeActBtn(LV_SYMBOL_SD_CARD " SD", kColAccent, [](lv_event_t* e) {
        auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (self) self->openImportSdModal();
    });
    makeActBtn(LV_SYMBOL_DOWNLOAD " URL", kColBlue, [](lv_event_t* e) {
        auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (self) self->openImportUrlModal();
    });
    makeActBtn("{{}} Vars", kColPurple, [](lv_event_t* e) {
        auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (self) self->openEnvVarsModal();
    });

    // Lista scrollable en columna flex (sin lv_list deprecado)
    m_listCollections = lv_obj_create(pane);
    lv_obj_set_size(m_listCollections, LV_PCT(100), LV_PCT(100));
    lv_obj_set_flex_grow(m_listCollections, 1);
    lv_obj_set_flex_flow(m_listCollections, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(m_listCollections, 6, 0);
    lv_obj_set_style_pad_gap(m_listCollections, 6, 0);
    DefaultTheme::applySunkenCard(m_listCollections, 10);
    lv_obj_add_flag(m_listCollections, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(m_listCollections, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(m_listCollections, LV_SCROLLBAR_MODE_AUTO);
}

void RestProberView::rebuildCollectionsList() {
    if (!m_listCollections || !lv_obj_is_valid(m_listCollections)) return;
    using namespace restprober;

    lv_obj_clean(m_listCollections);
    auto& svc = cbdos::network::RestProberService::getInstance();

    // 1. Pruebas rápidas (presets integrados)
    addSectionTitle(m_listCollections, "PRUEBAS RAPIDAS");
    auto presets = svc.getBuiltinPresets();
    for (const auto& preset : presets) {
        lv_obj_t* card = lv_obj_create(m_listCollections);
        lv_obj_set_size(card, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_all(card, 6, 0);
        lv_obj_set_style_pad_gap(card, 6, 0);
        DefaultTheme::applyRaisedCard(card, 8);
        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);

        createMethodBadge(card, preset.request.method);

        lv_obj_t* textCol = lv_obj_create(card);
        lv_obj_set_height(textCol, LV_SIZE_CONTENT);
        lv_obj_set_flex_grow(textCol, 1);
        lv_obj_set_flex_flow(textCol, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_pad_all(textCol, 0, 0);
        lv_obj_set_style_pad_gap(textCol, 2, 0);
        lv_obj_set_style_bg_opa(textCol, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(textCol, 0, 0);
        DefaultTheme::disableScroll(textCol);

        lv_obj_t* lblName = lv_label_create(textCol);
        lv_label_set_text(lblName, preset.name.c_str());
        lv_obj_set_width(lblName, LV_PCT(100));
        lv_label_set_long_mode(lblName, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_color(lblName, lv_color_hex(kColText), 0);

        lv_obj_t* lblUrl = lv_label_create(textCol);
        lv_label_set_text(lblUrl, preset.request.url.c_str());
        lv_obj_set_width(lblUrl, LV_PCT(100));
        lv_label_set_long_mode(lblUrl, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_color(lblUrl, lv_color_hex(kColTextMuted), 0);

        auto* loadData = new ReqCardData{this, preset.request, "", false};
        lv_obj_add_event_cb(card, [](lv_event_t* e) {
            auto* d = static_cast<ReqCardData*>(lv_event_get_user_data(e));
            if (d && d->view) d->view->loadRequestIntoUi(d->request, false);
        }, LV_EVENT_CLICKED, loadData);
        lv_obj_add_event_cb(card, deleteCardDataCb, LV_EVENT_DELETE, loadData);

        lv_obj_t* btnRun = lv_button_create(card);
        lv_obj_set_size(btnRun, 34, 30);
        DefaultTheme::applyButton(btnRun, 6);
        lv_obj_set_style_border_color(btnRun, lv_color_hex(kColAccent), 0);
        lv_obj_t* lblRun = lv_label_create(btnRun);
        lv_label_set_text(lblRun, LV_SYMBOL_PLAY);
        lv_obj_set_style_text_color(lblRun, lv_color_hex(kColAccent), 0);
        lv_obj_center(lblRun);

        auto* runData = new ReqCardData{this, preset.request, "", true};
        lv_obj_add_event_cb(btnRun, [](lv_event_t* e) {
            auto* d = static_cast<ReqCardData*>(lv_event_get_user_data(e));
            if (d && d->view) d->view->loadRequestIntoUi(d->request, true);
        }, LV_EVENT_CLICKED, runData);
        lv_obj_add_event_cb(btnRun, deleteCardDataCb, LV_EVENT_DELETE, runData);
    }

    // 2. Historial reciente de sesión
    auto history = svc.getHistory();
    if (!history.empty()) {
        lv_obj_t* hdrRow = lv_obj_create(m_listCollections);
        lv_obj_set_size(hdrRow, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_flex_flow(hdrRow, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(hdrRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_all(hdrRow, 0, 0);
        lv_obj_set_style_bg_opa(hdrRow, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(hdrRow, 0, 0);
        DefaultTheme::disableScroll(hdrRow);

        addSectionTitle(hdrRow, "RECIENTES");

        lv_obj_t* btnClrHist = lv_button_create(hdrRow);
        lv_obj_set_size(btnClrHist, LV_SIZE_CONTENT, 24);
        lv_obj_set_style_pad_hor(btnClrHist, 8, 0);
        DefaultTheme::applyButton(btnClrHist, 6);
        lv_obj_t* lblClr = lv_label_create(btnClrHist);
        lv_label_set_text(lblClr, "Limpiar");
        lv_obj_set_style_text_color(lblClr, lv_color_hex(kColTextMuted), 0);
        lv_obj_center(lblClr);
        lv_obj_add_event_cb(btnClrHist, [](lv_event_t* e) {
            cbdos::network::RestProberService::getInstance().clearHistory();
            auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
            if (self) self->rebuildCollectionsList();
        }, LV_EVENT_CLICKED, this);

        for (const auto& entry : history) {
            lv_obj_t* card = lv_obj_create(m_listCollections);
            lv_obj_set_size(card, LV_PCT(100), LV_SIZE_CONTENT);
            lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_all(card, 6, 0);
            lv_obj_set_style_pad_gap(card, 6, 0);
            DefaultTheme::applyRaisedCard(card, 8);
            lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);

            createMethodBadge(card, entry.request.method);

            lv_obj_t* lblUrl = lv_label_create(card);
            lv_label_set_text(lblUrl, entry.request.url.c_str());
            lv_obj_set_flex_grow(lblUrl, 1);
            lv_label_set_long_mode(lblUrl, LV_LABEL_LONG_DOT);
            lv_obj_set_style_text_color(lblUrl, lv_color_hex(kColText), 0);

            char statBuf[32];
            if (entry.statusCode > 0) {
                snprintf(statBuf, sizeof(statBuf), "%d  %ums", entry.statusCode, static_cast<unsigned>(entry.rttMs));
            } else {
                snprintf(statBuf, sizeof(statBuf), "ERR");
            }
            lv_obj_t* lblStat = lv_label_create(card);
            lv_label_set_text(lblStat, statBuf);
            lv_obj_set_style_text_color(lblStat, lv_color_hex(getStatusColor(entry.statusCode)), 0);

            auto* d = new ReqCardData{this, entry.request, "", false};
            lv_obj_add_event_cb(card, [](lv_event_t* e) {
                auto* data = static_cast<ReqCardData*>(lv_event_get_user_data(e));
                if (data && data->view) data->view->loadRequestIntoUi(data->request, false);
            }, LV_EVENT_CLICKED, d);
            lv_obj_add_event_cb(card, deleteCardDataCb, LV_EVENT_DELETE, d);
        }
    }

    // 3. Peticiones guardadas (/requests)
    addSectionTitle(m_listCollections, "GUARDADAS / IMPORTADAS");
    auto savedList = svc.listSavedRequests();
    if (savedList.empty()) {
        lv_obj_t* emptyLbl = lv_label_create(m_listCollections);
        lv_label_set_text(emptyLbl, "Sin peticiones guardadas. Usa guardar o importa OpenAPI/Postman.");
        lv_obj_set_width(emptyLbl, LV_PCT(100));
        lv_label_set_long_mode(emptyLbl, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_color(emptyLbl, lv_color_hex(kColTextMuted), 0);
        lv_obj_set_style_pad_all(emptyLbl, 6, 0);
    } else {
        for (const auto& saved : savedList) {
            lv_obj_t* card = lv_obj_create(m_listCollections);
            lv_obj_set_size(card, LV_PCT(100), LV_SIZE_CONTENT);
            lv_obj_set_flex_flow(card, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_all(card, 6, 0);
            lv_obj_set_style_pad_gap(card, 6, 0);
            DefaultTheme::applyRaisedCard(card, 8);
            lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);

            createMethodBadge(card, saved.request.method);

            lv_obj_t* textCol = lv_obj_create(card);
            lv_obj_set_height(textCol, LV_SIZE_CONTENT);
            lv_obj_set_flex_grow(textCol, 1);
            lv_obj_set_flex_flow(textCol, LV_FLEX_FLOW_COLUMN);
            lv_obj_set_style_pad_all(textCol, 0, 0);
            lv_obj_set_style_pad_gap(textCol, 2, 0);
            lv_obj_set_style_bg_opa(textCol, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(textCol, 0, 0);
            DefaultTheme::disableScroll(textCol);

            lv_obj_t* lblName = lv_label_create(textCol);
            lv_label_set_text(lblName, saved.name.c_str());
            lv_obj_set_width(lblName, LV_PCT(100));
            lv_label_set_long_mode(lblName, LV_LABEL_LONG_DOT);
            lv_obj_set_style_text_color(lblName, lv_color_hex(kColText), 0);

            lv_obj_t* lblUrl = lv_label_create(textCol);
            lv_label_set_text(lblUrl, saved.request.url.c_str());
            lv_obj_set_width(lblUrl, LV_PCT(100));
            lv_label_set_long_mode(lblUrl, LV_LABEL_LONG_DOT);
            lv_obj_set_style_text_color(lblUrl, lv_color_hex(kColTextMuted), 0);

            auto* loadData = new ReqCardData{this, saved.request, saved.filename, false};
            lv_obj_add_event_cb(card, [](lv_event_t* e) {
                auto* d = static_cast<ReqCardData*>(lv_event_get_user_data(e));
                if (d && d->view) d->view->loadRequestIntoUi(d->request, false);
            }, LV_EVENT_CLICKED, loadData);
            lv_obj_add_event_cb(card, deleteCardDataCb, LV_EVENT_DELETE, loadData);

            lv_obj_t* btnDel = lv_button_create(card);
            lv_obj_set_size(btnDel, 34, 30);
            DefaultTheme::applyButton(btnDel, 6);
            lv_obj_set_style_border_color(btnDel, lv_color_hex(kColRed), 0);
            lv_obj_t* lblDel = lv_label_create(btnDel);
            lv_label_set_text(lblDel, LV_SYMBOL_TRASH);
            lv_obj_set_style_text_color(lblDel, lv_color_hex(kColRed), 0);
            lv_obj_center(lblDel);

            auto* delData = new ReqCardData{this, {}, saved.filename, false};
            lv_obj_add_event_cb(btnDel, [](lv_event_t* e) {
                auto* d = static_cast<ReqCardData*>(lv_event_get_user_data(e));
                if (!d || !d->view) return;
                if (cbdos::network::RestProberService::getInstance().deleteRequest(d->filename)) {
                    UIManager::showToast("Peticion eliminada");
                } else {
                    UIManager::showToast("No se pudo eliminar");
                }
                d->view->rebuildCollectionsList();
            }, LV_EVENT_CLICKED, delData);
            lv_obj_add_event_cb(btnDel, deleteCardDataCb, LV_EVENT_DELETE, delData);
        }
    }
}

} // namespace ui
} // namespace cbdos
