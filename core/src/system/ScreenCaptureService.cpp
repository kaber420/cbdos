#include "cbdos/screen_capture.hpp"
#include "cbdos/display.hpp"
#include "cbdos/storage.hpp"
#include "cbdos/time.hpp"
#include "cbdos/notifications.hpp"
#include "cbdos/persistence.hpp"
#include "cbdos/rtos.hpp"
#include "cbdos/log.hpp"
#include "../ui/components/CaptureFab.hpp"
#include "lvgl.h"
#include <atomic>
#include <cstdio>
#include <ctime>
#include <string>

namespace cbdos {
namespace capture {

static const char* TAG = "ScreenCapture";
static const char* CAPTURE_DIR = "/sdcard/captures";
static const char* KEY_SEQ = "cap_seq";
static const char* KEY_FAB = "cap_fab";

static IScreenEncoder* s_encoder = nullptr;
static std::atomic<bool> s_busy{false};
static bool s_fabEnabled = false;

void setEncoder(IScreenEncoder* encoder) { s_encoder = encoder; }
bool hasEncoder() { return s_encoder != nullptr; }
bool isBusy() { return s_busy.load(); }

static void notify(const char* title, const std::string& body, notifications::Priority prio) {
    notifications::NotificationItem item;
    item.id = "screen_capture";
    item.title = title;
    item.body = body;
    item.sourceApp = "Captura";
    item.priority = prio;
    notifications::PushOptions opts;
    opts.showToast = true;
    notifications::NotificationCenter::getInstance().push(item, opts);
}

// Nombre con hora real (NTP) si el sistema está sincronizado; si no, contador persistente.
static std::string buildFileName(const char* ext) {
    char name[48];
    if (time::isSynced()) {
        time_t now = time::getEpoch();
        struct tm tmv;
        localtime_r(&now, &tmv);
        std::snprintf(name, sizeof(name), "shot_%04d%02d%02d_%02d%02d%02d.%s",
                      tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday,
                      tmv.tm_hour, tmv.tm_min, tmv.tm_sec, ext);
        return name;
    }
    auto* p = persistence::getBackend();
    uint32_t seq = p ? p->getUInt(KEY_SEQ, 0) : 0;
    std::string path;
    do {
        ++seq;
        std::snprintf(name, sizeof(name), "shot_%04u.%s", (unsigned)seq, ext);
        path = std::string(CAPTURE_DIR) + "/" + name;
    } while (storage::getBackend() && storage::getBackend()->fileExists(path.c_str()) && seq < 99999);
    if (p) p->setUInt(KEY_SEQ, seq);
    return name;
}

static void captureTask(void*) {
    struct Done { ~Done() { s_busy = false; cbdos::rtos::deleteTask(nullptr); } } done;

    if (!storage::isSdMounted()) {
        notify("Captura fallida", "MicroSD no montada", notifications::Priority::High);
        return;
    }

    // 1. Snapshot bajo el lock de LVGL (solo la pantalla activa; la capa superior
    //    —incluido el botón flotante— no aparece en la captura).
    lv_draw_buf_t* snap = nullptr;
    if (display::lock(1000)) {
        lv_obj_t* scr = lv_screen_active();
        if (scr) snap = lv_snapshot_take(scr, LV_COLOR_FORMAT_RGB565);
        display::unlock();
    }
    if (!snap) {
        notify("Captura fallida", "No se pudo tomar el frame de LVGL", notifications::Priority::High);
        return;
    }

    // 2. Compresión y escritura fuera del hilo de UI.
    std::vector<uint8_t> jpg;
    bool ok = s_encoder->encodeRgb565(static_cast<const uint8_t*>(snap->data),
                                      snap->header.w, snap->header.h,
                                      snap->header.stride, 85, jpg);
    lv_draw_buf_destroy(snap);
    if (!ok || jpg.empty()) {
        notify("Captura fallida", "Error del encoder", notifications::Priority::High);
        return;
    }

    auto* sb = storage::getBackend();
    if (!sb) {
        notify("Captura fallida", "Sin backend de almacenamiento", notifications::Priority::High);
        return;
    }
    sb->makeDir(CAPTURE_DIR);
    std::string path = std::string(CAPTURE_DIR) + "/" + buildFileName(s_encoder->extension());
    if (!sb->writeFile(path.c_str(), std::string(jpg.begin(), jpg.end()))) {
        notify("Captura fallida", "Error al escribir en la SD", notifications::Priority::High);
        return;
    }
    log::write(log::LogLevel::Info, TAG, "Captura guardada: %s (%u bytes)", path.c_str(), (unsigned)jpg.size());
    notify("Captura guardada", path, notifications::Priority::Normal);
}

bool requestScreenshot() {
    if (!s_encoder) return false;
    bool expected = false;
    if (!s_busy.compare_exchange_strong(expected, true)) return false;
    if (!rtos::createTask(captureTask, "screen_cap", 8192, nullptr, 4, -1)) {
        s_busy = false;
        return false;
    }
    return true;
}

void setFloatingButtonEnabled(bool enabled) {
    s_fabEnabled = enabled;
    if (auto* p = persistence::getBackend()) p->setBool(KEY_FAB, enabled);
    if (display::lock(500)) {
        cbdos::ui::CaptureFab::setVisible(enabled);
        display::unlock();
    }
}

void setFloatingButtonEnabledFromUi(bool enabled) {
    s_fabEnabled = enabled;
    if (auto* p = persistence::getBackend()) p->setBool(KEY_FAB, enabled);
    cbdos::ui::CaptureFab::setVisible(enabled);
}

bool isFloatingButtonEnabled() {
    if (auto* p = persistence::getBackend()) s_fabEnabled = p->getBool(KEY_FAB, false);
    return s_fabEnabled;
}

} // namespace capture
} // namespace cbdos
