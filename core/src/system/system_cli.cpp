#include "cbdos/system_cli.hpp"
#include "cbdos/shell.hpp"
#include "cbdos/system.hpp"
#include "cbdos/board_identity.hpp"
#include "cbdos/camera.hpp"
#include "cbdos/time.hpp"
#include "cbdos/screen_capture.hpp"
#include "cbdos/permissions.hpp"
#include "cbdos_build_profile.h"
#include "../ui/UIManager.hpp"
#include "LuaEngine.hpp"

#if CBDOS_FEATURE_SDR
#include "cbdos/sdr/sdr_cli.hpp"
#endif

#include <vector>
#include <string>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cctype>

namespace cbdos {
namespace cli {

#if defined(CONFIG_IDF_TARGET_ESP32P4) || defined(__riscv)
static std::string s_activeBoardId = "jc4880p443";
#elif defined(CONFIG_IDF_TARGET_ESP32S3) || defined(ARDUINO_ARCH_ESP32) || defined(ESP32)
static std::string s_activeBoardId = "jc3248w535";
#else
static std::string s_activeBoardId = "jc4880p443";
#endif

void setBoardId(const char* boardId) {
    if (boardId && boardId[0]) {
        s_activeBoardId = boardId;
    }
}

const char* getBoardId() {
    return s_activeBoardId.c_str();
}

struct RegisteredCmd {
    std::string prefix;
    CommandHandler handler;
};

static std::vector<RegisteredCmd> s_commands;
static bool s_initialized = false;

static std::string trimString(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        start++;
    }
    size_t end = s.size();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        end--;
    }
    return s.substr(start, end - start);
}

static uint32_t parseTimeMs(const std::string& token) {
    if (token.empty()) return 1000;
    std::string lowerToken = token;
    std::transform(lowerToken.begin(), lowerToken.end(), lowerToken.begin(), ::tolower);

    if (lowerToken.size() > 2 && lowerToken.substr(lowerToken.size() - 2) == "ms") {
        long val = std::strtol(lowerToken.substr(0, lowerToken.size() - 2).c_str(), nullptr, 10);
        return (val > 0) ? (uint32_t)val : 10;
    }
    if (lowerToken.size() > 1 && lowerToken.back() == 's') {
        float sec = std::strtof(lowerToken.substr(0, lowerToken.size() - 1).c_str(), nullptr);
        return (sec > 0.0f) ? (uint32_t)(sec * 1000.0f) : 10;
    }
    long val = std::strtol(lowerToken.c_str(), nullptr, 10);
    if (val <= 0) return 10;
    // Si no tiene unidad y es menor a 10, interpretar como segundos; de lo contrario milisegundos
    if (val <= 10) return (uint32_t)(val * 1000);
    return (uint32_t)val;
}

ExecutionOptions parseOptions(const std::string& args) {
    ExecutionOptions opts;
    std::vector<std::string> tokens;
    size_t i = 0;
    while (i < args.size()) {
        while (i < args.size() && (args[i] == ' ' || args[i] == '\t')) i++;
        if (i >= args.size()) break;
        size_t start = i;
        while (i < args.size() && args[i] != ' ' && args[i] != '\t') i++;
        tokens.push_back(args.substr(start, i - start));
    }

    for (size_t t = 0; t < tokens.size(); ++t) {
        if (tokens[t] == "-c" && t + 1 < tokens.size()) {
            long c = std::strtol(tokens[++t].c_str(), nullptr, 10);
            if (c > 0) opts.count = (uint32_t)c;
        } else if (tokens[t] == "-i" && t + 1 < tokens.size()) {
            opts.intervalMs = parseTimeMs(tokens[++t]);
        } else if (tokens[t] == "-t" && t + 1 < tokens.size()) {
            opts.timeoutMs = parseTimeMs(tokens[++t]);
        }
    }

    if (opts.intervalMs < 10) {
        opts.intervalMs = 10; // Piso de seguridad para evitar asfixia del planificador
    }
    return opts;
}

static bool sleepWithAbort(uint32_t ms, const AbortCheck& isAborted) {
    const uint32_t step = 10;
    uint32_t elapsed = 0;
    while (elapsed < ms) {
        if (isAborted && isAborted()) {
            return true;
        }
        uint32_t chunk = (ms - elapsed > step) ? step : (ms - elapsed);
        cbdos::system::sleepMs(chunk);
        elapsed += chunk;
    }
    if (isAborted && isAborted()) {
        return true;
    }
    return false;
}

void registerCommand(const std::string& prefix, CommandHandler handler) {
    s_commands.push_back({prefix, handler});
}

// ----------------- Comandos Base de Sistema -----------------

static void cmdStatus(const std::string& args, const CommandContext& ctx) {
    ExecutionOptions opts = parseOptions(args);
    char buf[256];

    for (uint32_t i = 0; i < opts.count; ++i) {
        float cpuTemp = cbdos::system::getCpuTemperature();
        size_t freeHeap = cbdos::system::getFreeHeap();
        size_t totalHeap = cbdos::system::getTotalHeap();
        size_t freePsram = cbdos::system::getFreePsram();
        size_t totalPsram = cbdos::system::getTotalPsram();
        uint32_t upSec = cbdos::system::getTimeMs() / 1000;
        uint32_t upMin = upSec / 60;
        uint32_t upHour = upMin / 60;

        if (opts.count == 1) {
            snprintf(buf, sizeof(buf),
                "[SYS_STATUS]\n"
                "  CPU Temp:    %.1f °C\n"
                "  RAM Libre:   %u KB / %u KB\n"
                "  PSRAM Libre: %.1f MB / %.1f MB\n"
                "  Uptime:      %uh %um %us\n",
                cpuTemp,
                (unsigned)(freeHeap / 1024), (unsigned)(totalHeap / 1024),
                (freePsram / (1024.0f * 1024.0f)), (totalPsram / (1024.0f * 1024.0f)),
                (unsigned)upHour, (unsigned)(upMin % 60), (unsigned)(upSec % 60));
        } else {
            snprintf(buf, sizeof(buf),
                "[SYS_STATUS #%u/%u] Temp: %.1f °C | RAM: %u/%u KB | PSRAM: %.1f/%.1f MB | Up: %us\n",
                (unsigned)(i + 1), (unsigned)opts.count,
                cpuTemp,
                (unsigned)(freeHeap / 1024), (unsigned)(totalHeap / 1024),
                (freePsram / (1024.0f * 1024.0f)), (totalPsram / (1024.0f * 1024.0f)),
                (unsigned)upSec);
        }

        if (ctx.write) ctx.write(buf);

        if (i + 1 < opts.count) {
            if (sleepWithAbort(opts.intervalMs, ctx.isAborted)) {
                if (ctx.write) ctx.write("\n--- [SYS] Muestreo cancelado por el operador ---\n");
                return;
            }
        }
    }
}

static void cmdInfo(const std::string& args, const CommandContext& ctx) {
    (void)args;
    const auto* board = cbdos::board_identity::findBoard(getBoardId());
    const char* boardName = board ? board->boardName : "Desconocida";
    const char* soc = board ? board->soc : "Desconocido";

    char buf[256];
    snprintf(buf, sizeof(buf),
        "[SYS_INFO]\n"
        "  Sistema:  CyBerDeck OS (CBDos) v%s\n"
        "  Placa:    %s (%s)\n"
        "  SoC:      %s\n",
        cbdos::board_identity::version(),
        boardName, getBoardId(),
        soc);

    if (ctx.write) ctx.write(buf);
}

static void cmdTemp(const std::string& args, const CommandContext& ctx) {
    ExecutionOptions opts = parseOptions(args);
    char buf[128];

    float minTemp = 999.0f;
    float maxTemp = -999.0f;

    for (uint32_t i = 0; i < opts.count; ++i) {
        float t = cbdos::system::getCpuTemperature();
        if (t < minTemp) minTemp = t;
        if (t > maxTemp) maxTemp = t;

        if (opts.count == 1) {
            snprintf(buf, sizeof(buf), "[SYS] CPU Temp: %.1f °C\n", t);
        } else {
            snprintf(buf, sizeof(buf), "[SYS] CPU Temp: %.1f °C (iter %u/%u)\n", t, (unsigned)(i + 1), (unsigned)opts.count);
        }

        if (ctx.write) ctx.write(buf);

        if (i + 1 < opts.count) {
            if (sleepWithAbort(opts.intervalMs, ctx.isAborted)) {
                if (ctx.write) ctx.write("\n--- [SYS] Muestreo de temperatura cancelado ---\n");
                return;
            }
        }
    }

    if (opts.count > 1 && ctx.write) {
        snprintf(buf, sizeof(buf), "--- Resumen Térmico (%u muestras a %ums, min: %.1f °C, max: %.1f °C) ---\n",
            (unsigned)opts.count, (unsigned)opts.intervalMs, minTemp, maxTemp);
        ctx.write(buf);
    }
}

static void cmdScreenshot(const std::string& args, const CommandContext& ctx) {
    auto say = [&](const char* m) { if (ctx.write) ctx.write(m); };
    if (args.find("fab on") != std::string::npos) {
        cbdos::capture::setFloatingButtonEnabled(true);
        say("[CAP] Boton flotante activado\n");
    } else if (args.find("fab off") != std::string::npos) {
        cbdos::capture::setFloatingButtonEnabled(false);
        say("[CAP] Boton flotante desactivado\n");
    } else if (args.find("rec start") != std::string::npos || args.find("start") != std::string::npos) {
        if (cbdos::capture::isRecording()) { say("[REC] Grabacion ya en curso\n"); return; }
        // fps/quality opcionales: "rec start 8 70" / "start 8 70"
        uint32_t fps = 6, q = 70;
        const char* pfx = (args.find("rec start") != std::string::npos) ? "rec start" : "start";
        std::sscanf(args.c_str(), (std::string(pfx) + " %u %u").c_str(), (unsigned*)&fps, (unsigned*)&q);
        if (!cbdos::capture::startRecording((uint8_t)fps, (uint8_t)q)) {
            say(cbdos::capture::hasEncoder() ? "[REC] No se pudo iniciar grabacion\n" : "[REC] Sin encoder en esta placa\n");
        } else {
            char buf[96]; std::snprintf(buf, sizeof(buf), "[REC] Grabando pantalla (%ufps q%u) -> SD/captures\n", (unsigned)fps, (unsigned)q); say(buf);
        }
    } else if (args.find("rec stop") != std::string::npos || args == "stop") {
        if (!cbdos::capture::stopRecording()) say("[REC] No hay grabacion activa\n");
        else say("[REC] Deteniendo grabacion... (se guarda por notificacion)\n");
    } else if (args.find("rec status") != std::string::npos || args == "status") {
        if (cbdos::capture::isRecording()) {
            std::string p = cbdos::capture::currentRecordingPath();
            std::string msg = "[REC] Grabando: " + p + "\n"; say(msg.c_str());
        } else {
            say("[REC] Grabacion inactiva\n");
        }
    } else if (!cbdos::capture::requestScreenshot()) {
        say(cbdos::capture::hasEncoder() ? "[CAP] Ocupado (captura/grabacion en curso)\n" : "[CAP] Sin encoder en esta placa\n");
    } else {
        say("[CAP] Captura solicitada (resultado por notificacion)\n");
    }
}

static void cmdMem(const std::string& args, const CommandContext& ctx) {
    ExecutionOptions opts = parseOptions(args);
    char buf[160];

    for (uint32_t i = 0; i < opts.count; ++i) {
        size_t freeHeap = cbdos::system::getFreeHeap();
        size_t totalHeap = cbdos::system::getTotalHeap();
        size_t freePsram = cbdos::system::getFreePsram();
        size_t totalPsram = cbdos::system::getTotalPsram();

        if (opts.count == 1) {
            snprintf(buf, sizeof(buf), "[SYS] RAM: %u KB / %u KB | PSRAM: %.1f MB / %.1f MB\n",
                (unsigned)(freeHeap / 1024), (unsigned)(totalHeap / 1024),
                (freePsram / (1024.0f * 1024.0f)), (totalPsram / (1024.0f * 1024.0f)));
        } else {
            snprintf(buf, sizeof(buf), "[SYS] RAM: %u/%u KB | PSRAM: %.1f/%.1f MB (#%u/%u)\n",
                (unsigned)(freeHeap / 1024), (unsigned)(totalHeap / 1024),
                (freePsram / (1024.0f * 1024.0f)), (totalPsram / (1024.0f * 1024.0f)),
                (unsigned)(i + 1), (unsigned)opts.count);
        }

        if (ctx.write) ctx.write(buf);

        if (i + 1 < opts.count) {
            if (sleepWithAbort(opts.intervalMs, ctx.isAborted)) {
                if (ctx.write) ctx.write("\n--- [SYS] Muestreo de memoria cancelado ---\n");
                return;
            }
        }
    }
}

static void cmdUptime(const std::string& args, const CommandContext& ctx) {
    (void)args;
    uint32_t upSec = cbdos::system::getTimeMs() / 1000;
    uint32_t upMin = upSec / 60;
    uint32_t upHour = upMin / 60;

    char buf[128];
    snprintf(buf, sizeof(buf), "[SYS] Uptime: %uh %um %us (%u s)\n",
        (unsigned)upHour, (unsigned)(upMin % 60), (unsigned)(upSec % 60), (unsigned)upSec);
    if (ctx.write) ctx.write(buf);
}

static void cmdLua(const std::string& args, const CommandContext& ctx) {
    if (args.empty()) {
        if (ctx.write) ctx.write("[LUA] Uso: lua: <código> (ej: lua: return 10 * 5)\n");
        return;
    }
    std::string outRes;
    bool ok = ::LuaEngine::getInstance().executeString(args, &outRes);
    if (ok) {
        if (!outRes.empty() && ctx.write) {
            ctx.write("[LUA_OUT] " + outRes + "\n");
        }
    } else {
        if (ctx.write) {
            ctx.write("[LUA_ERR] " + ::LuaEngine::getInstance().getLastError() + "\n");
        }
    }
}

static const char* headerPolicyName(cbdos::ui::HeaderLayoutPolicy p) {
    switch (p) {
        case cbdos::ui::HeaderLayoutPolicy::TopBar: return "top";
        case cbdos::ui::HeaderLayoutPolicy::SideBarDocked: return "docked";
        case cbdos::ui::HeaderLayoutPolicy::SideBarOverlay: return "overlay";
        case cbdos::ui::HeaderLayoutPolicy::Auto:
        default: return "auto";
    }
}

static const char* headerResolvedName(cbdos::ui::HeaderLayoutResolved r) {
    switch (r) {
        case cbdos::ui::HeaderLayoutResolved::SideBarDocked: return "docked";
        case cbdos::ui::HeaderLayoutResolved::SideBarOverlay: return "overlay";
        case cbdos::ui::HeaderLayoutResolved::TopBar:
        default: return "top";
    }
}

static void cmdLayout(const std::string& args, const CommandContext& ctx) {
    std::string mode = trimString(args);
    for (auto& ch : mode) ch = (char)tolower((unsigned char)ch);

    auto& ui = cbdos::ui::UIManager::getInstance();
    if (mode.empty() || mode == "status") {
        if (ctx.write) {
            ctx.write(std::string("[UI] policy=") + headerPolicyName(ui.getHeaderLayoutPolicy()) +
                      " resolved=" + headerResolvedName(ui.getResolvedHeaderLayout()) + "\n");
        }
        return;
    }

    cbdos::ui::HeaderLayoutPolicy next;
    if (mode == "auto" || mode == "0") {
        next = cbdos::ui::HeaderLayoutPolicy::Auto;
    } else if (mode == "top" || mode == "topbar" || mode == "1") {
        next = cbdos::ui::HeaderLayoutPolicy::TopBar;
    } else if (mode == "docked" || mode == "sidebar" || mode == "2") {
        next = cbdos::ui::HeaderLayoutPolicy::SideBarDocked;
    } else if (mode == "overlay" || mode == "hide" || mode == "3") {
        next = cbdos::ui::HeaderLayoutPolicy::SideBarOverlay;
    } else {
        if (ctx.write) ctx.write("[UI] Uso: layout [auto|top|docked|overlay]\n");
        return;
    }

    ui.requestHeaderLayoutPolicy(next);
    if (ctx.write) {
        ctx.write(std::string("[UI] Layout solicitado: ") + headerPolicyName(next) + " (persistido en NVS)\n");
    }
}

static const char* camPolicyName(cbdos::permissions::GlobalPolicy policy) {
    switch (policy) {
        case cbdos::permissions::GlobalPolicy::AskEveryTime: return "AskEveryTime";
        case cbdos::permissions::GlobalPolicy::PerApp:       return "PerApp";
        case cbdos::permissions::GlobalPolicy::Blocked:      return "Blocked";
        default:                                             return "Unknown";
    }
}

static const char* knownI2cLabel(uint8_t addr) {
    switch (addr) {
        case 0x14: return "GT911 Touch (alt)";
        case 0x18: return "ES8311 Audio Codec";
        case 0x30: return "SC2336 Camera";
        case 0x36: return "OV02C10 / OV5647 / SC202CS Camera";
        case 0x5D: return "GT911 Touch";
        default:   return "";
    }
}

static void cmdCamI2c(const std::string& args, const CommandContext& ctx) {
    (void)args;
    if (!ctx.write) return;
    auto& broker = cbdos::camera::CameraBroker::getInstance();
    if (!broker.isHardwarePresent()) {
        ctx.write("[CAM] Hardware de camara no declarado en esta placa.\n");
        return;
    }

    auto addrs = broker.scanI2cBus();
    if (addrs.empty()) {
        ctx.write("[CAM] Bus I2C vacio o no inicializado (0 dispositivos).\n");
        return;
    }

    char buf[128];
    std::snprintf(buf, sizeof(buf), "[CAM] Dispositivos I2C detectados (%u):\n",
                  static_cast<unsigned>(addrs.size()));
    ctx.write(buf);
    for (uint8_t addr : addrs) {
        const char* label = knownI2cLabel(addr);
        if (label[0] != '\0') {
            std::snprintf(buf, sizeof(buf), "  - 0x%02X  (%s)\n", addr, label);
        } else {
            std::snprintf(buf, sizeof(buf), "  - 0x%02X\n", addr);
        }
        ctx.write(buf);
    }
}

static void cmdCamProbe(const std::string& args, const CommandContext& ctx) {
    (void)args;
    if (!ctx.write) return;
    auto& broker = cbdos::camera::CameraBroker::getInstance();
    if (!broker.isHardwarePresent()) {
        ctx.write("[CAM] Hardware de camara no declarado en esta placa.\n");
        return;
    }

    cbdos::camera::CameraSensorInfo info;
    if (!broker.probeSensor(info)) {
        ctx.write("[CAM] Ningun sensor MIPI-CSI conocido respondio en I2C.\n");
        return;
    }

    char buf[160];
    std::snprintf(buf, sizeof(buf),
                  "[CAM] Sensor detectado: %s | SCCB=0x%02X | CHIP_ID=0x%04X\n",
                  info.name.c_str(), info.sccbAddr, info.chipId);
    ctx.write(buf);
}

static void cmdCamStatus(const std::string& args, const CommandContext& ctx) {
    (void)args;
    if (!ctx.write) return;
    auto st = cbdos::camera::CameraBroker::getInstance().getStatus();
    auto policy = cbdos::permissions::PermissionManager::getInstance().getGlobalPolicy(
        cbdos::permissions::Capability::Camera);

    char buf[256];
    std::snprintf(buf, sizeof(buf),
                  "[CAM] hwDeclared=%s | sensorDetected=%s | policy=%s | sessionActive=%s | frames=%u\n",
                  st.hardwareDeclared ? "true" : "false",
                  st.sensorDetected ? "true" : "false",
                  camPolicyName(policy),
                  st.sessionActive ? "true" : "false",
                  static_cast<unsigned>(st.framesCaptured));
    ctx.write(buf);

    if (st.sensorDetected) {
        std::snprintf(buf, sizeof(buf),
                      "[CAM] Sensor: %s | SCCB=0x%02X | CHIP_ID=0x%04X | %ux%u @%ufps\n",
                      st.sensor.name.c_str(), st.sensor.sccbAddr, st.sensor.chipId,
                      st.sensor.nativeWidth, st.sensor.nativeHeight, st.sensor.fps);
        ctx.write(buf);
    }
    if (st.sessionActive) {
        std::snprintf(buf, sizeof(buf),
                      "[CAM] Sesion activa: app='%s' (%s)\n",
                      st.activeAppName.c_str(), st.activeAppId.c_str());
        ctx.write(buf);
    }
}

static void cmdCamTest(const std::string& args, const CommandContext& ctx) {
    (void)args;
    if (!ctx.write) return;
    auto& broker = cbdos::camera::CameraBroker::getInstance();
    if (!broker.isHardwarePresent()) {
        ctx.write("[CAM] Hardware de camara no declarado en esta placa.\n");
        return;
    }

    auto& pm = cbdos::permissions::PermissionManager::getInstance();
    auto policy = pm.getGlobalPolicy(cbdos::permissions::Capability::Camera);
    if (policy == cbdos::permissions::GlobalPolicy::Blocked) {
        ctx.write("[CAM] Bloqueado por politica global (Kill-Switch activo).\n");
        return;
    }
    if (policy == cbdos::permissions::GlobalPolicy::AskEveryTime) {
        ctx.write("[CAM] Solicitando acceso al broker (apruebe en pantalla si aparece modal)...\n");
    }

    cbdos::camera::CameraRequest req;
    req.appId = "cli_cam_test";
    req.appName = "CLI Camera Test";
    req.origin = cbdos::permissions::CallerOrigin::SystemNative;
    req.purpose = "Prueba de captura CLI";
    req.accessMode = cbdos::camera::AccessMode::StillPhoto;
    req.timeoutMs = 10000;

    auto writeFn = ctx.write;
    broker.requestSession(req, [writeFn](cbdos::permissions::GrantResult result,
                                         std::unique_ptr<cbdos::camera::CameraSessionLease> lease) {
        if (!writeFn) return;
        if (result == cbdos::permissions::GrantResult::BlockedByPolicy) {
            writeFn("[CAM] Acceso bloqueado por politica global.\n");
            return;
        }
        if (result == cbdos::permissions::GrantResult::Busy) {
            writeFn("[CAM] Camara ocupada por otra sesion.\n");
            return;
        }
        if (result != cbdos::permissions::GrantResult::Allowed || !lease || !lease->isValid()) {
            writeFn("[CAM] Acceso denegado o no se pudo abrir stream CSI.\n");
            return;
        }

        uint32_t t0 = cbdos::system::getTimeMs();
        cbdos::camera::CameraFrame frame;
        bool ok = lease->captureFrame(frame, 3000);
        uint32_t elapsedMs = cbdos::system::getTimeMs() - t0;

        if (!ok || !frame.data || frame.size == 0) {
            writeFn("[CAM] No se recibio frame real (timeout o stream vacio).\n");
            lease->release();
            return;
        }

        char buf[256];
        std::snprintf(buf, sizeof(buf),
                      "[CAM] Frame real capturado: %ux%u fmt=%s bytes=%u latencia=%ums\n",
                      frame.width, frame.height,
                      cbdos::camera::pixelFormatName(frame.format),
                      static_cast<unsigned>(frame.size),
                      static_cast<unsigned>(elapsedMs));
        writeFn(buf);

        size_t previewLen = frame.size < 8 ? frame.size : 8;
        std::string hexLine = "[CAM] Primeros bytes:";
        for (size_t i = 0; i < previewLen; ++i) {
            char b[8];
            std::snprintf(b, sizeof(b), " %02X", frame.data[i]);
            hexLine += b;
        }
        hexLine += "\n";
        writeFn(hexLine);

        lease->releaseFrame(frame);
        lease->release();
        writeFn("[CAM] Sesion cerrada y buffers liberados.\n");
    });
}

static const char* timeSourceName(cbdos::time::TimeSource src) {
    switch (src) {
        case cbdos::time::TimeSource::Local: return "Local";
        case cbdos::time::TimeSource::SNTP:  return "SNTP";
        case cbdos::time::TimeSource::RTC:   return "RTC";
        case cbdos::time::TimeSource::Tower: return "Tower";
        default:                             return "None";
    }
}

static void cmdRtc(const std::string& args, const CommandContext& ctx) {
    if (!ctx.write) return;
    std::string sub = trimString(args);
    char buf[160];

    bool present = cbdos::time::hasRtc();

    if (sub.empty() || sub == "status") {
        time_t sysEpoch = cbdos::time::getEpoch();
        char dateBuf[32];
        char timeBuf[16];
        cbdos::time::getFormattedDate(dateBuf, sizeof(dateBuf), "%Y-%m-%d");
        cbdos::time::getFormattedTime(timeBuf, sizeof(timeBuf), "%H:%M:%S");

        snprintf(buf, sizeof(buf),
                 "[RTC] Hardware: %s\n"
                 "[RTC] Sistema:  %s %s (epoch=%lld, fuente=%s)\n",
                 present ? "DETECTADO" : "NO DISPONIBLE",
                 dateBuf, timeBuf, (long long)sysEpoch,
                 timeSourceName(cbdos::time::getSource()));
        ctx.write(buf);

        if (present) {
            time_t rtcEpoch = 0;
            if (cbdos::time::readRtcEpoch(rtcEpoch)) {
                struct tm t = {};
                gmtime_r(&rtcEpoch, &t);
                snprintf(buf, sizeof(buf),
                         "[RTC] Chip UTC: %04d-%02d-%02d %02d:%02d:%02d (epoch=%lld)\n",
                         t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                         t.tm_hour, t.tm_min, t.tm_sec, (long long)rtcEpoch);
            } else {
                snprintf(buf, sizeof(buf),
                         "[RTC] Chip UTC: SIN HORA VALIDA (VLF activo o error I2C)\n");
            }
            ctx.write(buf);
        }
        return;
    }

    if (sub == "sync") {
        if (!present) {
            ctx.write("[RTC] Error: no hay RTC hardware disponible.\n");
            return;
        }
        if (cbdos::time::syncFromRtc()) {
            char dateBuf[32];
            char timeBuf[16];
            cbdos::time::getFormattedDate(dateBuf, sizeof(dateBuf), "%Y-%m-%d");
            cbdos::time::getFormattedTime(timeBuf, sizeof(timeBuf), "%H:%M:%S");
            snprintf(buf, sizeof(buf), "[RTC] Sistema sincronizado desde RTC: %s %s\n", dateBuf, timeBuf);
        } else {
            snprintf(buf, sizeof(buf), "[RTC] No se pudo sincronizar desde RTC (VLF activo o error I2C).\n");
        }
        ctx.write(buf);
        return;
    }

    if (sub.rfind("set ", 0) == 0) {
        const char* valStr = sub.c_str() + 4;
        char* endPtr = nullptr;
        long long ep = std::strtoll(valStr, &endPtr, 10);
        if (endPtr == valStr || ep < 1704067200LL) {
            ctx.write("[RTC] Uso: rtc set <epoch_utc> (ej. >= 1704067200 para 2024-01-01)\n");
            return;
        }
        cbdos::time::setEpoch(static_cast<time_t>(ep), cbdos::time::TimeSource::Local);
        time_t verify = 0;
        bool rtcOk = present && cbdos::time::readRtcEpoch(verify);
        snprintf(buf, sizeof(buf),
                 "[RTC] Epoch del sistema ajustado a %lld. RTC: %s\n",
                 ep,
                 !present ? "NO DISPONIBLE" : (rtcOk ? "ACTUALIZADO" : "ERROR/VLF"));
        ctx.write(buf);
        return;
    }

    ctx.write("[RTC] Uso: rtc [status|sync|set <epoch>]\n");
}

static const char* legacyHelpText() {
    return
        "=== Comandos del Sistema CyBerDeck OS ===\n"
        "  status [-c N] [-i T]   Métricas globales (CPU Temp, RAM, PSRAM, Uptime)\n"
        "  info                   Identidad del firmware y hardware\n"
        "  temp [-c N] [-i T]     Temperatura del SoC (ej: temp -c 10 -i 50ms)\n"
        "  mem [-c N] [-i T]      Métricas de memoria Heap y PSRAM libre\n"
        "  screenshot [fab on|off]  Foto JPEG a /sdcard/captures (o boton flotante)\n"
        "  screenrec start [fps] [q]  Grabar pantalla AVI/MJPEG a SD (demo)\n"
        "  screenrec stop|status      Detener/estado de grabacion\n"
        "  uptime                 Tiempo de actividad del sistema\n"
        "  layout [auto|top|docked|overlay]  Cambiar barra del sistema en caliente\n"
        "  cam [i2c|probe|status|test]       Diagnostico y prueba real de camara\n"
        "  rtc [status|sync|set <epoch>]     Estado, lectura y ajuste del reloj RTC\n"
        "  lua <código>           Ejecutar script o expresión Lua (ej: lua return 21 * 2)\n"
        "Flags opcionales:\n"
        "  -c <N>       Cantidad de iteraciones (default: 1)\n"
        "  -i <T>       Intervalo entre muestras (ms o s, ej: 50ms, 1s, mín 10ms)\n"
        "  -t <T>       Timeout máximo de respuesta para pruebas de radio/red\n";
}

static bool dispatchLegacyOnly(const std::string& line, const CommandContext& ctx) {
    std::string trimmed = trimString(line);
    if (trimmed.empty()) return false;

    for (const auto& reg : s_commands) {
        bool match = false;
        std::string args;
        if (trimmed == reg.prefix) {
            match = true;
            args = "";
        } else if (trimmed.rfind(reg.prefix + " ", 0) == 0) {
            match = true;
            args = trimString(trimmed.substr(reg.prefix.size() + 1));
        } else if (trimmed.rfind(reg.prefix + ":", 0) == 0) {
            match = true;
            args = trimString(trimmed.substr(reg.prefix.size() + 1));
        }

        if (match) {
            reg.handler(args, ctx);
            return true;
        }
    }
    return false;
}

static void cmdHelp(const std::string& args, const CommandContext& ctx) {
    (void)args;
    if (ctx.write) ctx.write(legacyHelpText());
}

void init() {
    if (s_initialized) return;
    s_initialized = true;

    // Registrar alias cortos y jerárquicos
    registerCommand("sys: status", cmdStatus);
    registerCommand("status", cmdStatus);
    registerCommand("sys: info", cmdInfo);
    registerCommand("info", cmdInfo);
    registerCommand("sys: temp", cmdTemp);
    registerCommand("temp", cmdTemp);
    registerCommand("screenshot", cmdScreenshot);
    registerCommand("sys: mem", cmdMem);
    registerCommand("mem", cmdMem);
    registerCommand("sys: uptime", cmdUptime);
    registerCommand("uptime", cmdUptime);
    registerCommand("sys: help", cmdHelp);
    registerCommand("lua", cmdLua);
    registerCommand("ui: layout", cmdLayout);
    registerCommand("layout", cmdLayout);
    registerCommand("cam i2c", cmdCamI2c);
    registerCommand("cam: i2c", cmdCamI2c);
    registerCommand("cam probe", cmdCamProbe);
    registerCommand("cam: probe", cmdCamProbe);
    registerCommand("cam status", cmdCamStatus);
    registerCommand("cam: status", cmdCamStatus);
    registerCommand("cam test", cmdCamTest);
    registerCommand("cam: test", cmdCamTest);
    registerCommand("rtc", cmdRtc);
    registerCommand("sys: rtc", cmdRtc);

#if CBDOS_FEATURE_SDR
    cbdos::sdr::registerSdrCliCommands();
#endif

    // Integrar motor de Shell agnóstico manteniendo compatibilidad total con cbdos::cli
    auto& shell = cbdos::shell::ShellEngine::getInstance();
    shell.init();
    shell.setLegacyCliFallback([](const std::string& line,
                                  const cbdos::shell::OutputWriter& out,
                                  const cbdos::shell::AbortCheck& abort) -> bool {
        CommandContext legacyCtx;
        legacyCtx.write = out;
        legacyCtx.isAborted = abort;
        return dispatchLegacyOnly(line, legacyCtx);
    });
    shell.setLegacyHelpProvider([]() -> std::string {
        return legacyHelpText();
    });
}

void dispatch(const std::string& line, const CommandContext& ctx) {
    std::string trimmed = trimString(line);
    if (trimmed.empty()) return;

    if (!s_initialized) {
        init();
    }

    // 1. Prioridad: Consulta de versión para Flasheador Web
    if (cbdos::board_identity::isVersionQuery(trimmed)) {
        const auto* board = cbdos::board_identity::findBoard(getBoardId());
        if (board) {
            std::string banner = cbdos::board_identity::bannerFor(*board) + "\n";
            if (ctx.write) ctx.write(banner);
        } else {
            if (ctx.write) ctx.write("CBDOS:BOARD=unknown SOC=unknown VER=" + std::string(cbdos::board_identity::version()) + "\n");
        }
        return;
    }

    // 2. Prioridad: Reinicio a Bootloader
    if (trimmed == "CBDOS:BOOTLOADER") {
        if (ctx.write) ctx.write("OK: REBOOTING TO BOOTLOADER\n");
        cbdos::system::sleepMs(100);
        cbdos::system::restartToBootloader();
        return;
    }

    // 3. Ejecutar a través de ShellEngine (built-ins, scripts, pipes, redirección + fallback legacy)
    auto& shell = cbdos::shell::ShellEngine::getInstance();
    cbdos::shell::ShellContext shellCtx;
    shellCtx.writeOut = ctx.write;
    shellCtx.writeErr = ctx.write;
    shellCtx.isAborted = ctx.isAborted;
    shell.executeLine(shell.getDefaultSession(), trimmed, shellCtx);
}

} // namespace cli
} // namespace cbdos
