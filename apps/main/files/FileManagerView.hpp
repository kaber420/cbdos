#pragma once

#include "BaseView.hpp"
#include "cbdos/storage.hpp"
#include <lvgl.h>
#include <string>
#include <vector>

namespace cbdos {
namespace ui {

class FileManagerView : public BaseView {
public:
    explicit FileManagerView(const std::string& initialPath = "/");
    virtual ~FileManagerView() = default;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;
    void onShow() override;
    void onHide() override;
    void onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) override;

    void refreshCurrentView();

private:
    enum class SortMode : uint8_t {
        Name = 0,
        Size = 1,
        Type = 2
    };

    struct PaneState {
        cbdos::storage::StorageType storage = cbdos::storage::StorageType::SdCard;
        std::string currentPath = "/";
        std::vector<cbdos::storage::FileEntry> entries;
        int selectedIndex = -1;

        lv_obj_t* card = nullptr;
        lv_obj_t* btnSd = nullptr;
        lv_obj_t* btnFlash = nullptr;
        lv_obj_t* btnUsb = nullptr;
        lv_obj_t* btnUp = nullptr;
        lv_obj_t* pathLabel = nullptr;
        lv_obj_t* usageBar = nullptr;
        lv_obj_t* usageLabel = nullptr;
        lv_obj_t* listContainer = nullptr;
        std::vector<lv_obj_t*> rowObjs;
    };

    PaneState m_panes[2];
    int m_activePane = 0;
    bool m_dualPane = true;
    bool m_forensicMode = false;
    SortMode m_sortMode = SortMode::Name;

    // UI Containers & Bars
    lv_obj_t* m_panesContainer = nullptr;
    lv_obj_t* m_btnToggleDual = nullptr;
    lv_obj_t* m_lblToggleDual = nullptr;
    lv_obj_t* m_btnSort = nullptr;
    lv_obj_t* m_lblSort = nullptr;
    lv_obj_t* m_btnForensic = nullptr;

    // Bottom Commander Action Bar
    lv_obj_t* m_btnOpen = nullptr;
    lv_obj_t* m_btnCopy = nullptr;
    lv_obj_t* m_btnMove = nullptr;
    lv_obj_t* m_btnMkdir = nullptr;
    lv_obj_t* m_btnDelete = nullptr;

    // Active Modal
    lv_obj_t* m_modalMask = nullptr;
    lv_obj_t* m_mkdirTa = nullptr;

    // Build helpers
    void buildToolbar(lv_obj_t* parent);
    void buildPane(lv_obj_t* parent, int paneIdx);
    void buildActionBar(lv_obj_t* parent);

    // State & Refresh helpers
    void refreshPane(int paneIdx);
    void refreshAll();
    void updatePaneVisuals(int paneIdx);
    void updatePaneStorageBar(int paneIdx);
    void updatePanePathLabel(int paneIdx);
    void updateToolbarState();
    void updateActionBarState();
    void applyDualPaneLayout();
    void applyRowSelectionStyle(int paneIdx, int rowIdx, bool selected);
    void setActivePane(int paneIdx);
    void selectRow(int paneIdx, int rowIdx);
    void switchPaneStorage(int paneIdx, cbdos::storage::StorageType type);
    void navigateUp(int paneIdx);
    void sortEntries(std::vector<cbdos::storage::FileEntry>& entries) const;

    // Actions
    void openSelectedInActivePane();
    void copySelectedToOtherPane();
    void moveSelectedToOtherPane();
    void cycleSortMode();
    void toggleDualPane();
    void toggleForensicMode();
    void closeActiveModal();

    // Modals
    void showDeleteConfirmModal(int paneIdx, const cbdos::storage::FileEntry& file);
    void showRecoveryModal(int paneIdx, const cbdos::storage::FileEntry& file);
    void showMkdirModal();
    void confirmMkdir();

    // Static callbacks
    static void paneFocusCb(lv_event_t* e);
    static void unitClickCb(lv_event_t* e);
    static void btnUpClickCb(lv_event_t* e);
    static void rowClickCb(lv_event_t* e);
    static void btnToggleDualCb(lv_event_t* e);
    static void btnSortCb(lv_event_t* e);
    static void btnForensicCb(lv_event_t* e);
    static void btnOpenCb(lv_event_t* e);
    static void btnCopyCb(lv_event_t* e);
    static void btnMoveCb(lv_event_t* e);
    static void btnMkdirCb(lv_event_t* e);
    static void btnDeleteCb(lv_event_t* e);
    static void modalCancelCb(lv_event_t* e);
    static void modalConfirmDeleteCb(lv_event_t* e);
    static void modalConfirmMkdirCb(lv_event_t* e);
};

} // namespace ui
} // namespace cbdos
