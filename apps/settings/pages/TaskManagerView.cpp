#include "TaskManagerView.hpp"
#include "cbdos/ServiceManager.hpp"
#include "cbdos/SystemMonitor.hpp"
#include "themes/DefaultTheme.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace cbdos {
namespace ui {

namespace {

const char* policyLabel(ServicePolicy pol) {
    switch (pol) {
        case ServicePolicy::AutoStart: return "Auto";
        case ServicePolicy::OnDemand:  return "OnDem";
        default:                       return "Off";
    }
}

ServicePolicy nextPolicy(ServicePolicy pol) {
    switch (pol) {
        case ServicePolicy::OnDemand:  return ServicePolicy::AutoStart;
        case ServicePolicy::AutoStart: return ServicePolicy::Disabled;
        default:                       return ServicePolicy::OnDemand;
    }
}

uint32_t stateColorHex(const char* st) {
    if (std::strcmp(st, "RUN") == 0) return 0x00FF88;
    if (std::strcmp(st, "RDY") == 0) return 0x00E5FF;
    if (std::strcmp(st, "SUS") == 0) return 0xFFB300;
    return 0x8A94A6;
}

lv_obj_t* makeFixedCol(lv_obj_t* parent, const char* text, int32_t pxWidth,
                       uint32_t colorHex, lv_text_align_t align = LV_TEXT_ALIGN_CENTER) {
    lv_obj_t* lbl = lv_label_create(parent);
    lv_obj_set_width(lbl, pxWidth);
    lv_label_set_text(lbl, text);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_color(lbl, lv_color_hex(colorHex), 0);
    lv_obj_set_style_text_align(lbl, align, 0);
    return lbl;
}

lv_obj_t* makeFlexNameCol(lv_obj_t* parent, const char* text, uint32_t colorHex) {
    lv_obj_t* lbl = lv_label_create(parent);
    lv_obj_set_flex_grow(lbl, 1);
    lv_label_set_text(lbl, text);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_color(lbl, lv_color_hex(colorHex), 0);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_LEFT, 0);
    return lbl;
}

void styleTabButton(lv_obj_t* btn, bool active) {
    if (!btn) return;
    lv_obj_set_style_bg_color(btn, lv_color_hex(active ? 0x1E2A3A : 0x161B26), 0);
    lv_obj_set_style_border_color(btn, lv_color_hex(active ? 0x00E5FF : 0x2A2E3D), 0);
    lv_obj_set_style_border_width(btn, active ? 2 : 1, 0);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_t* lbl = lv_obj_get_child(btn, 0);
    if (lbl) {
        lv_obj_set_style_text_color(lbl, lv_color_hex(active ? 0x00E5FF : 0x8A94A6), 0);
    }
}

} // namespace

TaskManagerView::TaskManagerView()
    : BaseView("Task Manager", ViewMode::Solid) {}

bool TaskManagerView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    auto& sm = ServiceManager::instance();
    sm.registerDefaultServices();

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_container, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 10, 0);
    lv_obj_set_style_pad_bottom(m_container, 12, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_container, 8, 0);
    DefaultTheme::disableScroll(m_container);

    // Barra superior: resumen compacto de memoria + badge LIVE
    lv_obj_t* topBar = lv_obj_create(m_container);
    lv_obj_set_size(topBar, LV_PCT(100), LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(topBar, 10);
    lv_obj_set_style_border_color(topBar, lv_color_hex(0x2A2E3D), 0);
    lv_obj_set_style_border_width(topBar, 1, 0);
    lv_obj_set_style_pad_ver(topBar, 6, 0);
    lv_obj_set_style_pad_hor(topBar, 10, 0);
    lv_obj_set_flex_flow(topBar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(topBar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(topBar, 8, 0);
    DefaultTheme::disableScroll(topBar);

    m_memSummary = lv_label_create(topBar);
    lv_obj_set_flex_grow(m_memSummary, 1);
    lv_label_set_long_mode(m_memSummary, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(m_memSummary, "RAM: --K | PSRAM: --K");
    lv_obj_set_style_text_color(m_memSummary, lv_color_hex(0xD8DEE9), 0);

    lv_obj_t* liveLbl = lv_label_create(topBar);
    lv_label_set_text(liveLbl, LV_SYMBOL_REFRESH " 1s");
    lv_obj_set_style_text_color(liveLbl, lv_color_hex(0x00FF88), 0);

    // Barra de pestañas: Servicios | Tareas FreeRTOS
    lv_obj_t* tabBar = lv_obj_create(m_container);
    lv_obj_set_size(tabBar, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_opa(tabBar, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(tabBar, 0, 0);
    lv_obj_set_style_pad_all(tabBar, 0, 0);
    lv_obj_set_flex_flow(tabBar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(tabBar, 8, 0);
    DefaultTheme::disableScroll(tabBar);

    m_tabServicesBtn = lv_button_create(tabBar);
    lv_obj_set_flex_grow(m_tabServicesBtn, 1);
    lv_obj_t* sLbl = lv_label_create(m_tabServicesBtn);
    lv_label_set_text(sLbl, LV_SYMBOL_SETTINGS "  Servicios");
    lv_obj_center(sLbl);
    lv_obj_add_event_cb(m_tabServicesBtn, [](lv_event_t* e) {
        auto* self = static_cast<TaskManagerView*>(lv_event_get_user_data(e));
        if (self && self->m_activeTab != Tab::Services) {
            self->m_activeTab = Tab::Services;
            self->rebuildContent();
        }
    }, LV_EVENT_CLICKED, this);

    m_tabTasksBtn = lv_button_create(tabBar);
    lv_obj_set_flex_grow(m_tabTasksBtn, 1);
    lv_obj_t* tLbl = lv_label_create(m_tabTasksBtn);
    lv_label_set_text(tLbl, LV_SYMBOL_LIST "  Tareas FreeRTOS");
    lv_obj_center(tLbl);
    lv_obj_add_event_cb(m_tabTasksBtn, [](lv_event_t* e) {
        auto* self = static_cast<TaskManagerView*>(lv_event_get_user_data(e));
        if (self && self->m_activeTab != Tab::Tasks) {
            self->m_activeTab = Tab::Tasks;
            self->rebuildContent();
        }
    }, LV_EVENT_CLICKED, this);

    // Área scrollable independiente para la pestaña activa
    m_content = lv_obj_create(m_container);
    lv_obj_set_width(m_content, LV_PCT(100));
    lv_obj_set_flex_grow(m_content, 1);
    lv_obj_set_style_bg_opa(m_content, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_content, 0, 0);
    lv_obj_set_style_pad_all(m_content, 0, 0);
    lv_obj_set_flex_flow(m_content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_content, 6, 0);
    lv_obj_set_scrollbar_mode(m_content, LV_SCROLLBAR_MODE_AUTO);

    return true;
}

void TaskManagerView::onShow() {
    BaseView::onShow();
    // Toma línea base para que el primer tick de 1s ya muestre CPU real
    (void)SystemMonitor::getTasks();
    rebuildContent();
    startRefreshTimer();
}

void TaskManagerView::onHide() {
    stopRefreshTimer();
    BaseView::onHide();
}

void TaskManagerView::onDestroy() {
    stopRefreshTimer();
    m_memSummary = nullptr;
    m_tabServicesBtn = nullptr;
    m_tabTasksBtn = nullptr;
    m_content = nullptr;
    BaseView::onDestroy();
}

void TaskManagerView::startRefreshTimer() {
    if (m_refreshTimer) return;
    m_refreshTimer = lv_timer_create([](lv_timer_t* timer) {
        auto* self = static_cast<TaskManagerView*>(lv_timer_get_user_data(timer));
        if (self) self->rebuildContent();
    }, 1000, this);
}

void TaskManagerView::stopRefreshTimer() {
    if (m_refreshTimer) {
        lv_timer_delete(m_refreshTimer);
        m_refreshTimer = nullptr;
    }
}

void TaskManagerView::rebuildContent() {
    if (!m_content || !lv_obj_is_valid(m_content)) return;

    const int32_t savedScrollY = lv_obj_get_scroll_y(m_content);

    MemoryStats mem = SystemMonitor::getMemoryStats();
    if (m_memSummary) {
        lv_label_set_text_fmt(
            m_memSummary,
            "RAM %luK (Max %luK) | PSRAM %luK",
            static_cast<unsigned long>(mem.internalFreeBytes / 1024),
            static_cast<unsigned long>(mem.internalLargestBlock / 1024),
            static_cast<unsigned long>(mem.psramFreeBytes / 1024)
        );
    }

    styleTabButton(m_tabServicesBtn, m_activeTab == Tab::Services);
    styleTabButton(m_tabTasksBtn, m_activeTab == Tab::Tasks);

    lv_obj_clean(m_content);

    if (m_activeTab == Tab::Services) {
        buildServicesTab();
    } else {
        buildTasksTab();
    }

    if (savedScrollY > 0) {
        lv_obj_scroll_to_y(m_content, savedScrollY, LV_ANIM_OFF);
    }
}

void TaskManagerView::buildServicesTab() {
    lv_obj_t* svcCard = lv_obj_create(m_content);
    lv_obj_set_size(svcCard, LV_PCT(100), LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(svcCard, 12);
    lv_obj_set_style_border_color(svcCard, lv_color_hex(0x2A2E3D), 0);
    lv_obj_set_style_border_width(svcCard, 1, 0);
    lv_obj_set_style_pad_all(svcCard, 6, 0);
    lv_obj_set_flex_flow(svcCard, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(svcCard, 0, 0);
    DefaultTheme::disableScroll(svcCard);

    // Cabecera compacta: Servicio a la izquierda, bloque Estado/Politica/Accion junto a la derecha
    lv_obj_t* head = lv_obj_create(svcCard);
    lv_obj_set_size(head, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(head, lv_color_hex(0x161B26), 0);
    lv_obj_set_style_bg_opa(head, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(head, lv_color_hex(0x3B4252), 0);
    lv_obj_set_style_border_side(head, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(head, 1, 0);
    lv_obj_set_style_pad_ver(head, 6, 0);
    lv_obj_set_style_pad_hor(head, 8, 0);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(head, 8, 0);
    DefaultTheme::disableScroll(head);

    makeFlexNameCol(head, "Servicio", 0x00E5FF);
    makeFixedCol(head, "Est",      44, 0x00E5FF, LV_TEXT_ALIGN_CENTER);
    makeFixedCol(head, "Politica", 66, 0x00E5FF, LV_TEXT_ALIGN_CENTER);
    makeFixedCol(head, "Accion",   60, 0x00E5FF, LV_TEXT_ALIGN_CENTER);

    const auto& services = ServiceManager::instance().getServices();
    if (services.empty()) {
        lv_obj_t* emptyLbl = lv_label_create(svcCard);
        lv_label_set_text(emptyLbl, "Sin servicios registrados.");
        lv_obj_set_style_text_color(emptyLbl, lv_color_hex(0x8A94A6), 0);
        lv_obj_set_style_pad_all(emptyLbl, 8, 0);
        return;
    }

    for (size_t i = 0; i < services.size(); ++i) {
        const auto& entry = services[i];
        if (!entry.service) continue;
        const bool running = entry.service->isRunning();

        lv_obj_t* row = lv_obj_create(svcCard);
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(row, lv_color_hex(i % 2 == 0 ? 0x1B202C : 0x1E2432), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x252B3B), 0);
        lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_pad_ver(row, 6, 0);
        lv_obj_set_style_pad_hor(row, 8, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, 8, 0);
        DefaultTheme::disableScroll(row);

        makeFlexNameCol(row, entry.service->name(), 0xECEFF4);
        makeFixedCol(row, running ? "ON" : "OFF", 44,
                     running ? 0x00FF88 : 0x8A94A6, LV_TEXT_ALIGN_CENTER);

        // Botón Política (66px fijo)
        lv_obj_t* polBtn = lv_button_create(row);
        lv_obj_set_width(polBtn, 66);
        lv_obj_set_style_bg_color(polBtn, lv_color_hex(0x252B3B), 0);
        lv_obj_set_style_border_color(polBtn, lv_color_hex(0x4C566A), 0);
        lv_obj_set_style_border_width(polBtn, 1, 0);
        lv_obj_set_style_radius(polBtn, 6, 0);
        lv_obj_set_style_pad_ver(polBtn, 4, 0);
        lv_obj_set_style_pad_hor(polBtn, 4, 0);
        lv_obj_t* pLbl = lv_label_create(polBtn);
        lv_label_set_text(pLbl, policyLabel(entry.policy));
        lv_obj_set_style_text_color(pLbl, lv_color_hex(0xE5E9F0), 0);
        lv_obj_center(pLbl);
        lv_obj_set_user_data(polBtn, const_cast<char*>(entry.service->name()));
        lv_obj_add_event_cb(polBtn, [](lv_event_t* e) {
            auto* self = static_cast<TaskManagerView*>(lv_event_get_user_data(e));
            auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
            const char* svcName = static_cast<const char*>(lv_obj_get_user_data(btn));
            if (!self || !svcName) return;

            auto& sm = ServiceManager::instance();
            sm.setPolicy(svcName, nextPolicy(sm.getPolicy(svcName)));
            self->rebuildContent();
        }, LV_EVENT_CLICKED, this);

        // Botón Start/Stop (60px fijo)
        lv_obj_t* toggleBtn = lv_button_create(row);
        lv_obj_set_width(toggleBtn, 60);
        lv_obj_set_style_bg_color(toggleBtn, lv_color_hex(running ? 0x3B1F26 : 0x1B382C), 0);
        lv_obj_set_style_border_color(toggleBtn, lv_color_hex(running ? 0xFF5555 : 0x00FF88), 0);
        lv_obj_set_style_border_width(toggleBtn, 1, 0);
        lv_obj_set_style_radius(toggleBtn, 6, 0);
        lv_obj_set_style_pad_ver(toggleBtn, 4, 0);
        lv_obj_set_style_pad_hor(toggleBtn, 4, 0);
        lv_obj_t* tLbl = lv_label_create(toggleBtn);
        lv_label_set_text(tLbl, running ? "Stop" : "Start");
        lv_obj_set_style_text_color(tLbl, lv_color_hex(running ? 0xFF7777 : 0x00FF88), 0);
        lv_obj_center(tLbl);
        lv_obj_set_user_data(toggleBtn, const_cast<char*>(entry.service->name()));
        lv_obj_add_event_cb(toggleBtn, [](lv_event_t* e) {
            auto* self = static_cast<TaskManagerView*>(lv_event_get_user_data(e));
            auto* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
            const char* svcName = static_cast<const char*>(lv_obj_get_user_data(btn));
            if (!self || !svcName) return;

            auto& sm = ServiceManager::instance();
            for (const auto& s : sm.getServices()) {
                if (s.service && std::strcmp(s.service->name(), svcName) == 0) {
                    if (s.service->isRunning()) {
                        sm.stopService(svcName);
                    } else {
                        sm.startService(svcName, true);
                    }
                    break;
                }
            }
            self->rebuildContent();
        }, LV_EVENT_CLICKED, this);
    }
}

void TaskManagerView::buildTasksTab() {
    lv_obj_t* taskCard = lv_obj_create(m_content);
    lv_obj_set_size(taskCard, LV_PCT(100), LV_SIZE_CONTENT);
    DefaultTheme::applyRaisedCard(taskCard, 12);
    lv_obj_set_style_border_color(taskCard, lv_color_hex(0x2A2E3D), 0);
    lv_obj_set_style_border_width(taskCard, 1, 0);
    lv_obj_set_style_pad_all(taskCard, 6, 0);
    lv_obj_set_flex_flow(taskCard, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(taskCard, 0, 0);
    DefaultTheme::disableScroll(taskCard);

    lv_obj_t* tblHead = lv_obj_create(taskCard);
    lv_obj_set_size(tblHead, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(tblHead, lv_color_hex(0x161B26), 0);
    lv_obj_set_style_bg_opa(tblHead, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(tblHead, lv_color_hex(0x3B4252), 0);
    lv_obj_set_style_border_side(tblHead, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(tblHead, 1, 0);
    lv_obj_set_style_pad_ver(tblHead, 6, 0);
    lv_obj_set_style_pad_hor(tblHead, 8, 0);
    lv_obj_set_flex_flow(tblHead, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(tblHead, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(tblHead, 4, 0);
    DefaultTheme::disableScroll(tblHead);

    makeFlexNameCol(tblHead, "Tarea", 0xFFB300);
    makeFixedCol(tblHead, "C",     26, 0xFFB300, LV_TEXT_ALIGN_CENTER);
    makeFixedCol(tblHead, "P",     30, 0xFFB300, LV_TEXT_ALIGN_CENTER);
    makeFixedCol(tblHead, "Est",   38, 0xFFB300, LV_TEXT_ALIGN_CENTER);
    makeFixedCol(tblHead, "CPU",   44, 0xFFB300, LV_TEXT_ALIGN_RIGHT);
    makeFixedCol(tblHead, "Stack", 68, 0xFFB300, LV_TEXT_ALIGN_RIGHT);

    auto tasks = SystemMonitor::getTasks();
    std::sort(tasks.begin(), tasks.end(), [](const TaskInfo& a, const TaskInfo& b) {
        if (a.cpuPercent != b.cpuPercent) return a.cpuPercent > b.cpuPercent;
        return a.priority > b.priority;
    });

    if (tasks.empty()) {
        lv_obj_t* noTasks = lv_label_create(taskCard);
        lv_label_set_text(noTasks, "Trazas FreeRTOS no disponibles.");
        lv_obj_set_style_text_color(noTasks, lv_color_hex(0x8A94A6), 0);
        lv_obj_set_style_pad_all(noTasks, 8, 0);
        return;
    }

    for (size_t i = 0; i < tasks.size(); ++i) {
        const auto& t = tasks[i];
        const char* st = SystemMonitor::taskStateToString(t.state);

        lv_obj_t* row = lv_obj_create(taskCard);
        lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_bg_color(row, lv_color_hex(i % 2 == 0 ? 0x1B202C : 0x1E2432), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x252B3B), 0);
        lv_obj_set_style_border_side(row, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_pad_ver(row, 5, 0);
        lv_obj_set_style_pad_hor(row, 8, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, 4, 0);
        DefaultTheme::disableScroll(row);

        char coreBuf[8], prioBuf[8], cpuBuf[8], stkBuf[16];
        if (t.coreId == 255) {
            std::snprintf(coreBuf, sizeof(coreBuf), "-");
        } else {
            std::snprintf(coreBuf, sizeof(coreBuf), "%u", t.coreId);
        }
        std::snprintf(prioBuf, sizeof(prioBuf), "%u", t.priority);
        std::snprintf(cpuBuf, sizeof(cpuBuf), "%u%%", t.cpuPercent);
        std::snprintf(stkBuf, sizeof(stkBuf), "%luB", static_cast<unsigned long>(t.stackFreeBytes));

        makeFlexNameCol(row, t.name, 0xECEFF4);
        makeFixedCol(row, coreBuf, 26, 0x8A94A6, LV_TEXT_ALIGN_CENTER);
        makeFixedCol(row, prioBuf, 30, 0x8A94A6, LV_TEXT_ALIGN_CENTER);
        makeFixedCol(row, st,      38, stateColorHex(st), LV_TEXT_ALIGN_CENTER);
        makeFixedCol(row, cpuBuf,  44, t.cpuPercent > 20 ? 0xFFB300 : 0xD8DEE9, LV_TEXT_ALIGN_RIGHT);
        makeFixedCol(row, stkBuf,  68, t.stackFreeBytes < 512 ? 0xFF5555 : 0xD8DEE9, LV_TEXT_ALIGN_RIGHT);
    }
}

} // namespace ui
} // namespace cbdos
