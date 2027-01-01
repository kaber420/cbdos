/*
 * Proveedores de la ABI: implementan las tablas C de cbdos_abi.h
 * delegando 1 a 1 en cbdos::* y registrando recursos en el AppContext.
 */
#include "abi_providers.hpp"
#include "resource_tracker.hpp"
#include "cbdos/system.hpp"
#include "cbdos/memory.hpp"
#include "cbdos/log.hpp"
#include "cbdos/rtos.hpp"

namespace cbdos {
namespace abi {

#define CBD_HDR(ID, VER, T) { ID, VER, (uint16_t)sizeof(T) }

// Version del SO empaquetada 0x00MMmmpp. TODO: enlazar con la version real del build.
static uint32_t osVersion() { return 0x00000100u; }

// ---------------------------------------------------------------- SYS
static const cbd_sys_t g_sys = {
    CBD_HDR(CBD_SYS, CBD_SYS_VERSION, cbd_sys_t),
    [] { return system::getTimeMs(); },
    [] { return system::getTimeUs(); },
    [](uint32_t ms) { system::sleepMs(ms); },
    [] { system::yieldTask(); },
    [] { return system::getFreeHeap(); },
    [] { return system::getFreePsram(); },
    osVersion,
};

// ---------------------------------------------------------------- MEM
static void* track(void* p) {
    if (p) if (auto* c = currentContext()) c->trackMem(p);
    return p;
}

static void* memRealloc(void* old, void* (*fn)(void*, size_t), size_t size) {
    auto* c = currentContext();
    // Solo se puede redimensionar un bloque propio de la app.
    if (old && c && !c->ownsMem(old)) return nullptr;
    void* p = fn(old, size);
    if (p && c) {
        if (old && p != old) c->untrackMem(old);
        if (!old || p != old) c->trackMem(p);
    }
    return p;
}

static const cbd_mem_t g_mem = {
    CBD_HDR(CBD_MEM, CBD_MEM_VERSION, cbd_mem_t),
    [](size_t n) { return track(mem::alloc_psram(n)); },
    [](void* p, size_t n) { return memRealloc(p, mem::realloc_psram, n); },
    [](size_t n) { return track(mem::alloc_dma(n)); },
    [](size_t n) { return track(mem::alloc_internal(n)); },
    [](void* p, size_t n) { return memRealloc(p, mem::realloc_internal, n); },
    [](void* p) {
        if (!p) return;
        auto* c = currentContext();
        // Una app solo libera lo que ella misma reservo.
        if (c && !c->untrackMem(p)) return;
        mem::free_mem(p);
    },
};

// ---------------------------------------------------------------- LOG
static const cbd_log_t g_log = {
    CBD_HDR(CBD_LOG, CBD_LOG_VERSION, cbd_log_t),
    [](cbd_log_level_t lvl, const char* tag, const char* msg) {
        log::LogLevel l = log::LogLevel::Info;
        switch (lvl) {
            case CBD_LOG_LEVEL_ERROR:   l = log::LogLevel::Error;   break;
            case CBD_LOG_LEVEL_WARN:    l = log::LogLevel::Warn;    break;
            case CBD_LOG_LEVEL_INFO:    l = log::LogLevel::Info;    break;
            case CBD_LOG_LEVEL_DEBUG:   l = log::LogLevel::Debug;   break;
            case CBD_LOG_LEVEL_VERBOSE: l = log::LogLevel::Verbose; break;
        }
        // "%s" fijo: el mensaje de la app nunca se usa como formato.
        log::write(l, tag ? tag : "app", "%s", msg ? msg : "");
    },
};

// --------------------------------------------------------------- RTOS
namespace {
struct TaskStart {
    AppContext* ctx;
    cbd_task_fn_t fn;
    void* param;
};

void taskTrampoline(void* arg) {
    TaskStart s = *static_cast<TaskStart*>(arg);
    mem::free_mem(arg);
    setCurrentContext(s.ctx);      // las tareas hijas heredan el contexto de la app
    s.fn(s.param);
    // El handle de una tarea terminada queda en el tracker hasta releaseAll():
    // TODO: desregistrar al terminar (requiere obtener el handle propio en el HAL RTOS).
    rtos::deleteTask(nullptr);
}
} // namespace

static const cbd_rtos_t g_rtos = {
    CBD_HDR(CBD_RTOS, CBD_RTOS_VERSION, cbd_rtos_t),
    [](cbd_task_fn_t fn, const char* name, uint32_t stack, void* param,
       uint32_t prio, int core) -> cbd_task_handle_t {
        if (!fn) return nullptr;
        auto* c = currentContext();
        auto* s = static_cast<TaskStart*>(mem::alloc_internal(sizeof(TaskStart)));
        if (!s) return nullptr;
        *s = TaskStart{c, fn, param};
        rtos::TaskHandle h = rtos::createTask(taskTrampoline, name, stack, s, prio, core);
        if (!h) { mem::free_mem(s); return nullptr; }
        if (c) c->trackTask(h);
        return h;
    },
    [](cbd_task_handle_t h) {
        if (auto* c = currentContext()) c->untrackTask(h);
        rtos::deleteTask(h);
    },
    [](uint32_t ms) { rtos::sleepMs(ms); },
    []() -> cbd_mutex_handle_t {
        rtos::MutexHandle m = rtos::createMutex();
        if (m) if (auto* c = currentContext()) c->trackMutex(m);
        return m;
    },
    [](cbd_mutex_handle_t h, uint32_t t) { return rtos::lockMutex(h, t); },
    [](cbd_mutex_handle_t h) { rtos::unlockMutex(h); },
    [](cbd_mutex_handle_t h) {
        if (auto* c = currentContext()) { if (!c->untrackMutex(h)) return; }
        rtos::deleteMutex(h);
    },
};

const cbd_iface_hdr_t* findProvider(uint32_t id) {
    switch (id) {
        case CBD_SYS:  return &g_sys.hdr;
        case CBD_MEM:  return &g_mem.hdr;
        case CBD_LOG:  return &g_log.hdr;
        case CBD_RTOS: return &g_rtos.hdr;
        default:       return nullptr; // resto de interfaces: fases siguientes
    }
}

} // namespace abi
} // namespace cbdos
