#pragma once

#include "BaseView.hpp"
#include <string>
#include <vector>

namespace cbdos {
namespace ui {

class ShellConfigView : public BaseView {
public:
    ShellConfigView();
    ~ShellConfigView() override = default;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) override;

private:
    void rebuildContent();
    void showAddPicker(bool forRail);
    void hideAddPicker();
    std::string resolveEntryLabel(const std::string& id, bool isEnglish) const;

    static void policyBtnCb(lv_event_t* e);
    static void themeBtnCb(lv_event_t* e);
    static void surfaceBtnCb(lv_event_t* e);
    static void railMoveUpCb(lv_event_t* e);
    static void railMoveDownCb(lv_event_t* e);
    static void railRemoveCb(lv_event_t* e);
    static void railAddBtnCb(lv_event_t* e);

    static void dashMoveUpCb(lv_event_t* e);
    static void dashMoveDownCb(lv_event_t* e);
    static void dashRemoveCb(lv_event_t* e);
    static void dashAddBtnCb(lv_event_t* e);

    static void resetBtnCb(lv_event_t* e);
    static void pickerBackdropCb(lv_event_t* e);
    static void pickerItemCb(lv_event_t* e);
    static void pickerCloseCb(lv_event_t* e);

    std::vector<std::string> m_railIds;
    std::vector<std::string> m_dashIds;
    std::vector<std::string> m_pickerIds;
    lv_obj_t* m_pickerMask;
    bool m_pickerForRail;
};

} // namespace ui
} // namespace cbdos
