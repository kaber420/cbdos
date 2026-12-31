#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace cbdos {
namespace notifications {

enum class Priority : uint8_t {
    Low = 0,
    Normal = 1,
    High = 2,
    Critical = 3
};

struct NotificationItem {
    std::string id;
    std::string title;
    std::string body;
    std::string sourceApp;
    Priority priority = Priority::Normal;
    uint32_t timestampMs = 0;
    bool unread = true;
    std::function<void()> onClick = nullptr;
};

struct PushOptions {
    bool showToast = false;
    uint32_t toastDurationMs = 3000;
};

class NotificationCenter {
public:
    static constexpr size_t MAX_NOTIFICATIONS = 20;
    static constexpr size_t MAX_PENDING_TOASTS = 6;

    static NotificationCenter& getInstance();

    // Inserta o actualiza in-place (deduplicado por id). Thread-safe.
    std::string push(const NotificationItem& item, const PushOptions& opts = {});
    bool dismiss(const std::string& id);
    void clearAll();
    void markAllRead();

    size_t getCount() const;
    size_t getUnreadCount() const;
    std::vector<NotificationItem> getSnapshot() const;

    // Drenado reactivo en el hilo LVGL (cero polling)
    bool consumeDirty();
    std::vector<std::pair<std::string, uint32_t>> consumePendingToasts();

private:
    NotificationCenter() = default;
    ~NotificationCenter() = default;
    NotificationCenter(const NotificationCenter&) = delete;
    NotificationCenter& operator=(const NotificationCenter&) = delete;

    mutable std::mutex m_mutex;
    std::vector<NotificationItem> m_items;
    std::vector<std::pair<std::string, uint32_t>> m_pendingToasts;
    uint32_t m_seq = 0;
    std::atomic<bool> m_dirty{false};
};

} // namespace notifications
} // namespace cbdos
