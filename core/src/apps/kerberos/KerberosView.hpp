#pragma once

#include "views/BaseView.hpp"
#include "../../security/kerberos/KerberosManager.hpp"
#include <lvgl.h>
#include <vector>

namespace cbdos {
namespace ui {

class KerberosView : public BaseView {
public:
    KerberosView();
    ~KerberosView() override = default;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;
    void onShow() override;
    void onHide() override;
    void onUpdate() override;
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) override;

private:
    void buildMainLayout(lv_obj_t* parent);
    void buildStatusCard(lv_obj_t* parent);
    void buildAccountsCard(lv_obj_t* parent);
    void rebuildAccountsList();
    void updateUIState();
    void resetWipeConfirm();

    static void openUsbModalCb(lv_event_t* e);
    static void wipeBtnCb(lv_event_t* e);
    static void deleteAccountCb(lv_event_t* e);

    lv_obj_t* m_statusCard = nullptr;
    lv_obj_t* m_lblUsbBadge = nullptr;
    lv_obj_t* m_lblUsbStatus = nullptr;
    lv_obj_t* m_lblCounter = nullptr;
    lv_obj_t* m_btnMode = nullptr;

    lv_obj_t* m_accountsCard = nullptr;
    lv_obj_t* m_accountsList = nullptr;
    lv_obj_t* m_btnWipe = nullptr;
    lv_obj_t* m_lblWipe = nullptr;

    std::vector<security::KerberosManager::AccountInfo> m_cachedAccounts;
    uint32_t m_lastPktCount = UINT32_MAX;
    uint32_t m_lastCtr = UINT32_MAX;
    uint32_t m_lastAccountsRev = 0;
    bool m_confirmWipe = false;
    uint32_t m_confirmWipeMs = 0;
};

} // namespace ui
} // namespace cbdos
