#include "cbdos/notifications.hpp"
#include "cbdos/system.hpp"
#include <algorithm>

namespace cbdos {
namespace notifications {

NotificationCenter& NotificationCenter::getInstance() {
    static NotificationCenter instance;
    return instance;
}

std::string NotificationCenter::push(const NotificationItem& item, const PushOptions& opts) {
    NotificationItem entry = item;
    if (entry.timestampMs == 0) {
        entry.timestampMs = cbdos::system::getTimeMs();
    }
    entry.unread = true;

    std::string assignedId;
    {
        std::lock_guard<std::mutex> lock(m_mutex);

        if (entry.id.empty()) {
            entry.id = "notif_" + std::to_string(++m_seq);
        }
        assignedId = entry.id;

        auto it = std::find_if(m_items.begin(), m_items.end(),
                               [&assignedId](const NotificationItem& existing) {
                                   return existing.id == assignedId;
                               });
        if (it != m_items.end()) {
            // Actualización in-place moviendo al frente sin spamear la cola
            m_items.erase(it);
        } else if (m_items.size() >= MAX_NOTIFICATIONS) {
            // Expulsar la más antigua de menor prioridad (recorrido inverso)
            size_t victimIdx = m_items.size() - 1;
            Priority minPrio = m_items[victimIdx].priority;
            for (size_t i = m_items.size(); i-- > 0;) {
                if (m_items[i].priority < minPrio) {
                    minPrio = m_items[i].priority;
                    victimIdx = i;
                }
            }
            m_items.erase(m_items.begin() + static_cast<std::ptrdiff_t>(victimIdx));
        }

        m_items.insert(m_items.begin(), std::move(entry));

        if (opts.showToast) {
            const NotificationItem& front = m_items.front();
            std::string toastText = front.title;
            if (!front.body.empty()) {
                if (!toastText.empty()) {
                    toastText += ": ";
                }
                toastText += front.body;
            }
            constexpr size_t MAX_TOAST_LEN = 120;
            if (toastText.size() > MAX_TOAST_LEN) {
                toastText.resize(MAX_TOAST_LEN - 3);
                toastText += "...";
            }
            if (!toastText.empty()) {
                if (m_pendingToasts.size() >= MAX_PENDING_TOASTS) {
                    m_pendingToasts.erase(m_pendingToasts.begin());
                }
                m_pendingToasts.emplace_back(std::move(toastText), opts.toastDurationMs);
            }
        }
    }

    m_dirty.store(true, std::memory_order_release);
    return assignedId;
}

bool NotificationCenter::dismiss(const std::string& id) {
    bool removed = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = std::find_if(m_items.begin(), m_items.end(),
                               [&id](const NotificationItem& item) {
                                   return item.id == id;
                               });
        if (it != m_items.end()) {
            m_items.erase(it);
            removed = true;
        }
    }
    if (removed) {
        m_dirty.store(true, std::memory_order_release);
    }
    return removed;
}

void NotificationCenter::clearAll() {
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_items.empty()) {
            m_items.clear();
            changed = true;
        }
    }
    if (changed) {
        m_dirty.store(true, std::memory_order_release);
    }
}

void NotificationCenter::markAllRead() {
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto& item : m_items) {
            if (item.unread) {
                item.unread = false;
                changed = true;
            }
        }
    }
    if (changed) {
        m_dirty.store(true, std::memory_order_release);
    }
}

size_t NotificationCenter::getCount() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_items.size();
}

size_t NotificationCenter::getUnreadCount() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    size_t unread = 0;
    for (const auto& item : m_items) {
        if (item.unread) {
            ++unread;
        }
    }
    return unread;
}

std::vector<NotificationItem> NotificationCenter::getSnapshot() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_items;
}

bool NotificationCenter::consumeDirty() {
    return m_dirty.exchange(false, std::memory_order_acq_rel);
}

std::vector<std::pair<std::string, uint32_t>> NotificationCenter::consumePendingToasts() {
    std::vector<std::pair<std::string, uint32_t>> out;
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        out.swap(m_pendingToasts);
    }
    return out;
}

} // namespace notifications
} // namespace cbdos
