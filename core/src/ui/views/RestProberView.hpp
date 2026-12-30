#pragma once

#include "BaseView.hpp"
#include "cbdos/http.hpp"

#include <lvgl.h>
#include <string>
#include <vector>

namespace cbdos {
namespace ui {

class RestProberView : public BaseView {
public:
    explicit RestProberView(const std::string& initialUrl = "");
    ~RestProberView() override;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;
    void onShow() override;
    void onHide() override;

    void setTargetUrl(const std::string& url);

private:
    struct HeaderRowWidget {
        lv_obj_t* rowObj = nullptr;
        lv_obj_t* taKey = nullptr;
        lv_obj_t* taVal = nullptr;
    };

    // Submódulos UI (distribuidos en restprober/)
    void createControlBar(lv_obj_t* parent);
    void createTabBarAndPanes(lv_obj_t* parent);
    void setupCollectionsTab(lv_obj_t* pane);
    void setupResponseTab(lv_obj_t* pane);
    void setupAdvancedTab(lv_obj_t* pane);
    void setupHeadersSubPane(lv_obj_t* pane);
    void setupBodySubPane(lv_obj_t* pane);
    void setupOptionsSubPane(lv_obj_t* pane);

    // Modales (en RestProberView_Modals.cpp)
    void openSaveModal();
    void openEnvVarsModal();
    void openImportSdModal();
    void openImportUrlModal();
    void closeActiveModal();

    // Lógica interna
    void switchMainTab(int index);
    void switchAdvSubTab(int index);
    void updateTabLabels();
    void setSendBusy(bool busy);
    void loadRequestIntoUi(const http::HttpRequest& req, bool autoSend = false);
    http::HttpRequest buildRequestFromUi() const;
    void sendRequest();

    void renderResponse(const http::HttpResponse& response);
    void refreshResponseViewer();

    void addHeaderRow(const std::string& key = "", const std::string& val = "");
    void upsertHeader(const std::string& key, const std::string& val);
    void clearHeaders();
    void rebuildCollectionsList();
    void updateTimeoutButtons();

    // Callbacks estáticos LVGL
    static void sendBtnCb(lv_event_t* e);
    static void methodDropdownCb(lv_event_t* e);
    static void addHeaderBtnCb(lv_event_t* e);
    static void clearHeadersBtnCb(lv_event_t* e);

    std::string m_initialUrl;
    int m_activeMainTab = 0; // 0=Pruebas, 1=Respuesta, 2=Avanzado
    int m_activeAdvTab = 0;  // 0=Headers, 1=Body, 2=Auth/TLS

    // Opciones de petición
    uint32_t m_timeoutMs = 8000;
    bool m_tlsInsecure = true;

    // Estado de respuesta
    http::HttpResponse m_lastResponse;
    bool m_hasResponse = false;
    int m_respMode = 0;      // 0=Body, 1=Headers
    bool m_respPretty = true;

    // ControlBar
    lv_obj_t* m_dropdownMethod = nullptr;
    lv_obj_t* m_taUrl = nullptr;
    lv_obj_t* m_btnSend = nullptr;
    lv_obj_t* m_lblSend = nullptr;

    // Barra de pestañas principal (3 botones estilo DefaultTheme)
    lv_obj_t* m_tabBtns[3] = {nullptr, nullptr, nullptr};
    lv_obj_t* m_tabLbls[3] = {nullptr, nullptr, nullptr};
    lv_obj_t* m_panePruebas = nullptr;
    lv_obj_t* m_paneResponse = nullptr;
    lv_obj_t* m_paneAdvanced = nullptr;

    // Pestaña Pruebas
    lv_obj_t* m_listCollections = nullptr;

    // Pestaña Respuesta
    lv_obj_t* m_badgeStatus = nullptr;
    lv_obj_t* m_lblStatusCode = nullptr;
    lv_obj_t* m_lblRtt = nullptr;
    lv_obj_t* m_lblSize = nullptr;
    lv_obj_t* m_lblTlsWarn = nullptr;
    lv_obj_t* m_btnRespBody = nullptr;
    lv_obj_t* m_btnRespHeaders = nullptr;
    lv_obj_t* m_lblRespHeaders = nullptr;
    lv_obj_t* m_btnRespPretty = nullptr;
    lv_obj_t* m_lblRespPretty = nullptr;
    lv_obj_t* m_taResponseBody = nullptr;

    // Pestaña Avanzado
    lv_obj_t* m_advTabBtns[3] = {nullptr, nullptr, nullptr};
    lv_obj_t* m_advHeadersPane = nullptr;
    lv_obj_t* m_advBodyPane = nullptr;
    lv_obj_t* m_advOptionsPane = nullptr;

    // Sub-pestaña Headers
    lv_obj_t* m_headersListCont = nullptr;
    std::vector<HeaderRowWidget> m_headerRows;

    // Sub-pestaña Body
    lv_obj_t* m_taBody = nullptr;

    // Sub-pestaña Auth / TLS
    lv_obj_t* m_taAuthUser = nullptr;
    lv_obj_t* m_taAuthPass = nullptr;
    lv_obj_t* m_swTlsInsecure = nullptr;
    lv_obj_t* m_timeoutBtns[4] = {nullptr, nullptr, nullptr, nullptr};

    // Modal activo (si existe)
    lv_obj_t* m_activeModal = nullptr;
};

} // namespace ui
} // namespace cbdos
