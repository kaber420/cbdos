#include "SystemInfoView.hpp"
#include "themes/DefaultTheme.h"
#include "cbdos/board_identity.hpp"
#include "cbdos/display.hpp"
#include "cbdos/language.hpp"
#include "cbdos/mesh/mesh_engine.hpp"
#include "cbdos/network.hpp"
#include "cbdos/radio.hpp"
#include "cbdos/storage.hpp"
#include "cbdos/system.hpp"
#include "cbdos/time.hpp"
#include <cstdio>
#include <ctime>
#include <string>

namespace cbdos {
namespace ui {

namespace {

void formatBytes(uint64_t bytes, char* buf, size_t bufSize) {
    if (bytes >= (1024ULL * 1024ULL * 1024ULL)) {
        double gb = static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0);
        snprintf(buf, bufSize, "%.2f GB", gb);
    } else if (bytes >= (1024ULL * 1024ULL)) {
        double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
        snprintf(buf, bufSize, "%.1f MB", mb);
    } else if (bytes >= 1024ULL) {
        snprintf(buf, bufSize, "%u KB", static_cast<unsigned int>(bytes / 1024ULL));
    } else {
        snprintf(buf, bufSize, "%u B", static_cast<unsigned int>(bytes));
    }
}

lv_obj_t* createSectionCard(lv_obj_t* parent, const char* titleText) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_width(card, LV_PCT(100));
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(card, 14);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_all(card, 14, 0);
    lv_obj_set_style_pad_row(card, 8, 0);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* lbl = lv_label_create(card);
    lv_label_set_text(lbl, titleText);
    lv_obj_set_style_text_color(lbl, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_margin_bottom(lbl, 2, 0);
    return card;
}

void addInfoRow(lv_obj_t* parent, const char* key, const char* value, bool ok = true) {
    lv_obj_t* row = lv_obj_create(parent);
    lv_obj_set_width(row, LV_PCT(100));
    lv_obj_set_height(row, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* lblKey = lv_label_create(row);
    lv_label_set_text(lblKey, key);
    lv_obj_set_style_text_color(lblKey, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(lblKey, &lv_font_montserrat_12, 0);

    lv_obj_t* lblVal = lv_label_create(row);
    lv_label_set_text(lblVal, value);
    lv_obj_set_style_text_font(lblVal, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(lblVal, ok ? DefaultTheme::getTextColor() : lv_color_hex(0xEF4444), 0);
}

void addUsageBar(lv_obj_t* parent, const char* title, uint64_t usedBytes, uint64_t totalBytes,
                 bool isPresent, lv_color_t barColor, bool isEn) {
    lv_obj_t* box = lv_obj_create(parent);
    lv_obj_set_width(box, LV_PCT(100));
    lv_obj_set_height(box, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_set_style_pad_all(box, 0, 0);
    lv_obj_set_style_pad_row(box, 4, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_COLUMN);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* topRow = lv_obj_create(box);
    lv_obj_set_width(topRow, LV_PCT(100));
    lv_obj_set_height(topRow, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(topRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(topRow, 0, 0);
    lv_obj_set_style_pad_all(topRow, 0, 0);
    lv_obj_set_flex_flow(topRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(topRow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_remove_flag(topRow, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* lblName = lv_label_create(topRow);
    lv_label_set_text(lblName, title);
    lv_obj_set_style_text_color(lblName, DefaultTheme::getTextColor(), 0);
    lv_obj_set_style_text_font(lblName, &lv_font_montserrat_12, 0);

    lv_obj_t* lblStatus = lv_label_create(topRow);
    lv_obj_set_style_text_font(lblStatus, &lv_font_montserrat_12, 0);

    if (!isPresent) {
        lv_label_set_text(lblStatus, isEn ? "Not detected" : "No detectada");
        lv_obj_set_style_text_color(lblStatus, lv_color_hex(0xEF4444), 0);
        return;
    }

    uint32_t percent = (totalBytes > 0) ? static_cast<uint32_t>((usedBytes * 100ULL) / totalBytes) : 0;
    if (percent > 100) percent = 100;

    char pctBuf[32];
    snprintf(pctBuf, sizeof(pctBuf), isEn ? "%u%% Used" : "%u%% Usado", static_cast<unsigned int>(percent));
    lv_label_set_text(lblStatus, pctBuf);
    lv_obj_set_style_text_color(lblStatus, DefaultTheme::getMutedTextColor(), 0);

    lv_obj_t* bar = lv_bar_create(box);
    lv_obj_set_size(bar, LV_PCT(100), 8);
    lv_bar_set_range(bar, 0, 100);
    lv_bar_set_value(bar, static_cast<int32_t>(percent), LV_ANIM_OFF);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x1E293B), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 4, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, barColor, LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar, 4, LV_PART_INDICATOR);

    char uBuf[20], fBuf[20], tBuf[20];
    uint64_t freeBytes = (totalBytes > usedBytes) ? (totalBytes - usedBytes) : 0;
    formatBytes(usedBytes, uBuf, sizeof(uBuf));
    formatBytes(freeBytes, fBuf, sizeof(fBuf));
    formatBytes(totalBytes, tBuf, sizeof(tBuf));

    char detailBuf[128];
    snprintf(detailBuf, sizeof(detailBuf),
             isEn ? "Used: %s | Free: %s | Total: %s" : "Usado: %s | Libre: %s | Total: %s",
             uBuf, fBuf, tBuf);

    lv_obj_t* lblDetail = lv_label_create(box);
    lv_label_set_text(lblDetail, detailBuf);
    lv_obj_set_style_text_color(lblDetail, DefaultTheme::getMutedTextColor(), 0);
    lv_obj_set_style_text_font(lblDetail, &lv_font_montserrat_12, 0);
}

} // namespace

SystemInfoView::SystemInfoView()
    : BaseView(cbdos::lang::getLanguage() == cbdos::lang::Lang::EN
                   ? "System & Resources"
                   : "Sistema y Recursos") {
}

bool SystemInfoView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_radius(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 10, 0);
    lv_obj_set_style_pad_bottom(m_container, 24, 0);
    lv_obj_set_style_pad_row(m_container, 12, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_flag(m_container, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(m_container, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(m_container, LV_SCROLLBAR_MODE_AUTO);

    rebuildContent();
    return true;
}

void SystemInfoView::onDestroy() {
    BaseView::onDestroy();
}

void SystemInfoView::refreshBtnCb(lv_event_t* e) {
    auto* self = static_cast<SystemInfoView*>(lv_event_get_user_data(e));
    if (self) {
        self->rebuildContent();
    }
}

void SystemInfoView::rebuildContent() {
    if (!m_container || !lv_obj_is_valid(m_container)) return;
    lv_obj_clean(m_container);

    const bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
    const auto caps = cbdos::display::getCapabilities();

    // 1. Hardware y Sistema
    lv_obj_t* hwCard = createSectionCard(m_container, isEn ? "Hardware & System" : "Hardware y Sistema");

    const cbdos::board_identity::BoardInfo* board = nullptr;
#ifdef CBDOS_BOARD_ID
    board = cbdos::board_identity::findBoard(CBDOS_BOARD_ID);
#endif

    if (board) {
        addInfoRow(hwCard, isEn ? "Board:" : "Placa:", board->boardName, true);
        char socBuf[64];
        if (board->rev && board->rev[0]) {
            snprintf(socBuf, sizeof(socBuf), "%s (%s)", board->soc, board->rev);
        } else {
            snprintf(socBuf, sizeof(socBuf), "%s", board->soc);
        }
        addInfoRow(hwCard, isEn ? "Processor:" : "Procesador:", socBuf, true);
    } else if (caps.hasHardware2D) {
        addInfoRow(hwCard, isEn ? "Processor:" : "Procesador:", "ESP32-P4", true);
    } else {
        addInfoRow(hwCard, isEn ? "Processor:" : "Procesador:", "ESP32-S3", true);
    }

    char dispBuf[64];
    snprintf(dispBuf, sizeof(dispBuf), "%ux%u %s @ %u FPS",
             static_cast<unsigned int>(caps.width),
             static_cast<unsigned int>(caps.height),
             caps.hasHardware2D ? "MIPI" : "QSPI",
             static_cast<unsigned int>(caps.targetFps));
    addInfoRow(hwCard, isEn ? "Display:" : "Pantalla:", dispBuf, true);

    addInfoRow(hwCard, "CBDos:", cbdos::board_identity::version(), true);

    uint32_t uptimeSec = cbdos::system::getTimeMs() / 1000;
    uint32_t hours = uptimeSec / 3600;
    uint32_t mins = (uptimeSec % 3600) / 60;
    uint32_t secs = uptimeSec % 60;
    char upBuf[32];
    if (hours > 0) {
        snprintf(upBuf, sizeof(upBuf), "%uh %um %us",
                 static_cast<unsigned int>(hours),
                 static_cast<unsigned int>(mins),
                 static_cast<unsigned int>(secs));
    } else {
        snprintf(upBuf, sizeof(upBuf), "%um %us",
                 static_cast<unsigned int>(mins),
                 static_cast<unsigned int>(secs));
    }
    addInfoRow(hwCard, isEn ? "Uptime:" : "Tiempo activo:", upBuf, true);

    float cpuTemp = cbdos::system::getCpuTemperature();
    if (cpuTemp > 0.0f) {
        char tempBuf[32];
        snprintf(tempBuf, sizeof(tempBuf), "%.1f C", cpuTemp);
        addInfoRow(hwCard, isEn ? "CPU Temp:" : "Temp. CPU:", tempBuf, cpuTemp < 70.0f);
    } else {
        addInfoRow(hwCard, isEn ? "CPU Temp:" : "Temp. CPU:", "N/D", false);
    }

    // 2. Memoria
    lv_obj_t* memCard = createSectionCard(m_container, isEn ? "Memory" : "Memoria");

    size_t freeHeap = cbdos::system::getFreeHeap();
    size_t totalHeap = cbdos::system::getTotalHeap();
    size_t usedHeap = (totalHeap > freeHeap) ? (totalHeap - freeHeap) : 0;
    addUsageBar(memCard, isEn ? "Internal RAM (Heap)" : "RAM Interna (Heap)",
                usedHeap, totalHeap, true, DefaultTheme::getPrimaryAccent(), isEn);

    size_t freePsram = cbdos::system::getFreePsram();
    size_t totalPsram = cbdos::system::getTotalPsram();
    size_t usedPsram = (totalPsram > freePsram) ? (totalPsram - freePsram) : 0;
    if (totalPsram > 0) {
        addUsageBar(memCard, isEn ? "External PSRAM" : "PSRAM Externa",
                    usedPsram, totalPsram, true, DefaultTheme::getSecondaryAccent(), isEn);
    }

    // 3. Almacenamiento
    lv_obj_t* storCard = createSectionCard(m_container, isEn ? "Storage" : "Almacenamiento");

    auto flashStats = cbdos::storage::getFlashStats();
    addUsageBar(storCard, isEn ? "Internal Flash" : "Flash Interna",
                flashStats.usedBytes, flashStats.totalBytes,
                flashStats.isMounted, lv_color_hex(0x00F5D4), isEn);

    auto sdStats = cbdos::storage::getSdCardStats();
    addUsageBar(storCard, isEn ? "MicroSD Card" : "Tarjeta MicroSD",
                sdStats.usedBytes, sdStats.totalBytes,
                sdStats.isMounted, lv_color_hex(0x10B981), isEn);

    // 4. Red y Hora
    lv_obj_t* netCard = createSectionCard(m_container, isEn ? "Network & Time" : "Red y Hora");

    auto radioMode = cbdos::radio::getMode();
    bool isPowered = cbdos::radio::isRadioPowered();

    if (!isPowered || radioMode == cbdos::radio::RadioMode::Off) {
        addInfoRow(netCard, "Radio:", isEn ? "Off (Power Save)" : "Apagada (Ahorro)", false);
    } else if (radioMode == cbdos::radio::RadioMode::WifiSta) {
        bool wifiConn = cbdos::network::isConnected();
        addInfoRow(netCard, "Radio:", "Wi-Fi STA", true);
        addInfoRow(netCard, isEn ? "Status:" : "Estado:",
                   wifiConn ? (isEn ? "Connected" : "Conectado")
                            : (isEn ? "Disconnected" : "Desconectado"),
                   wifiConn);
        std::string ip = cbdos::network::getIpAddress();
        addInfoRow(netCard, "IP:", wifiConn ? ip.c_str() : "--", wifiConn);

        char rssiBuf[16];
        snprintf(rssiBuf, sizeof(rssiBuf), "%d dBm", cbdos::network::getRssi());
        addInfoRow(netCard, isEn ? "Signal:" : "Senal:", wifiConn ? rssiBuf : "--", wifiConn);
    } else {
        auto& mesh = cbdos::mesh::MeshEngine::getInstance();
        const char* modeName = (radioMode == cbdos::radio::RadioMode::EspNowLR) ? "ESP-NOW LR"
                             : (radioMode == cbdos::radio::RadioMode::EspNow)   ? "ESP-NOW"
                                                                                : (isEn ? "Hybrid (Mesh+WiFi)" : "Hibrido (Mesh+WiFi)");
        addInfoRow(netCard, "Radio:", modeName, true);

        char chanBuf[32];
        snprintf(chanBuf, sizeof(chanBuf), isEn ? "Ch %u (%d dBm)" : "Canal %u (%d dBm)",
                 cbdos::radio::getChannel(), cbdos::radio::getTxPower());
        addInfoRow(netCard, isEn ? "Channel / TX:" : "Canal / TX:", chanBuf, true);

        uint8_t mac[6] = {0};
        mesh.getMacAddress(mac);
        char idBuf[48];
        snprintf(idBuf, sizeof(idBuf), "0x%04X | %02X:%02X:%02X:%02X:%02X:%02X",
                 mesh.getLocalShortId(), mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
        addInfoRow(netCard, "ID / MAC:", idBuf, true);

        char pktsBuf[48];
        snprintf(pktsBuf, sizeof(pktsBuf), "TX: %u | RX: %u",
                 static_cast<unsigned int>(mesh.getTxPackets()),
                 static_cast<unsigned int>(mesh.getRxPackets()));
        addInfoRow(netCard, isEn ? "Traffic:" : "Trafico:", pktsBuf, true);
    }

    time_t rawtime = cbdos::time::getEpoch();
    struct tm* timeinfo = localtime(&rawtime);
    char timeBuf[32];
    if (timeinfo && timeinfo->tm_year > (2020 - 1900)) {
        const char* srcLabel = "Local";
        switch (cbdos::time::getSource()) {
            case cbdos::time::TimeSource::SNTP:  srcLabel = "SNTP"; break;
            case cbdos::time::TimeSource::RTC:   srcLabel = "RTC"; break;
            case cbdos::time::TimeSource::Tower: srcLabel = "Tower"; break;
            case cbdos::time::TimeSource::Local: srcLabel = "Local"; break;
            default:                             srcLabel = "Local"; break;
        }
        snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d:%02d (%s)",
                 timeinfo->tm_hour, timeinfo->tm_min, timeinfo->tm_sec, srcLabel);
        addInfoRow(netCard, isEn ? "System Time:" : "Hora sistema:", timeBuf, true);
    } else {
        addInfoRow(netCard, isEn ? "System Time:" : "Hora sistema:",
                   isEn ? "Not synced" : "Sin sincronizar", false);
    }

    // Botón manual de actualización (cero polling)
    lv_obj_t* btnRefresh = lv_button_create(m_container);
    lv_obj_set_size(btnRefresh, LV_PCT(100), 42);
    DefaultTheme::applyButton(btnRefresh, 12);
    lv_obj_set_style_bg_color(btnRefresh, DefaultTheme::getPrimaryAccent(), 0);
    lv_obj_add_event_cb(btnRefresh, refreshBtnCb, LV_EVENT_CLICKED, this);

    lv_obj_t* lblRefresh = lv_label_create(btnRefresh);
    lv_label_set_text(lblRefresh, isEn ? LV_SYMBOL_REFRESH "  Refresh" : LV_SYMBOL_REFRESH "  Actualizar");
    lv_obj_set_style_text_color(lblRefresh, lv_color_hex(0x0F172A), 0);
    lv_obj_set_style_text_font(lblRefresh, &lv_font_montserrat_14, 0);
    lv_obj_center(lblRefresh);
}

} // namespace ui
} // namespace cbdos
