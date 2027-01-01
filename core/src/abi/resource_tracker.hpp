#pragma once
/*
 * ResourceTracker - registra los recursos que una app .cbx adquiere a traves
 * de la ABI para liberarlos al salir o ante un cierre forzado.
 * Vive en el host (Flash). Sin dependencias de plataforma.
 */
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>
#include "cbdos/rtos.hpp"

namespace cbdos {
namespace abi {

class AppContext {
public:
    explicit AppContext(uint32_t appId) : m_appId(appId) {}

    uint32_t id() const { return m_appId; }

    // Memoria
    void trackMem(void* p);
    // Devuelve true si el puntero pertenecia a esta app (y lo olvida).
    bool untrackMem(void* p);
    bool ownsMem(void* p);

    // Tareas y mutex
    void trackTask(rtos::TaskHandle h);
    void untrackTask(rtos::TaskHandle h);
    void trackMutex(rtos::MutexHandle h);
    bool untrackMutex(rtos::MutexHandle h);

    // Libera TODO lo registrado. Idempotente.
    void releaseAll();

    size_t memCount();

private:
    uint32_t m_appId;
    std::mutex m_lock;
    std::vector<void*> m_mem;
    std::vector<rtos::TaskHandle> m_tasks;
    std::vector<rtos::MutexHandle> m_mutexes;
};

// Contexto de la app que esta ejecutando el hilo/tarea actual (nullptr = SO).
AppContext* currentContext();
void setCurrentContext(AppContext* ctx);

} // namespace abi
} // namespace cbdos
