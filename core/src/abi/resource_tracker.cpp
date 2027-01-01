#include "resource_tracker.hpp"
#include "cbdos/memory.hpp"
#include <algorithm>

namespace cbdos {
namespace abi {

static thread_local AppContext* t_ctx = nullptr;

AppContext* currentContext() { return t_ctx; }
void setCurrentContext(AppContext* ctx) { t_ctx = ctx; }

void AppContext::trackMem(void* p) {
    if (!p) return;
    std::lock_guard<std::mutex> g(m_lock);
    m_mem.push_back(p);
}

bool AppContext::untrackMem(void* p) {
    std::lock_guard<std::mutex> g(m_lock);
    auto it = std::find(m_mem.begin(), m_mem.end(), p);
    if (it == m_mem.end()) return false;
    m_mem.erase(it);
    return true;
}

bool AppContext::ownsMem(void* p) {
    std::lock_guard<std::mutex> g(m_lock);
    return std::find(m_mem.begin(), m_mem.end(), p) != m_mem.end();
}

void AppContext::trackTask(rtos::TaskHandle h) {
    if (!h) return;
    std::lock_guard<std::mutex> g(m_lock);
    m_tasks.push_back(h);
}

void AppContext::untrackTask(rtos::TaskHandle h) {
    std::lock_guard<std::mutex> g(m_lock);
    m_tasks.erase(std::remove(m_tasks.begin(), m_tasks.end(), h), m_tasks.end());
}

void AppContext::trackMutex(rtos::MutexHandle h) {
    if (!h) return;
    std::lock_guard<std::mutex> g(m_lock);
    m_mutexes.push_back(h);
}

bool AppContext::untrackMutex(rtos::MutexHandle h) {
    std::lock_guard<std::mutex> g(m_lock);
    auto it = std::find(m_mutexes.begin(), m_mutexes.end(), h);
    if (it == m_mutexes.end()) return false;
    m_mutexes.erase(it);
    return true;
}

size_t AppContext::memCount() {
    std::lock_guard<std::mutex> g(m_lock);
    return m_mem.size();
}

void AppContext::releaseAll() {
    // Copiar bajo lock y liberar fuera para no mantener el lock en llamadas al RTOS.
    std::vector<void*> mem;
    std::vector<rtos::TaskHandle> tasks;
    std::vector<rtos::MutexHandle> mutexes;
    {
        std::lock_guard<std::mutex> g(m_lock);
        mem.swap(m_mem);
        tasks.swap(m_tasks);
        mutexes.swap(m_mutexes);
    }
    for (auto t : tasks) rtos::deleteTask(t);
    for (auto m : mutexes) rtos::deleteMutex(m);
    for (auto p : mem) mem::free_mem(p);
}

} // namespace abi
} // namespace cbdos
