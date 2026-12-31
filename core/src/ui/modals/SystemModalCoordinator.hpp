#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <lvgl.h>
#include <mutex>
#include <string>
#include <vector>

namespace cbdos {
namespace ui {

enum class ModalPriority : uint8_t {
    Normal = 0,
    High = 1,
    Critical = 2
};

struct SystemModalRequest {
    std::string id;
    ModalPriority priority = ModalPriority::Normal;
    // Crea el objeto raíz del modal en layerTop. Llamar a onDone() al cerrar.
    std::function<lv_obj_t*(lv_obj_t* layerTop, std::function<void()> onDone)> builder;
    std::function<void()> onDismissed = nullptr;
};

// Coordinador central de modales de sistema en lv_layer_top().
// Arbitra colisiones por prioridad, bloquea el teclado virtual y preserva foco lv_group.
class SystemModalCoordinator {
public:
    static SystemModalCoordinator& getInstance();

    void enqueue(SystemModalRequest req);
    bool cancel(const std::string& id);
    bool isModalActive() const;
    std::string getActiveModalId() const;

    // Debe llamarse desde UIManager::update() en el hilo LVGL.
    void update();

private:
    SystemModalCoordinator() = default;
    ~SystemModalCoordinator() = default;
    SystemModalCoordinator(const SystemModalCoordinator&) = delete;
    SystemModalCoordinator& operator=(const SystemModalCoordinator&) = delete;

    void closeActiveInternal(bool invokeDismissed);

    mutable std::mutex m_mutex;
    std::vector<SystemModalRequest> m_queue;
    std::atomic<bool> m_dirty{false};
    std::atomic<bool> m_closeRequested{false};

    // Solo hilo LVGL
    std::string m_activeId;
    lv_obj_t* m_activeRoot = nullptr;
    lv_obj_t* m_prevFocused = nullptr;
    std::function<void()> m_activeOnDismissed = nullptr;
};

} // namespace ui
} // namespace cbdos
