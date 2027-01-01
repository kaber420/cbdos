#pragma once

#include "desktop/BaseView.hpp"
#include <lvgl.h>

namespace cbdos {
namespace ui {

class TaskManagerView : public BaseView {
public:
    TaskManagerView();
    ~TaskManagerView() override = default;

    bool onCreate(lv_obj_t* parent) override;
    void onShow() override;
    void onHide() override;
    void onDestroy() override;

private:
    enum class Tab : uint8_t {
        Services = 0,
        Tasks = 1
    };

    void rebuildContent();
    void buildServicesTab();
    void buildTasksTab();
    void startRefreshTimer();
    void stopRefreshTimer();

    Tab m_activeTab = Tab::Services;
    lv_obj_t* m_memSummary = nullptr;
    lv_obj_t* m_tabServicesBtn = nullptr;
    lv_obj_t* m_tabTasksBtn = nullptr;
    lv_obj_t* m_content = nullptr;
    lv_timer_t* m_refreshTimer = nullptr;
};

} // namespace ui
} // namespace cbdos
