#pragma once

#include "BaseView.hpp"

namespace cbdos {
namespace ui {

class SystemInfoView : public BaseView {
public:
    SystemInfoView();
    ~SystemInfoView() override = default;

    bool onCreate(lv_obj_t* parent) override;
    void onDestroy() override;

private:
    void rebuildContent();
    static void refreshBtnCb(lv_event_t* e);
};

} // namespace ui
} // namespace cbdos
