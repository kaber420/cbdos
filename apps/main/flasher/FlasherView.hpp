#pragma once
#include "BaseView.hpp"
#include "cbdos/flasher.hpp"
#include <lvgl.h>
#include <string>
#include <vector>

namespace cbdos {
namespace ui {

class FlasherView : public BaseView {
public:
    FlasherView();
    ~FlasherView() override = default;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) override;

private:
    std::vector<cbdos::flasher::FlasherPreset> m_presets;
    std::vector<cbdos::flasher::FlasherPinOption> m_txRxPins;
    std::vector<cbdos::flasher::FlasherPinOption> m_bootRstPins;
    cbdos::flasher::FlasherHostInfo m_hostInfo;
    int m_selectedPresetIndex = 0;
    bool m_pinsExpanded = false;
    bool m_customOffsetMode = false;
    cbdos::flasher::FlasherConfig m_currentConfig;

    // UI Widgets - Card 1: Modo & Conexion
    lv_obj_t* m_lblModeTitle = nullptr;
    lv_obj_t* m_badgeBoard = nullptr;
    lv_obj_t* m_ddPresets = nullptr;
    lv_obj_t* m_lblPresetDesc = nullptr;
    lv_obj_t* m_wiringCont = nullptr;
    lv_obj_t* m_btnTogglePins = nullptr;
    lv_obj_t* m_lblTogglePins = nullptr;

    // UI Widgets - Card 2: Pines & UART (Contextual / Plegable)
    lv_obj_t* m_cardPinConfig = nullptr;
    lv_obj_t* m_lblPinTitle = nullptr;
    lv_obj_t* m_ddTxPin = nullptr;
    lv_obj_t* m_ddRxPin = nullptr;
    lv_obj_t* m_ddBootPin = nullptr;
    lv_obj_t* m_ddRstPin = nullptr;
    lv_obj_t* m_ddBaud = nullptr;

    // UI Widgets - Card 3: Firmware (.bin)
    lv_obj_t* m_lblFwTitle = nullptr;
    lv_obj_t* m_btnPickFile = nullptr;
    lv_obj_t* m_lblFirmwareSource = nullptr;
    lv_obj_t* m_ddOffset = nullptr;
    lv_obj_t* m_rowCustomOffset = nullptr;
    lv_obj_t* m_taCustomOffset = nullptr;
    lv_obj_t* m_keyboard = nullptr;

    // UI Widgets - Card 4: Ejecucion & Progreso
    lv_obj_t* m_lblStatus = nullptr;
    lv_obj_t* m_lblPercent = nullptr;
    lv_obj_t* m_barProgress = nullptr;
    lv_obj_t* m_lblLog = nullptr;
    lv_obj_t* m_btnStart = nullptr;
    lv_obj_t* m_lblBtn = nullptr;

    // Selector modal de archivos SD
    lv_obj_t* m_filePickerMask = nullptr;
    lv_obj_t* m_pickerListCont = nullptr;
    lv_obj_t* m_pickerPathLabel = nullptr;
    std::string m_pickerPath = "/sdcard";

    void buildPinLists();
    void renderWiringRows(const std::vector<cbdos::flasher::WiringItem>& items);
    void updateUIFromConfig();
    bool parseCustomOffset(uint32_t& outOffset) const;
    void hideKeyboard();
    void openFilePickerModal(const std::string& startPath = "/sdcard");
    void closeFilePickerModal();
    void renderPickerFileList();

    static void presetChangedCb(lv_event_t* e);
    static void togglePinsBtnCb(lv_event_t* e);
    static void baudChangedCb(lv_event_t* e);
    static void offsetChangedCb(lv_event_t* e);
    static void customOffsetFocusCb(lv_event_t* e);
    static void customOffsetChangedCb(lv_event_t* e);
    static void pinDropdownChangedCb(lv_event_t* e);
    static void pickFileBtnCb(lv_event_t* e);
    static void pickerCloseBtnCb(lv_event_t* e);
    static void pickerUpBtnCb(lv_event_t* e);
    static void pickerItemClickCb(lv_event_t* e);
    static void startFlashCb(lv_event_t* e);
};

} // namespace ui
} // namespace cbdos
