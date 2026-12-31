#pragma once

#include "desktop/BaseView.hpp"
#include "cbdos/permissions.hpp"
#include <lvgl.h>

namespace cbdos {
namespace ui {

class PermissionsConfigView : public BaseView {
public:
    PermissionsConfigView();
    ~PermissionsConfigView() override = default;

    bool onCreate(lv_obj_t* parent) override;
    void onShow() override;
    void onDestroy() override;

private:
    void rebuildContent();
    void buildCapabilityCard(cbdos::permissions::Capability cap);

    lv_obj_t* m_listContainer = nullptr;
};

} // namespace ui
} // namespace cbdos
