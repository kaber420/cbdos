#pragma once

#include "views/BaseView.hpp"
#include "../../security/kerberos/KerberosManager.hpp"
#include "../../security/kerberos/TotpManager.hpp"
#include <ctime>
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
    void buildStatusBar(lv_obj_t* parent);
    void buildTabs(lv_obj_t* parent);
    void buildPasskeysTab(lv_obj_t* tab);
    void buildTotpTab(lv_obj_t* tab);
    void buildPinTab(lv_obj_t* tab);

    void rebuildAccountsList();
    void rebuildTotpList();
    void updateTotpCodes(time_t now);
    void refreshPinUi();
    void updateUIState();

    void resetWipeConfirm();
    void resetPinClearConfirm();
    void openAddTotpModal();
    void closeAddTotpModal();

    static void openUsbModalCb(lv_event_t* e);
    static void wipeBtnCb(lv_event_t* e);
    static void deleteAccountCb(lv_event_t* e);
    static void openAddTotpCb(lv_event_t* e);
    static void cancelAddTotpCb(lv_event_t* e);
    static void saveAddTotpCb(lv_event_t* e);
    static void typeTotpCb(lv_event_t* e);
    static void deleteTotpCb(lv_event_t* e);
    static void savePinCb(lv_event_t* e);
    static void clearPinCb(lv_event_t* e);

    // Barra de estado superior
    lv_obj_t* m_lblUsbStatus = nullptr;
    lv_obj_t* m_lblPinBadge = nullptr;
    lv_obj_t* m_btnMode = nullptr;

    // Tabs
    lv_obj_t* m_tabview = nullptr;

    // Tab 1: Passkeys FIDO2
    lv_obj_t* m_lblAccountsHeader = nullptr;
    lv_obj_t* m_accountsList = nullptr;
    lv_obj_t* m_btnWipe = nullptr;
    lv_obj_t* m_lblWipe = nullptr;

    // Tab 2: 2FA TOTP
    lv_obj_t* m_lblTotpTimer = nullptr;
    lv_obj_t* m_totpList = nullptr;
    std::vector<lv_obj_t*> m_totpCodeLabels;

    // Modal agregar 2FA TOTP
    lv_obj_t* m_addTotpMask = nullptr;
    lv_obj_t* m_taTotpLabel = nullptr;
    lv_obj_t* m_taTotpSecret = nullptr;

    // Tab 3: PIN FIDO2
    lv_obj_t* m_lblPinStatus = nullptr;
    lv_obj_t* m_taPin = nullptr;
    lv_obj_t* m_btnClearPin = nullptr;
    lv_obj_t* m_lblClearPin = nullptr;

    // Estado cacheado reactivo
    std::vector<security::KerberosManager::AccountInfo> m_cachedAccounts;
    std::vector<security::TotpEntry> m_cachedTotp;
    uint32_t m_lastPktCount = UINT32_MAX;
    uint32_t m_lastCtr = UINT32_MAX;
    uint32_t m_lastAccountsRev = 0;
    uint32_t m_lastTotpRev = 0;
    uint64_t m_lastTotpStep = 0;
    time_t m_lastTotpSec = -1;
    bool m_lastClockSynced = false;

    bool m_confirmWipe = false;
    uint32_t m_confirmWipeMs = 0;
    bool m_confirmClearPin = false;
    uint32_t m_confirmClearPinMs = 0;
};

} // namespace ui
} // namespace cbdos
