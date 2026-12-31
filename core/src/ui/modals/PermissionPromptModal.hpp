#pragma once

#include "cbdos/permissions.hpp"
#include <functional>

namespace cbdos {
namespace ui {

class PermissionPromptModal {
public:
    // Encola el modal de permiso en SystemModalCoordinator (prioridad High).
    // allowRemember debe ser true únicamente para SystemNative con GlobalPolicy::PerApp.
    static void show(const cbdos::permissions::PermissionRequest& req,
                     bool allowRemember,
                     std::function<void(cbdos::permissions::GrantResult)> onResult);
};

} // namespace ui
} // namespace cbdos
