#include "../RestProberView.hpp"
#include "RestProberCommon.hpp"
#include "../../UIManager.hpp"
#include "../../themes/DefaultTheme.h"
#include "../../../network/RestProberService.hpp"
#include "../../../network/CollectionImporter.hpp"
#include "cbdos/storage.hpp"

#include <cstdio>

namespace cbdos {
namespace ui {

namespace {

lv_obj_t* createModalBackdrop(lv_obj_t* parent, const char* title, lv_obj_t** outCard) {
    using namespace restprober;

    lv_obj_t* bg = lv_obj_create(parent);
    lv_obj_set_size(bg, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(bg, 0, 0);
    lv_obj_set_style_bg_color(bg, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(bg, LV_OPA_70, 0);
    lv_obj_set_style_border_width(bg, 0, 0);
    lv_obj_set_style_radius(bg, 0, 0);
    lv_obj_set_flex_flow(bg, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(bg, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(bg, 12, 0);
    lv_obj_add_flag(bg, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(bg, LV_OBJ_FLAG_IGNORE_LAYOUT);
    DefaultTheme::disableScroll(bg);

    lv_obj_t* card = lv_obj_create(bg);
    lv_obj_set_width(card, LV_PCT(96));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    lv_obj_set_style_max_height(card, LV_PCT(90), 0);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(card, 12, 0);
    lv_obj_set_style_pad_gap(card, 8, 0);
    DefaultTheme::applyRaisedCard(card, 12);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);

    lv_obj_t* lbl = lv_label_create(card);
    lv_label_set_text(lbl, title);
    lv_obj_set_style_text_color(lbl, lv_color_hex(kColAccent), 0);

    if (outCard) *outCard = card;
    return bg;
}

std::string suggestNameFromRequest(const http::HttpRequest& req) {
    std::string name = std::string(http::httpMethodToString(req.method)) + "_";
    std::string u = req.url;
    size_t scheme = u.find("://");
    if (scheme != std::string::npos) u = u.substr(scheme + 3);
    size_t q = u.find('?');
    if (q != std::string::npos) u = u.substr(0, q);
    if (u.size() > 24) u.resize(24);
    for (char& c : u) {
        if (c == '/' || c == ':' || c == '.') c = '_';
    }
    name += u.empty() ? "req" : u;
    return name;
}

} // namespace

void RestProberView::closeActiveModal() {
    if (m_activeModal && lv_obj_is_valid(m_activeModal)) {
        UIManager::closeKeyboard();
        lv_obj_delete(m_activeModal);
    }
    m_activeModal = nullptr;
}

void RestProberView::openSaveModal() {
    using namespace restprober;
    if (!m_container) return;
    closeActiveModal();

    http::HttpRequest req = buildRequestFromUi();
    if (req.url.empty() || req.url == "http://" || req.url == "https://") {
        UIManager::showToast("Nada que guardar: URL vacia");
        return;
    }

    lv_obj_t* card = nullptr;
    m_activeModal = createModalBackdrop(m_container, LV_SYMBOL_SAVE " Guardar peticion", &card);

    lv_obj_t* taName = lv_textarea_create(card);
    lv_textarea_set_one_line(taName, true);
    lv_obj_set_size(taName, LV_PCT(100), 38);
    std::string suggested = suggestNameFromRequest(req);
    lv_textarea_set_text(taName, suggested.c_str());
    DefaultTheme::applyTextArea(taName, 8);
    UIManager::attachKeyboard(taName);

    lv_obj_t* row = lv_obj_create(card);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_pad_gap(row, 8, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    DefaultTheme::disableScroll(row);

    struct SaveCtx {
        RestProberView* view;
        lv_obj_t* ta;
        http::HttpRequest req;
    };
    auto* ctx = new SaveCtx{this, taName, req};

    lv_obj_t* btnSave = lv_button_create(row);
    lv_obj_set_height(btnSave, 36);
    lv_obj_set_flex_grow(btnSave, 1);
    DefaultTheme::applyButton(btnSave, 8);
    lv_obj_set_style_border_color(btnSave, lv_color_hex(kColAccent), 0);
    lv_obj_t* lblS = lv_label_create(btnSave);
    lv_label_set_text(lblS, LV_SYMBOL_SAVE " Guardar");
    lv_obj_set_style_text_color(lblS, lv_color_hex(kColAccent), 0);
    lv_obj_center(lblS);
    lv_obj_add_event_cb(btnSave, [](lv_event_t* e) {
        auto* c = static_cast<SaveCtx*>(lv_event_get_user_data(e));
        if (!c || !c->view) return;
        std::string name = lv_textarea_get_text(c->ta);
        if (name.empty()) {
            UIManager::showToast("Ingresa un nombre");
            return;
        }
        bool ok = cbdos::network::RestProberService::getInstance().saveRequest(name, c->req);
        c->view->closeActiveModal();
        if (ok) {
            UIManager::showToast("Peticion guardada");
            c->view->rebuildCollectionsList();
        } else {
            UIManager::showToast("Error al guardar");
        }
    }, LV_EVENT_CLICKED, ctx);
    lv_obj_add_event_cb(m_activeModal, [](lv_event_t* e) {
        if (lv_event_get_code(e) == LV_EVENT_DELETE) {
            delete static_cast<SaveCtx*>(lv_event_get_user_data(e));
        }
    }, LV_EVENT_DELETE, ctx);

    lv_obj_t* btnCancel = lv_button_create(row);
    lv_obj_set_height(btnCancel, 36);
    lv_obj_set_width(btnCancel, 90);
    DefaultTheme::applyButton(btnCancel, 8);
    lv_obj_t* lblC = lv_label_create(btnCancel);
    lv_label_set_text(lblC, "Cancelar");
    lv_obj_center(lblC);
    lv_obj_add_event_cb(btnCancel, [](lv_event_t* e) {
        auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (self) self->closeActiveModal();
    }, LV_EVENT_CLICKED, this);
}

void RestProberView::openEnvVarsModal() {
    using namespace restprober;
    if (!m_container) return;
    closeActiveModal();

    lv_obj_t* card = nullptr;
    m_activeModal = createModalBackdrop(m_container, "{{}} Variables de entorno", &card);

    lv_obj_t* hint = lv_label_create(card);
    lv_label_set_text(hint, "Uso en URL/Headers/Body: {{clave}}\nDinamicas: {{gateway}}, {{iot_ip}}");
    lv_obj_set_width(hint, LV_PCT(100));
    lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(hint, lv_color_hex(kColTextMuted), 0);

    // Lista de variables existentes
    lv_obj_t* listCont = lv_obj_create(card);
    lv_obj_set_size(listCont, LV_PCT(100), 120);
    lv_obj_set_flex_flow(listCont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(listCont, 4, 0);
    lv_obj_set_style_pad_gap(listCont, 4, 0);
    DefaultTheme::applySunkenCard(listCont, 8);
    lv_obj_add_flag(listCont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(listCont, LV_DIR_VER);

    auto vars = cbdos::network::RestProberService::getInstance().listEnvVars();
    if (vars.empty()) {
        lv_obj_t* l = lv_label_create(listCont);
        lv_label_set_text(l, "Sin variables personalizadas.");
        lv_obj_set_style_text_color(l, lv_color_hex(kColTextMuted), 0);
    } else {
        for (const auto& v : vars) {
            lv_obj_t* r = lv_obj_create(listCont);
            lv_obj_set_size(r, LV_PCT(100), LV_SIZE_CONTENT);
            lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
            lv_obj_set_style_pad_all(r, 4, 0);
            lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(r, 0, 0);
            DefaultTheme::disableScroll(r);

            std::string txt = "{{" + v.key + "}} = " + v.value;
            lv_obj_t* lv = lv_label_create(r);
            lv_label_set_text(lv, txt.c_str());
            lv_obj_set_flex_grow(lv, 1);
            lv_label_set_long_mode(lv, LV_LABEL_LONG_DOT);
            lv_obj_set_style_text_color(lv, lv_color_hex(kColText), 0);

            struct DelVarCtx { RestProberView* view; std::string key; };
            auto* dv = new DelVarCtx{this, v.key};
            lv_obj_t* bDel = lv_button_create(r);
            lv_obj_set_size(bDel, 28, 24);
            DefaultTheme::applyButton(bDel, 4);
            lv_obj_set_style_border_color(bDel, lv_color_hex(kColRed), 0);
            lv_obj_t* ld = lv_label_create(bDel);
            lv_label_set_text(ld, LV_SYMBOL_TRASH);
            lv_obj_set_style_text_color(ld, lv_color_hex(kColRed), 0);
            lv_obj_center(ld);
            lv_obj_add_event_cb(bDel, [](lv_event_t* e) {
                auto* d = static_cast<DelVarCtx*>(lv_event_get_user_data(e));
                if (!d || !d->view) return;
                cbdos::network::RestProberService::getInstance().deleteEnvVar(d->key);
                d->view->openEnvVarsModal();
            }, LV_EVENT_CLICKED, dv);
            lv_obj_add_event_cb(bDel, [](lv_event_t* e) {
                if (lv_event_get_code(e) == LV_EVENT_DELETE) {
                    delete static_cast<DelVarCtx*>(lv_event_get_user_data(e));
                }
            }, LV_EVENT_DELETE, dv);
        }
    }

    // Fila para agregar nueva variable
    lv_obj_t* addRow = lv_obj_create(card);
    lv_obj_set_size(addRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(addRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(addRow, 0, 0);
    lv_obj_set_style_pad_gap(addRow, 6, 0);
    lv_obj_set_style_bg_opa(addRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(addRow, 0, 0);
    DefaultTheme::disableScroll(addRow);

    lv_obj_t* taKey = lv_textarea_create(addRow);
    lv_textarea_set_one_line(taKey, true);
    lv_obj_set_height(taKey, 36);
    lv_obj_set_flex_grow(taKey, 1);
    lv_textarea_set_placeholder_text(taKey, "clave");
    DefaultTheme::applyTextArea(taKey, 6);
    UIManager::attachKeyboard(taKey);

    lv_obj_t* taVal = lv_textarea_create(addRow);
    lv_textarea_set_one_line(taVal, true);
    lv_obj_set_height(taVal, 36);
    lv_obj_set_flex_grow(taVal, 1);
    lv_textarea_set_placeholder_text(taVal, "valor");
    DefaultTheme::applyTextArea(taVal, 6);
    UIManager::attachKeyboard(taVal);

    struct AddVarCtx { RestProberView* view; lv_obj_t* k; lv_obj_t* v; };
    auto* av = new AddVarCtx{this, taKey, taVal};

    lv_obj_t* btnRow = lv_obj_create(card);
    lv_obj_set_size(btnRow, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(btnRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(btnRow, 0, 0);
    lv_obj_set_style_pad_gap(btnRow, 8, 0);
    lv_obj_set_style_bg_opa(btnRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(btnRow, 0, 0);
    DefaultTheme::disableScroll(btnRow);

    lv_obj_t* btnAdd = lv_button_create(btnRow);
    lv_obj_set_height(btnAdd, 34);
    lv_obj_set_flex_grow(btnAdd, 1);
    DefaultTheme::applyButton(btnAdd, 8);
    lv_obj_set_style_border_color(btnAdd, lv_color_hex(kColAccent), 0);
    lv_obj_t* lA = lv_label_create(btnAdd);
    lv_label_set_text(lA, LV_SYMBOL_PLUS " Guardar var");
    lv_obj_set_style_text_color(lA, lv_color_hex(kColAccent), 0);
    lv_obj_center(lA);
    lv_obj_add_event_cb(btnAdd, [](lv_event_t* e) {
        auto* c = static_cast<AddVarCtx*>(lv_event_get_user_data(e));
        if (!c || !c->view) return;
        std::string key = lv_textarea_get_text(c->k);
        std::string val = lv_textarea_get_text(c->v);
        if (key.empty()) {
            UIManager::showToast("Ingresa una clave");
            return;
        }
        cbdos::network::RestProberService::getInstance().setEnvVar(key, val);
        UIManager::showToast("Variable guardada");
        c->view->openEnvVarsModal();
    }, LV_EVENT_CLICKED, av);
    lv_obj_add_event_cb(m_activeModal, [](lv_event_t* e) {
        if (lv_event_get_code(e) == LV_EVENT_DELETE) {
            delete static_cast<AddVarCtx*>(lv_event_get_user_data(e));
        }
    }, LV_EVENT_DELETE, av);

    lv_obj_t* btnClose = lv_button_create(btnRow);
    lv_obj_set_height(btnClose, 34);
    lv_obj_set_width(btnClose, 84);
    DefaultTheme::applyButton(btnClose, 8);
    lv_obj_t* lC = lv_label_create(btnClose);
    lv_label_set_text(lC, "Cerrar");
    lv_obj_center(lC);
    lv_obj_add_event_cb(btnClose, [](lv_event_t* e) {
        auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (self) self->closeActiveModal();
    }, LV_EVENT_CLICKED, this);
}

void RestProberView::openImportSdModal() {
    using namespace restprober;
    if (!m_container) return;
    closeActiveModal();

    lv_obj_t* card = nullptr;
    m_activeModal = createModalBackdrop(m_container, LV_SYMBOL_SD_CARD " Importar JSON (SD/Flash)", &card);

    lv_obj_t* listCont = lv_obj_create(card);
    lv_obj_set_size(listCont, LV_PCT(100), 160);
    lv_obj_set_flex_flow(listCont, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(listCont, 4, 0);
    lv_obj_set_style_pad_gap(listCont, 5, 0);
    DefaultTheme::applySunkenCard(listCont, 8);
    lv_obj_add_flag(listCont, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(listCont, LV_DIR_VER);

    int found = 0;
    const char* dirs[2] = {"/sdcard/rest", "/littlefs/rest"};
    for (const char* dir : dirs) {
        auto entries = cbdos::storage::listDir(dir);
        for (const auto& entry : entries) {
            if (entry.isDirectory) continue;
            if (entry.name.size() <= 5) continue;
            std::string ext = entry.name.substr(entry.name.size() - 5);
            if (ext != ".json") continue;
            found++;

            lv_obj_t* btn = lv_button_create(listCont);
            lv_obj_set_size(btn, LV_PCT(100), 34);
            DefaultTheme::applyButton(btn, 6);
            lv_obj_t* l = lv_label_create(btn);
            std::string fullPath = std::string(dir) + "/" + entry.name;
            lv_label_set_text(l, entry.name.c_str());
            lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
            lv_obj_set_width(l, LV_PCT(100));
            lv_obj_center(l);

            struct FileCtx { RestProberView* view; std::string path; std::string name; };
            auto* fc = new FileCtx{this, fullPath, entry.name.substr(0, entry.name.size() - 5)};
            lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                auto* c = static_cast<FileCtx*>(lv_event_get_user_data(e));
                if (!c || !c->view) return;
                std::string content = cbdos::storage::readFile(c->path.c_str());
                auto res = cbdos::network::CollectionImporter::import(content, c->name);
                c->view->closeActiveModal();
                char msg[96];
                if (res.ok) {
                    snprintf(msg, sizeof(msg), "Importados %d endpoints de %s",
                             res.imported, res.collectionName.c_str());
                    c->view->rebuildCollectionsList();
                } else {
                    snprintf(msg, sizeof(msg), "%s", res.errorMessage.c_str());
                }
                UIManager::showToast(msg, 3500);
            }, LV_EVENT_CLICKED, fc);
            lv_obj_add_event_cb(btn, [](lv_event_t* e) {
                if (lv_event_get_code(e) == LV_EVENT_DELETE) {
                    delete static_cast<FileCtx*>(lv_event_get_user_data(e));
                }
            }, LV_EVENT_DELETE, fc);
        }
    }

    if (found == 0) {
        lv_obj_t* l = lv_label_create(listCont);
        lv_label_set_text(l, "Coloca archivos .json (OpenAPI 3 o Postman v2) en /sdcard/rest o /littlefs/rest.");
        lv_obj_set_width(l, LV_PCT(100));
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_color(l, lv_color_hex(kColTextMuted), 0);
        lv_obj_set_style_pad_all(l, 6, 0);
    }

    lv_obj_t* btnClose = lv_button_create(card);
    lv_obj_set_size(btnClose, LV_PCT(100), 34);
    DefaultTheme::applyButton(btnClose, 8);
    lv_obj_t* lc = lv_label_create(btnClose);
    lv_label_set_text(lc, "Cerrar");
    lv_obj_center(lc);
    lv_obj_add_event_cb(btnClose, [](lv_event_t* e) {
        auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (self) self->closeActiveModal();
    }, LV_EVENT_CLICKED, this);
}

void RestProberView::openImportUrlModal() {
    using namespace restprober;
    if (!m_container) return;
    closeActiveModal();

    lv_obj_t* card = nullptr;
    m_activeModal = createModalBackdrop(m_container, LV_SYMBOL_DOWNLOAD " Importar desde URL", &card);

    lv_obj_t* taUrl = lv_textarea_create(card);
    lv_textarea_set_one_line(taUrl, true);
    lv_obj_set_size(taUrl, LV_PCT(100), 38);
    lv_textarea_set_placeholder_text(taUrl, "http://.../openapi.json");
    lv_textarea_set_text(taUrl, "http://");
    DefaultTheme::applyTextArea(taUrl, 8);
    UIManager::attachKeyboard(taUrl);

    lv_obj_t* row = lv_obj_create(card);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_pad_gap(row, 8, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    DefaultTheme::disableScroll(row);

    struct UrlCtx { RestProberView* view; lv_obj_t* ta; };
    auto* ctx = new UrlCtx{this, taUrl};

    lv_obj_t* btnGo = lv_button_create(row);
    lv_obj_set_height(btnGo, 36);
    lv_obj_set_flex_grow(btnGo, 1);
    DefaultTheme::applyButton(btnGo, 8);
    lv_obj_set_style_border_color(btnGo, lv_color_hex(kColAccent), 0);
    lv_obj_t* lg = lv_label_create(btnGo);
    lv_label_set_text(lg, LV_SYMBOL_DOWNLOAD " Importar");
    lv_obj_set_style_text_color(lg, lv_color_hex(kColAccent), 0);
    lv_obj_center(lg);
    lv_obj_add_event_cb(btnGo, [](lv_event_t* e) {
        auto* c = static_cast<UrlCtx*>(lv_event_get_user_data(e));
        if (!c || !c->view) return;
        std::string url = lv_textarea_get_text(c->ta);
        if (url.empty() || url == "http://" || url == "https://") {
            UIManager::showToast("Ingresa una URL valida");
            return;
        }
        c->view->closeActiveModal();
        UIManager::showToast("Descargando coleccion...");

        http::HttpRequest req;
        req.method = http::HttpMethod::Get;
        req.url = url;
        req.timeoutMs = 15000;
        req.insecure = true;
        req.maxBodyCaptureBytes = cbdos::network::CollectionImporter::kMaxFileBytes;

        bool started = cbdos::network::RestProberService::getInstance().sendRequestAsync(
            req, [](const http::HttpResponse& resp) {
                auto* resPtr = new cbdos::network::CollectionImportResult();
                if (!resp.success || resp.body.empty()) {
                    resPtr->ok = false;
                    resPtr->errorMessage = resp.errorMessage.empty()
                                               ? "Descarga fallida"
                                               : resp.errorMessage;
                } else {
                    *resPtr = cbdos::network::CollectionImporter::import(resp.body);
                }
                lv_async_call([](void* data) {
                    auto* r = static_cast<cbdos::network::CollectionImportResult*>(data);
                    if (r) {
                        char msg[96];
                        if (r->ok) {
                            snprintf(msg, sizeof(msg), "Importados %d endpoints", r->imported);
                            auto cur = UIManager::getInstance().getCurrentView();
                            if (cur && cur->getViewName() == "RestProberView") {
                                static_cast<RestProberView*>(cur.get())->rebuildCollectionsList();
                            }
                        } else {
                            snprintf(msg, sizeof(msg), "%s", r->errorMessage.c_str());
                        }
                        UIManager::showToast(msg, 3500);
                        delete r;
                    }
                }, resPtr);
            });

        if (!started) {
            auto err = cbdos::network::RestProberService::getInstance().getLastResponse();
            UIManager::showToast(err.errorMessage.empty() ? "Sin red o ocupado" : err.errorMessage.c_str());
        }
    }, LV_EVENT_CLICKED, ctx);
    lv_obj_add_event_cb(m_activeModal, [](lv_event_t* e) {
        if (lv_event_get_code(e) == LV_EVENT_DELETE) {
            delete static_cast<UrlCtx*>(lv_event_get_user_data(e));
        }
    }, LV_EVENT_DELETE, ctx);

    lv_obj_t* btnCancel = lv_button_create(row);
    lv_obj_set_height(btnCancel, 36);
    lv_obj_set_width(btnCancel, 88);
    DefaultTheme::applyButton(btnCancel, 8);
    lv_obj_t* lc = lv_label_create(btnCancel);
    lv_label_set_text(lc, "Cancelar");
    lv_obj_center(lc);
    lv_obj_add_event_cb(btnCancel, [](lv_event_t* e) {
        auto* self = static_cast<RestProberView*>(lv_event_get_user_data(e));
        if (self) self->closeActiveModal();
    }, LV_EVENT_CLICKED, this);
}

} // namespace ui
} // namespace cbdos
