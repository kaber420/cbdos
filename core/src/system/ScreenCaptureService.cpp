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
#include "esp_timer.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

namespace cbdos {
namespace capture {

static const char* TAG = "ScreenCapture";
static const char* CAPTURE_DIR = "/sdcard/captures";
static const char* KEY_SEQ = "cap_seq";
static const char* KEY_FAB = "cap_fab";

static IScreenEncoder* s_encoder = nullptr;
static std::atomic<bool> s_busy{false};
static bool s_fabEnabled = false;

static std::atomic<bool> s_recording{false};
static std::atomic<bool> s_stopRequested{false};
static std::atomic<bool> s_stateDirty{false};
static std::string s_recordPath;
static uint8_t s_recordFps = 6;
static uint8_t s_recordQuality = 70;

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

static std::string buildFileName(const char* prefix, const char* ext) {
    char name[56];
    if (time::isSynced()) {
        time_t now = time::getEpoch();
        struct tm tmv;
        localtime_r(&now, &tmv);
        std::snprintf(name, sizeof(name), "%s_%04d%02d%02d_%02d%02d%02d.%s",
                      prefix,
                      tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday,
                      tmv.tm_hour, tmv.tm_min, tmv.tm_sec, ext);
        return name;
    }
    auto* p = persistence::getBackend();
    uint32_t seq = p ? p->getUInt(KEY_SEQ, 0) : 0;
    std::string path;
    do {
        ++seq;
        std::snprintf(name, sizeof(name), "%s_%04u.%s", prefix, (unsigned)seq, ext);
        path = std::string(CAPTURE_DIR) + "/" + name;
    } while (storage::getBackend() && storage::getBackend()->fileExists(path.c_str()) && seq < 99999);
    if (p) p->setUInt(KEY_SEQ, seq);
    return name;
}

static lv_draw_buf_t* takeScreenSnapshot(lv_obj_t* scr) {
#if defined(LV_USE_SNAPSHOT) && LV_USE_SNAPSHOT
    return scr ? lv_snapshot_take(scr, LV_COLOR_FORMAT_RGB565) : nullptr;
#else
    (void)scr;
    return nullptr;
#endif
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
        snap = takeScreenSnapshot(scr);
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
    std::string path = std::string(CAPTURE_DIR) + "/" + buildFileName("shot", s_encoder->extension());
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

static void writeLe32(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF); p[3] = (uint8_t)((v >> 24) & 0xFF);
}
static void writeLe16(uint8_t* p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)((v >> 8) & 0xFF);
}

static bool writeAviHeader(FILE* f, uint32_t width, uint32_t height, uint32_t fps, uint32_t frames, uint32_t moviBytes) {
    // AVI MJPEG mínimo (1 stream video). Header fijo de 224 bytes.
    // RIFF(12) + hdrl LIST(8+'hdrl'+avihChunk(64)+strlLIST(8+'strl'+strh(64)+strf(48))=200) + movi LIST(12) => 224
    const uint32_t hdrlSize = 4 + (8 + 56) + (8 + 4 + (8 + 56) + (8 + 40)); // 192
    const uint32_t moviPayload = 4 + moviBytes;
    const uint32_t riffSize = 4 + (8 + hdrlSize) + (8 + moviPayload);
    const uint32_t maxBytesPerSec = width * height * 2 * fps;
    uint8_t h[256];
    memset(h, 0, sizeof(h));
    uint8_t* p = h;
    memcpy(p, "RIFF", 4); p += 4; writeLe32(p, riffSize); p += 4; memcpy(p, "AVI ", 4); p += 4;
    memcpy(p, "LIST", 4); p += 4; writeLe32(p, hdrlSize); p += 4; memcpy(p, "hdrl", 4); p += 4;
    memcpy(p, "avih", 4); p += 4; writeLe32(p, 56); p += 4;
    writeLe32(p, fps ? (1000000u / fps) : 166667u); p += 4;
    writeLe32(p, maxBytesPerSec); p += 4;
    writeLe32(p, 0); p += 4;
    writeLe32(p, 0x10); p += 4;
    writeLe32(p, frames); p += 4;
    writeLe32(p, 0); p += 4;
    writeLe32(p, 1); p += 4;
    writeLe32(p, 512 * 1024); p += 4;
    writeLe32(p, width); p += 4; writeLe32(p, height); p += 4;
    p += 16;
    memcpy(p, "LIST", 4); p += 4; writeLe32(p, 4 + (8 + 56) + (8 + 40)); p += 4; memcpy(p, "strl", 4); p += 4;
    memcpy(p, "strh", 4); p += 4; writeLe32(p, 56); p += 4;
    memcpy(p, "vids", 4); p += 4; memcpy(p, "MJPG", 4); p += 4;
    p += 4; p += 2; p += 2; p += 4;
    writeLe32(p, 1); p += 4; writeLe32(p, fps); p += 4; p += 4;
    writeLe32(p, frames); p += 4;
    writeLe32(p, 512 * 1024); p += 4;
    writeLe32(p, 0xFFFFFFFFu); p += 4;
    p += 4;
    writeLe16(p, 0); p += 2; writeLe16(p, 0); p += 2; writeLe16(p, (uint16_t)width); p += 2; writeLe16(p, (uint16_t)height); p += 2;
    memcpy(p, "strf", 4); p += 4; writeLe32(p, 40); p += 4;
    writeLe32(p, 40); p += 4;
    writeLe32(p, width); p += 4; writeLe32(p, height); p += 4;
    writeLe16(p, 1); p += 2; writeLe16(p, 24); p += 2;
    memcpy(p, "MJPG", 4); p += 4;
    writeLe32(p, width * height * 3); p += 4;
    p += 16;
    memcpy(p, "LIST", 4); p += 4; writeLe32(p, moviPayload); p += 4; memcpy(p, "movi", 4); p += 4;

    size_t headerLen = (size_t)(p - h);
    if (headerLen > sizeof(h)) return false;
    if (fseek(f, 0, SEEK_SET) != 0) return false;
    return fwrite(h, 1, headerLen, f) == headerLen;
}

static bool patchAviHeader(FILE* f, uint32_t width, uint32_t height, uint32_t fps, uint32_t frames, uint32_t moviBytes) {
    return writeAviHeader(f, width, height, fps, frames, moviBytes);
}

static void recordTask(void*) {
    struct Done {
        ~Done() { s_recording = false; s_busy = false; s_stateDirty = true; cbdos::rtos::deleteTask(nullptr); }
    } done;

    if (!storage::isSdMounted()) {
        notify("Grabacion fallida", "MicroSD no montada", notifications::Priority::High);
        return;
    }
    auto* sb = storage::getBackend();
    if (!sb) {
        notify("Grabacion fallida", "Sin backend de almacenamiento", notifications::Priority::High);
        return;
    }
    sb->makeDir(CAPTURE_DIR);
    s_recordPath = std::string(CAPTURE_DIR) + "/" + buildFileName("rec", "avi");

    FILE* f = fopen(s_recordPath.c_str(), "wb");
    if (!f) {
        notify("Grabacion fallida", "No se pudo crear el archivo", notifications::Priority::High);
        s_recordPath.clear();
        return;
    }

    uint32_t width = 0, height = 0, frames = 0, moviBytes = 0;
    const uint32_t fps = s_recordFps ? s_recordFps : 6;
    const uint32_t frameDelayMs = 1000 / fps;
    std::vector<uint8_t> jpg;
    jpg.reserve(128 * 1024);

    // Placeholder header (se parchea al final con frames/tamaño reales)
    writeAviHeader(f, 1, 1, fps, 0, 0);

    log::write(log::LogLevel::Info, TAG, "Grabacion iniciada: %s", s_recordPath.c_str());
    notify("Grabacion iniciada", s_recordPath, notifications::Priority::Normal);

    while (!s_stopRequested.load()) {
        uint32_t t0 = (uint32_t)(esp_timer_get_time() / 1000ULL); // ms

        lv_draw_buf_t* snap = nullptr;
        if (display::lock(1000)) {
            lv_obj_t* scr = lv_screen_active();
            snap = takeScreenSnapshot(scr);
            display::unlock();
        }
        if (!snap) {
            rtos::sleepMs(frameDelayMs);
            continue;
        }
        if (width == 0) { width = snap->header.w; height = snap->header.h; }

        jpg.clear();
        bool ok = s_encoder->encodeRgb565(static_cast<const uint8_t*>(snap->data),
                                          snap->header.w, snap->header.h,
                                          snap->header.stride, s_recordQuality, jpg);
        lv_draw_buf_destroy(snap);
        if (!ok || jpg.empty()) {
            log::write(log::LogLevel::Warn, TAG, "Frame descartado (encode)");
            rtos::sleepMs(frameDelayMs);
            continue;
        }

        uint8_t chunkHdr[8];
        memcpy(chunkHdr, "00dc", 4);
        writeLe32(chunkHdr + 4, (uint32_t)jpg.size());
        if (fwrite(chunkHdr, 1, 8, f) != 8 || fwrite(jpg.data(), 1, jpg.size(), f) != jpg.size()) {
            notify("Grabacion detenida", "Error escribiendo en SD", notifications::Priority::High);
            break;
        }
        if (jpg.size() & 1) { uint8_t pad = 0; fwrite(&pad, 1, 1, f); moviBytes += 1; }
        moviBytes += 8 + (uint32_t)jpg.size();
        frames++;

        // Flush periódico para no perder todo si se corta energía
        if ((frames % (fps * 2)) == 0) fflush(f);

        uint32_t elapsed = (uint32_t)(esp_timer_get_time() / 1000ULL) - t0;
        if (elapsed < frameDelayMs) rtos::sleepMs(frameDelayMs - elapsed);
    }

    if (frames > 0 && width > 0) {
        patchAviHeader(f, width, height, fps, frames, moviBytes);
    }
    fflush(f);
    fclose(f);

    char body[96];
    std::snprintf(body, sizeof(body), "%s (%u frames)", s_recordPath.c_str(), (unsigned)frames);
    notify(frames ? "Grabacion guardada" : "Grabacion vacia", body, frames ? notifications::Priority::Normal : notifications::Priority::High);
    log::write(log::LogLevel::Info, TAG, "Grabacion finalizada: %s frames=%u", s_recordPath.c_str(), (unsigned)frames);
}

bool isRecording() { return s_recording.load(); }
std::string currentRecordingPath() { return s_recordPath; }
bool consumeStateDirty() { return s_stateDirty.exchange(false); }

bool captureJpegFrame(std::vector<uint8_t>& out, uint8_t quality, uint16_t* outW, uint16_t* outH) {
    if (!s_encoder) return false;
    lv_draw_buf_t* snap = nullptr;
    if (display::lock(300)) {
        lv_obj_t* scr = lv_screen_active();
        snap = takeScreenSnapshot(scr);
        display::unlock();
    }
    if (!snap) return false;
    if (outW) *outW = snap->header.w;
    if (outH) *outH = snap->header.h;
    bool ok = s_encoder->encodeRgb565(static_cast<const uint8_t*>(snap->data),
                                      snap->header.w, snap->header.h,
                                      snap->header.stride, quality, out);
    lv_draw_buf_destroy(snap);
    return ok && !out.empty();
}

bool startRecording(uint8_t fps, uint8_t quality) {
    if (!s_encoder) return false;
    bool expected = false;
    if (!s_busy.compare_exchange_strong(expected, true)) return false;
    s_recordFps = (fps < 1) ? 1 : (fps > 15 ? 15 : fps);
    s_recordQuality = (quality < 30) ? 30 : (quality > 95 ? 95 : quality);
    s_stopRequested = false;
    s_recording = true;
    if (!rtos::createTask(recordTask, "screen_rec", 12288, nullptr, 4, -1)) {
        s_recording = false;
        s_busy = false;
        return false;
    }
    s_stateDirty = true;
    return true;
}

bool stopRecording() {
    if (!s_recording.load()) return false;
    s_stopRequested = true;
    s_stateDirty = true;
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
