#include "cbdos_build_profile.h"
#if CBDOS_FEATURE_TERMINAL

#include "TerminalView.hpp"
#include "UIManager.hpp"
#include "themes/DefaultTheme.h"
#include <cstdio>
#include <cstring>
#include <algorithm>
#include "lang.hpp"

namespace cbdos {
namespace ui {

TerminalView::TerminalView()
    : BaseView("Terminal"),
      m_activeStream(&m_localShellStream) {
}

TerminalView::~TerminalView() {
    onDestroy();
}

bool TerminalView::onCreate(lv_obj_t* parent) {
    if (!parent) return false;

    m_alive = std::make_shared<std::atomic<bool>>(true);
    m_rxScheduled = false;
    m_portsScheduled = false;
    m_visible = true;

    m_container = lv_obj_create(parent);
    lv_obj_set_size(m_container, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_opa(m_container, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(m_container, DefaultTheme::getBgColor(), 0);
    lv_obj_set_style_border_width(m_container, 0, 0);
    lv_obj_set_style_pad_all(m_container, 4, 0);
    lv_obj_set_flex_flow(m_container, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(m_container, 4, 0);
    lv_obj_set_scrollbar_mode(m_container, LV_SCROLLBAR_MODE_OFF);

    createModeSelector(m_container);

    // Barra Serial / USB
    m_serialBar.create(m_container,
        [this](bool doConnect, const cbdos::serial::SerialConfig& cfg) {
            if (doConnect) {
                bool ok = m_serialStream.open(cfg);
                m_serialBar.setConnected(ok);
                std::string msg = ok ? "\n[SYS] Conectado en '" + cfg.portId + "' @ " + std::to_string(cfg.baudrate) + " bps.\n"
                                     : "\n[ERR] Fallo al abrir '" + cfg.portId + "'.\n";
                m_display.appendText(msg.c_str(), msg.size());
            } else {
                m_serialStream.close();
                m_serialBar.setConnected(false);
                std::string msg = "\n[SYS] Puerto cerrado. Hardware liberado.\n";
                m_display.appendText(msg.c_str(), msg.size());
            }
            syncSerialRxTimer();
        },
        [this](bool enterBootloader) {
            m_serialStream.pulseControlPin(100, enterBootloader);
            std::string msg = enterBootloader ? "\n[DFU] Reinicio a Bootloader enviado.\n"
                                              : "\n[RST] Reinicio normal enviado (Run Mode).\n";
            m_display.appendText(msg.c_str(), msg.size());
        },
        [this]() {
            bool hold = m_display.toggleHold();
            m_serialBar.setHoldActive(hold);
        },
        [this]() { m_display.clear(); },
        [this]() {
            std::string logMsg;
            m_display.saveLogToSd(logMsg);
            m_display.appendText(logMsg.c_str(), logMsg.size());
        },
        [this](const std::string& msg) { m_display.appendText(msg.c_str(), msg.size()); }
    );

    // Barra SSH Remoto (oculta inicialmente)
    m_sshBar.create(m_container,
        [this]() { openSshConnectModal(); },
        [this](bool doConnect) {
            if (!doConnect) {
                m_sshStream.close();
                m_sshBar.setConnected(false);
                std::string msg = "\n[SSH] Sesión cerrada por el usuario.\n";
                m_display.appendText(msg.c_str(), msg.size());
            } else {
                openSshConnectModal();
            }
        },
        [this]() {
            bool hold = m_display.toggleHold();
            m_sshBar.setHoldActive(hold);
        },
        [this]() { m_display.clear(); },
        [this]() {
            std::string logMsg;
            m_display.saveLogToSd(logMsg);
            m_display.appendText(logMsg.c_str(), logMsg.size());
        }
    );
    // La Shell local arranca activa por defecto: ocultar barras Serial y SSH
    m_serialBar.show(false);
    m_sshBar.show(false);

    // Área de Texto
    m_display.create(m_container);
    if (m_display.getObject()) {
        lv_obj_add_event_cb(m_display.getObject(), [](lv_event_t* e) {
            auto* self = static_cast<TerminalView*>(lv_event_get_user_data(e));
            if (self) UIManager::closeKeyboard();
        }, LV_EVENT_CLICKED, this);
    }

    // Barra de Comandos y Protocolo
    m_cmdBar.create(m_container,
        [this](const std::string& cmd, cbdos::serial::LineEnding ending, bool localEcho) {
            if (!m_activeStream || !m_activeStream->isConnected()) {
                std::string warn = "\n[WARN] Transporte desconectado. Pulsa Abrir primero.\n";
                m_display.appendText(warn.c_str(), warn.size());
                return;
            }
            if (m_activeStream == &m_localShellStream) {
                std::string payload = cmd + "\n";
                m_activeStream->write(reinterpret_cast<const uint8_t*>(payload.data()), payload.size());
                return;
            }
            std::string payload = cmd;
            switch (ending) {
                case cbdos::serial::LineEnding::CRLF: payload += "\r\n"; break;
                case cbdos::serial::LineEnding::LF:   payload += "\n";   break;
                case cbdos::serial::LineEnding::CR:   payload += "\r";   break;
                case cbdos::serial::LineEnding::NONE:                    break;
            }
            m_activeStream->write(reinterpret_cast<const uint8_t*>(payload.data()), payload.size());
            if (localEcho) {
                std::string echo = "\n[TX] > " + cmd + "\n";
                m_display.appendText(echo.c_str(), echo.size());
            }
        },
        [this](const char* bytes, size_t len) {
            if (m_activeStream && m_activeStream->isConnected()) {
                m_activeStream->write(reinterpret_cast<const uint8_t*>(bytes), len);
            }
        },
        [this](bool visible, int32_t kbHeight) {
            if (!m_container || !lv_obj_is_valid(m_container)) return;
            lv_obj_set_style_pad_bottom(m_container, visible ? (kbHeight + 4) : 4, 0);
            lv_obj_update_layout(m_container);
        }
    );

    // RX reactivo para Shell local y SSH (cero timers cuando no hay datos)
    m_localShellStream.setOnDataAvailable([this]() {
        scheduleAsyncPump();
    });
    m_localShellStream.setLineInterceptor([this](const std::string& trimmed) -> bool {
        if (trimmed == "serial" || trimmed == "ssh" || trimmed.rfind("ssh ", 0) == 0) {
            struct HandoffPayload {
                TerminalView* view;
                std::shared_ptr<std::atomic<bool>> alive;
                std::string cmd;
            };
            auto* payload = new HandoffPayload{this, m_alive, trimmed};
            lv_async_call([](void* data) {
                auto* p = static_cast<HandoffPayload*>(data);
                if (p->alive && p->alive->load()) {
                    p->view->handleShellHandoffOnUiThread(p->cmd);
                }
                delete p;
            }, payload);
            return true;
        }
        return false;
    });
    m_localShellStream.open();

    m_sshStream.setOnDataAvailable([this]() {
        scheduleAsyncPump();
    });

    // Detección hotplug USB reactiva por hardware
    cbdos::serial::setHotplugCallback([this](bool connected, const std::string& portId) {
        (void)connected;
        (void)portId;
        scheduleAsyncHotplug();
    });

    syncSerialRxTimer();
    return true;
}

void TerminalView::onDestroy() {
    if (m_alive) {
        m_alive->store(false);
    }
    m_visible = false;
    cbdos::serial::setHotplugCallback(nullptr);
    m_localShellStream.setOnDataAvailable(nullptr);
    m_localShellStream.setLineInterceptor(nullptr);
    m_sshStream.setOnDataAvailable(nullptr);
    if (m_serialRxTimer) {
        lv_timer_delete(m_serialRxTimer);
        m_serialRxTimer = nullptr;
    }
    m_localShellStream.close();
    m_serialStream.close();
    m_sshStream.close();
    m_sshModal.close();
    m_display.destroy();
    BaseView::onDestroy();
}

void TerminalView::onShow() {
    BaseView::onShow();
    m_visible = true;
    HeaderBar& hb = UIManager::getInstance().getHeaderBar();
    hb.setTitle(cbdos::apps::terminal::lang::tr(cbdos::apps::terminal::lang::Key::TERM_TITLE));
    hb.showWifi(m_activeStream == &m_sshStream);
    syncSerialRxTimer();
    pumpActiveStream();
}

void TerminalView::onHide() {
    UIManager::closeKeyboard();
    if (m_container && lv_obj_is_valid(m_container)) {
        lv_obj_set_style_pad_bottom(m_container, 4, 0);
    }
    m_visible = false;
    syncSerialRxTimer();
    BaseView::onHide();
}

void TerminalView::createModeSelector(lv_obj_t* parent) {
    m_modeRow = lv_obj_create(parent);
    lv_obj_set_size(m_modeRow, LV_PCT(100), 32);
    lv_obj_set_style_bg_opa(m_modeRow, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(m_modeRow, 0, 0);
    lv_obj_set_style_pad_all(m_modeRow, 0, 0);
    lv_obj_set_flex_flow(m_modeRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(m_modeRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(m_modeRow, 6, 0);
    DefaultTheme::disableScroll(m_modeRow);

    lv_obj_t* lbl = lv_label_create(m_modeRow);
    lv_label_set_text(lbl, cbdos::apps::terminal::lang::tr(cbdos::apps::terminal::lang::Key::TERM_MODE));
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);

    m_ddMode = lv_dropdown_create(m_modeRow);
    lv_dropdown_set_options(m_ddMode, cbdos::apps::terminal::lang::tr(cbdos::apps::terminal::lang::Key::TERM_MODE_UART));
    lv_dropdown_set_selected(m_ddMode, 0);
    lv_obj_set_flex_grow(m_ddMode, 1);
    lv_obj_set_style_max_width(m_ddMode, 260, 0);
    lv_obj_set_style_text_font(m_ddMode, &lv_font_montserrat_12, 0);
    lv_obj_add_event_cb(m_ddMode, modeChangedCb, LV_EVENT_VALUE_CHANGED, this);
}

void TerminalView::openSshConnectModal() {
    m_sshModal.show(m_container, [this](const cbdos::ssh::SshConfig& cfg) {
        m_lastSshHost = cfg.username + "@" + cfg.host + ":" + std::to_string(cfg.port);
        std::string connMsg = "\n[SSH] Conectando a " + m_lastSshHost + "...\n";
        m_display.appendText(connMsg.c_str(), connMsg.size());
        bool ok = m_sshStream.connect(cfg, m_display.getCols(), m_display.getRows());
        m_sshBar.setConnected(ok, m_lastSshHost);
        std::string resMsg = ok ? "\n[SSH] Sesión interactiva establecida.\n"
                                : "\n[ERR] Fallo al iniciar sesión SSH.\n";
        m_display.appendText(resMsg.c_str(), resMsg.size());
    });
}

void TerminalView::handleShellHandoffOnUiThread(const std::string& cmd) {
    if (cmd == "serial") {
        if (m_ddMode) lv_dropdown_set_selected(m_ddMode, 1);
        switchMode(cbdos::terminal::StreamType::Serial);
        return;
    }
    if (cmd == "ssh" || cmd.rfind("ssh ", 0) == 0) {
        if (m_ddMode) lv_dropdown_set_selected(m_ddMode, 2);
        switchMode(cbdos::terminal::StreamType::Ssh);
        openSshConnectModal();
    }
}

void TerminalView::switchMode(cbdos::terminal::StreamType mode) {
    HeaderBar& hb = UIManager::getInstance().getHeaderBar();
    if (mode == cbdos::terminal::StreamType::LocalShell) {
        m_activeStream = &m_localShellStream;
        m_serialBar.show(false);
        m_sshBar.show(false);
        hb.showWifi(false);
        m_cmdBar.setRawMode(false);
        if (m_ddMode && lv_dropdown_get_selected(m_ddMode) != 0) {
            lv_dropdown_set_selected(m_ddMode, 0);
        }
    } else if (mode == cbdos::terminal::StreamType::Serial) {
        m_activeStream = &m_serialStream;
        m_sshBar.show(false);
        m_serialBar.show(true);
        hb.showWifi(false);
        m_cmdBar.setRawMode(false);
        if (m_ddMode && lv_dropdown_get_selected(m_ddMode) != 1) {
            lv_dropdown_set_selected(m_ddMode, 1);
        }
    } else {
        m_activeStream = &m_sshStream;
        m_serialBar.show(false);
        m_sshBar.show(true);
        hb.showWifi(true);
        m_cmdBar.setRawMode(true);
        if (m_ddMode && lv_dropdown_get_selected(m_ddMode) != 2) {
            lv_dropdown_set_selected(m_ddMode, 2);
        }
    }
    syncSerialRxTimer();
    pumpActiveStream();
}

void TerminalView::modeChangedCb(lv_event_t* e) {
    auto* self = static_cast<TerminalView*>(lv_event_get_user_data(e));
    if (!self || !self->m_ddMode) return;
    uint32_t sel = lv_dropdown_get_selected(self->m_ddMode);
    if (sel == 0) {
        self->switchMode(cbdos::terminal::StreamType::LocalShell);
    } else if (sel == 1) {
        self->switchMode(cbdos::terminal::StreamType::Serial);
    } else {
        self->switchMode(cbdos::terminal::StreamType::Ssh);
    }
}

void TerminalView::syncSerialRxTimer() {
    const bool needSerialTimer = m_visible && (m_activeStream == &m_serialStream) && m_serialStream.isConnected();
    if (needSerialTimer) {
        if (!m_serialRxTimer) {
            m_serialRxTimer = lv_timer_create(serialRxTimerCb, 30, this);
        } else {
            lv_timer_resume(m_serialRxTimer);
        }
    } else if (m_serialRxTimer) {
        lv_timer_delete(m_serialRxTimer);
        m_serialRxTimer = nullptr;
    }
}

void TerminalView::scheduleAsyncPump() {
    if (!m_alive || !m_alive->load()) return;
    bool expected = false;
    if (!m_rxScheduled.compare_exchange_strong(expected, true)) return;

    struct AsyncPayload {
        TerminalView* view;
        std::shared_ptr<std::atomic<bool>> alive;
    };
    auto* payload = new AsyncPayload{this, m_alive};
    lv_async_call([](void* data) {
        auto* p = static_cast<AsyncPayload*>(data);
        if (p->alive && p->alive->load()) {
            p->view->m_rxScheduled.store(false);
            if (p->view->m_visible) {
                p->view->pumpActiveStream();
            }
        }
        delete p;
    }, payload);
}

void TerminalView::scheduleAsyncHotplug() {
    if (!m_alive || !m_alive->load()) return;
    bool expected = false;
    if (!m_portsScheduled.compare_exchange_strong(expected, true)) return;

    struct AsyncPayload {
        TerminalView* view;
        std::shared_ptr<std::atomic<bool>> alive;
    };
    auto* payload = new AsyncPayload{this, m_alive};
    lv_async_call([](void* data) {
        auto* p = static_cast<AsyncPayload*>(data);
        if (p->alive && p->alive->load()) {
            p->view->m_portsScheduled.store(false);
            p->view->handleHotplugOnUiThread();
        }
        delete p;
    }, payload);
}

void TerminalView::handleHotplugOnUiThread() {
    m_serialBar.updatePortList();
    if (m_serialStream.isConnected() && !cbdos::serial::isOpen()) {
        m_serialBar.setConnected(false);
        std::string msg = "\n[SYS] Dispositivo USB desconectado físicamente.\n";
        m_display.appendText(msg.c_str(), msg.size());
        syncSerialRxTimer();
    }
}

void TerminalView::pumpActiveStream() {
    if (!m_activeStream) return;
    size_t totalRead = 0;
    uint8_t buffer[256];
    while (totalRead < 4096) {
        size_t avail = m_activeStream->available();
        if (avail == 0) break;
        size_t toRead = std::min(avail, sizeof(buffer) - 1);
        size_t readBytes = m_activeStream->read(buffer, toRead);
        if (readBytes == 0) break;
        buffer[readBytes] = '\0';
        m_display.appendText(reinterpret_cast<const char*>(buffer), readBytes);
        totalRead += readBytes;
    }
    if (m_activeStream != &m_serialStream && m_activeStream->available() > 0) {
        scheduleAsyncPump();
    }
}

void TerminalView::serialRxTimerCb(lv_timer_t* timer) {
    auto* self = static_cast<TerminalView*>(lv_timer_get_user_data(timer));
    if (!self) return;
    if (!self->m_serialStream.isConnected()) {
        self->syncSerialRxTimer();
        return;
    }
    self->pumpActiveStream();
}

void TerminalView::onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) {
    if (m_container && lv_obj_is_valid(m_container)) {
        lv_obj_set_style_bg_color(m_container, DefaultTheme::getBgColor(), 0);
    }
}

} // namespace ui
} // namespace cbdos

#endif // CBDOS_FEATURE_TERMINAL
