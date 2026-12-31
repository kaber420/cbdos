#include "SystemModalCoordinator.hpp"
#include "../UIManager.hpp"
#include <algorithm>

namespace cbdos {
namespace ui {

SystemModalCoordinator& SystemModalCoordinator::getInstance() {
    static SystemModalCoordinator instance;
    return instance;
}

void SystemModalCoordinator::enqueue(SystemModalRequest req) {
    if (!req.builder) return;

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!req.id.empty()) {
            if (req.id == m_activeId) {
                return;
            }
            for (const auto& existing : m_queue) {
                if (existing.id == req.id) {
                    return;
                }
            }
        }

        // Insertar ordenado por prioridad descendente (FIFO dentro de la misma prioridad)
        auto it = std::find_if(m_queue.begin(), m_queue.end(),
                               [&req](const SystemModalRequest& existing) {
                                   return static_cast<uint8_t>(req.priority) >
                                          static_cast<uint8_t>(existing.priority);
                               });
        m_queue.insert(it, std::move(req));
    }

    m_dirty.store(true, std::memory_order_release);
}

bool SystemModalCoordinator::cancel(const std::string& id) {
    if (id.empty()) return false;

    bool found = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_activeId == id) {
            m_closeRequested.store(true, std::memory_order_release);
            m_dirty.store(true, std::memory_order_release);
            return true;
        }
        auto it = std::find_if(m_queue.begin(), m_queue.end(),
                               [&id](const SystemModalRequest& existing) {
                                   return existing.id == id;
                               });
        if (it != m_queue.end()) {
            m_queue.erase(it);
            found = true;
        }
    }
    return found;
}

bool SystemModalCoordinator::isModalActive() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return !m_activeId.empty() || (m_activeRoot && lv_obj_is_valid(m_activeRoot));
}

std::string SystemModalCoordinator::getActiveModalId() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_activeId;
}

void SystemModalCoordinator::closeActiveInternal(bool invokeDismissed) {
    // Restaurar foco síncronamente ANTES de lv_obj_delete_async
    if (m_prevFocused && lv_obj_is_valid(m_prevFocused)) {
        lv_group_t* grp = lv_group_get_default();
        if (grp) {
            lv_group_focus_obj(m_prevFocused);
        }
    }
    m_prevFocused = nullptr;

    lv_obj_t* toDelete = m_activeRoot;
    m_activeRoot = nullptr;

    auto onDismissed = std::move(m_activeOnDismissed);
    m_activeOnDismissed = nullptr;

    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_activeId.clear();
    }

    if (toDelete && lv_obj_is_valid(toDelete)) {
        lv_obj_delete_async(toDelete);
    }

    if (invokeDismissed && onDismissed) {
        onDismissed();
    }

    m_dirty.store(true, std::memory_order_release);
}

void SystemModalCoordinator::update() {
    // Si el modal activo fue borrado externamente, limpiar estado y restaurar foco
    if (m_activeRoot && !lv_obj_is_valid(m_activeRoot)) {
        m_activeRoot = nullptr;
        closeActiveInternal(true);
    }

    if (m_closeRequested.exchange(false, std::memory_order_acq_rel)) {
        if (m_activeRoot || !getActiveModalId().empty()) {
            closeActiveInternal(true);
        }
    }

    if (!m_dirty.exchange(false, std::memory_order_acq_rel)) {
        return;
    }

    if (m_activeRoot && lv_obj_is_valid(m_activeRoot)) {
        return;
    }

    SystemModalRequest next;
    bool hasNext = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_queue.empty()) {
            next = std::move(m_queue.front());
            m_queue.erase(m_queue.begin());
            m_activeId = next.id;
            hasNext = true;
        }
    }

    if (!hasNext) return;

    // Guardar foco actual antes de abrir el modal
    lv_group_t* grp = lv_group_get_default();
    m_prevFocused = grp ? lv_group_get_focused(grp) : nullptr;
    m_activeOnDismissed = std::move(next.onDismissed);

    UIManager::closeKeyboard();

    std::string activeIdSnapshot = next.id;
    auto onDone = [this, activeIdSnapshot]() {
        if (m_activeId == activeIdSnapshot) {
            closeActiveInternal(true);
        }
    };

    m_activeRoot = next.builder(lv_layer_top(), onDone);
    if (!m_activeRoot || !lv_obj_is_valid(m_activeRoot)) {
        m_activeRoot = nullptr;
        closeActiveInternal(true);
    }
}

} // namespace ui
} // namespace cbdos
