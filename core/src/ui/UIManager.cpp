#include "UIManager.hpp"
#include "components/CaptureFab.hpp"
#include "modals/KerberosPromptModal.hpp"
#include "modals/PermissionPromptModal.hpp"
#include "modals/SystemModalCoordinator.hpp"
#include "cbdos/notifications.hpp"
#include "cbdos/permissions.hpp"
#include "cbdos/camera.hpp"
#include "cbdos/screen_capture.hpp"
#include "AppRegistry.hpp"
#include "ShellLayoutManager.hpp"
#include "desktop/AppDrawerView.hpp"
#include "cbdos/language.hpp"
#include "UiMetrics.hpp"
#include "WallpaperManager.h"
#include "components/AnimatedWallpaper.hpp"
#include "themes/DefaultTheme.h"
#include "assets/SystemIcons.hpp"
#include "cbdos/system.hpp"
#include "cbdos/display.hpp"
#include "cbdos/input.hpp"
#include "cbdos/config_manager.hpp"
#include "PowerManager.hpp"
#include "cbdos/lua_bridge.hpp"
#include "cbdos_build_profile.h"
#include <utility>
#include <vector>
#include <algorithm>

#if CBDOS_FEATURE_DASHBOARD
#include "desktop/DashboardView.hpp"
#endif

#include "modals/LockPinModal.hpp"
#include "cbdos/security.hpp"

namespace cbdos {

namespace ui {

static const char* TAG = "UIManager";

bool init() {
    return UIManager::getInstance().init();
}

void update() {
    UIManager::getInstance().update();
}

void openDashboard() {
    UIManager::getInstance().openDashboard();
}

void openTableHubKds() {
    UIManager::getInstance().openTableHubKds();
}

void openTableHubTabletop() {
    UIManager::getInstance().openTableHubTabletop();
}

void toggleQuickSettings() {
    UIManager::getInstance().toggleQuickSettings();
}

bool isQuickSettingsOpen() {
    return UIManager::getInstance().isQuickSettingsOpen();
}

void showNotification(const char* message, uint32_t durationMs) {
    UIManager::getInstance().showNotification(message, durationMs);
}

void showLockscreen() {
    cbdos::security::LockService::getInstance().lock();
    LockPinModal::show(nullptr, nullptr, nullptr, true);
}

UIManager& UIManager::getInstance() {
    static UIManager instance;
    return instance;
}

UIManager::UIManager()
    : m_rootScreen(nullptr),
      m_contentContainer(nullptr),
      m_privacyPill(nullptr),
      m_privacyPillLabel(nullptr),
      m_headerLayoutPolicy(HeaderLayoutPolicy::Auto),
      m_headerLayoutResolved(HeaderLayoutResolved::TopBar),
      m_currentViewMode(ViewMode::Translucent),
      m_pendingHeaderLayoutPolicy(-1),
      m_initialized(false) {
}

bool UIManager::init(lv_obj_t* rootScreen) {
    if (m_initialized) return true;

    cbdos::system::log(cbdos::system::LogLevel::Info, TAG, "Inicializando UIManager...");

    // 1. Inicializar ThemeEngine y SystemIcons
    ThemeEngine::getInstance().init();
#if !defined(CONFIG_CBDOS_PROFILE_RED)
    {
        const std::string savedTheme = ConfigManager::getInstance().getThemeId();
        cbdos::theme::ThemeType themeType = cbdos::theme::ThemeType::Cyberpunk;
        if (savedTheme == "matrix") {
            themeType = cbdos::theme::ThemeType::Matrix;
        } else if (savedTheme == "solar") {
            themeType = cbdos::theme::ThemeType::SolarAmber;
        } else if (savedTheme == "graphite") {
            themeType = cbdos::theme::ThemeType::Graphite;
        } else if (savedTheme == "frosted") {
            themeType = cbdos::theme::ThemeType::Frosted;
        }
        ThemeEngine::getInstance().setTheme(themeType);

        const uint8_t savedSurface = ConfigManager::getInstance().getSurfaceStyle();
        const auto surfaceStyle = (savedSurface <= 2)
            ? static_cast<cbdos::theme::SurfaceStyle>(savedSurface)
            : cbdos::theme::SurfaceStyle::Translucent;
        ThemeEngine::getInstance().setSurfaceStyle(surfaceStyle);
    }
#endif
    SystemIcons::init();
    const auto& palette = ThemeEngine::getInstance().getPalette();

    // 2. Pantalla Raíz
    m_rootScreen = rootScreen ? rootScreen : lv_screen_active();
    if (!m_rootScreen) {
        cbdos::system::log(cbdos::system::LogLevel::Error, TAG, "No se encontró pantalla activa en LVGL");
        return false;
    }

    lv_obj_set_style_bg_color(m_rootScreen, lv_color_hex(palette.bg), 0);
    lv_obj_set_style_bg_opa(m_rootScreen, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(m_rootScreen, 0, 0);
    // Texto base heredable: evita negro-sobre-oscuro en labels sin estilo propio
    lv_obj_set_style_text_color(m_rootScreen, lv_color_hex(palette.textPrimary), 0);
    lv_obj_remove_flag(m_rootScreen, LV_OBJ_FLAG_SCROLLABLE);

    // 3. Aplicar Fondo de Pantalla (Wallpaper de fábrica o personalizado)
    WallpaperManager::getInstance().init();
    WallpaperManager::getInstance().applyWallpaper(m_rootScreen);
    CaptureFab::restore(); // Botón flotante de captura (si está habilitado)

    // 4. Crear HeaderBar (TopBar / SideBarDocked / SideBarOverlay según política)
    uint8_t savedPolicy = ConfigManager::getInstance().getHeaderLayoutPolicy();
    m_headerLayoutPolicy = (savedPolicy <= 3)
        ? static_cast<HeaderLayoutPolicy>(savedPolicy)
        : HeaderLayoutPolicy::Auto;

    if (!m_headerBar.init(m_rootScreen)) {
        cbdos::system::log(cbdos::system::LogLevel::Error, TAG, "Error inicializando HeaderBar");
        return false;
    }
    ShellLayoutManager::getInstance().load();
    ShellLayoutManager::getInstance().registerChangeCallback([this]() {
        this->rebuildHeaderRail();
    });
    rebuildHeaderRail();
#if !CBDOS_FEATURE_KIOSK_LOCK
    m_headerBar.setOnClickCallback([this]() {
        this->toggleQuickSettings();
    });
#endif
    m_headerBar.setOnTasksClick([this]() {
        this->showRunningAppsMenu();
    });

#if CBDOS_FEATURE_STAFF_PIN
    m_headerBar.setOnStaffPinRequestCallback([this]() {
        LockPinModal::show(nullptr, [this]() {
            this->toggleQuickSettings();
        });
    });
#endif

    // 5. Crear Contenedor de Contenido (Alineado dinámicamente según ViewMode)
    m_contentContainer = lv_obj_create(m_rootScreen);
    lv_obj_set_width(m_contentContainer, lv_pct(100));
    lv_obj_set_style_border_width(m_contentContainer, 0, 0);
    lv_obj_set_style_pad_all(m_contentContainer, 0, 0);
    lv_obj_set_style_radius(m_contentContainer, 0, 0);
    // Propaga texto claro a todas las vistas hijas
    lv_obj_set_style_text_color(m_contentContainer, lv_color_hex(palette.textPrimary), 0);
    lv_obj_remove_flag(m_contentContainer, LV_OBJ_FLAG_SCROLLABLE);
    applyViewMode(ViewMode::Translucent);

    // 6. Suscribir a cambios de tema
    ThemeEngine::getInstance().registerCallback([this](cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& pal) {
        this->onThemeChanged(theme, pal);
    });

    // 7. Inicializar gestor de energía y gestor de permisos
    cbdos::system::PowerManager::getInstance().init();
    cbdos::permissions::PermissionManager::getInstance().init();
    cbdos::permissions::PermissionManager::getInstance().setPromptHandler(
        [](const cbdos::permissions::PermissionRequest& req,
           bool allowRemember,
           std::function<void(cbdos::permissions::GrantResult)> onResult) {
            PermissionPromptModal::show(req, allowRemember, std::move(onResult));
        }
    );

    // Launcher global: permite etiquetar vistas con appId y reusar instancias (background)
    AppRegistry::getInstance().setViewLauncher([this](const std::string& appId, const std::string& arg) {
        this->launchApp(appId, arg);
    });

    // 8. Cargar vista inicial según el perfil de compilación activo
#if CBDOS_DEFAULT_VIEW == CBDOS_VIEW_TABLEHUB_KDS
    openTableHubKds();
#elif CBDOS_DEFAULT_VIEW == CBDOS_VIEW_TABLEHUB_TABLETOP
    openTableHubTabletop();
#else
    openDashboard();
#endif

    // 9. Si la política persistida en NVS es Lockscreen, bloquear pantalla de inmediato
    if (cbdos::security::LockService::getInstance().getPolicy() == cbdos::security::LockPolicy::Lockscreen) {
        showLockscreen();
    }

    m_initialized = true;
    cbdos::system::log(cbdos::system::LogLevel::Info, TAG, "UIManager inicializado exitosamente.");
    return true;
}

void UIManager::update() {
    if (!m_initialized) return;

    if (LuaBridge::checkAndClearNeedsRefresh()) {
        lv_obj_t* scr = lv_screen_active();
        if (scr && lv_obj_is_valid(scr)) {
            lv_obj_invalidate(scr);
            lv_refr_now(NULL);
        }
    }

    static uint32_t s_lastPeriodicTick = 0;
    if (lv_tick_elaps(s_lastPeriodicTick) < 50) {
        return;
    }
    s_lastPeriodicTick = lv_tick_get();

    cbdos::system::PowerManager::getInstance().update();

    int8_t pendingLayout = m_pendingHeaderLayoutPolicy.exchange(-1);
    if (pendingLayout >= 0 && pendingLayout <= 3) {
        setHeaderLayoutPolicy(static_cast<HeaderLayoutPolicy>(pendingLayout));
    }

    // Actualizar barra de estado
    m_headerBar.update();

    // Drenado reactivo de notificaciones y toasts en hilo LVGL
    auto& notifCenter = cbdos::notifications::NotificationCenter::getInstance();
    auto pendingToasts = notifCenter.consumePendingToasts();
    for (const auto& t : pendingToasts) {
        showNotification(t.first.c_str(), t.second);
    }
    if (notifCenter.consumeDirty()) {
        m_headerBar.updateNotificationBadge();
        if (QuickSettingsPanel::isOpen()) {
            QuickSettingsPanel::refreshNotifications();
        }
    }

    // Watchdog de sesiones activas de camara (auto-revocacion por timeoutMs)
    cbdos::camera::CameraBroker::getInstance().tickWatchdog();

    // Drenado reactivo de indicadores de privacidad (1-Tap Emergency Cut)
    if (cbdos::permissions::PermissionManager::getInstance().consumePrivacyDirty()) {
        m_headerBar.updatePrivacyIndicators();
        updatePrivacyPill();
    }

    // Drenado reactivo de grabacion de pantalla
    if (cbdos::capture::consumeStateDirty()) {
        m_headerBar.updateRecordingIndicator();
        updatePrivacyPill();
        CaptureFab::syncState();
        if (QuickSettingsPanel::isOpen()) {
            QuickSettingsPanel::refreshCaptureState();
        }
    }

    // Coordinador de modales de sistema en lv_layer_top()
    SystemModalCoordinator::getInstance().update();

    // Modal global de aprobacion FIDO2 / WebAuthn (si hay solicitud pendiente)
    KerberosPromptModal::update();

    // Actualizar vista activa
    auto currentView = getCurrentView();
    if (currentView && currentView->isVisible()) {
        currentView->onUpdate();
    }
}

static lv_obj_t* s_activeKeyboard = nullptr;
static std::vector<std::pair<lv_obj_t*, KeyboardOptions>> s_kbOptions;

static KeyboardOptions* findKbOptions(lv_obj_t* ta) {
    for (auto& entry : s_kbOptions) {
        if (entry.first == ta) return &entry.second;
    }
    return nullptr;
}

static void eraseKbOptions(lv_obj_t* ta) {
    for (auto it = s_kbOptions.begin(); it != s_kbOptions.end(); ++it) {
        if (it->first == ta) {
            s_kbOptions.erase(it);
            return;
        }
    }
}

static void ensureKeyboardStyles(lv_style_t*& mainStyle, lv_style_t*& itemsStyle,
                                 lv_style_t*& pressedStyle, lv_style_t*& checkedStyle) {
    static lv_style_t s_main;
    static lv_style_t s_items;
    static lv_style_t s_pressed;
    static lv_style_t s_checked;
    static bool s_initialized = false;

    if (!s_initialized) {
        lv_style_init(&s_main);
        lv_style_set_bg_color(&s_main, lv_color_hex(0x11131A));
        lv_style_set_border_color(&s_main, lv_color_hex(0x2E3444));
        lv_style_set_border_width(&s_main, 1);

        lv_style_init(&s_items);
        lv_style_set_text_color(&s_items, lv_color_white());
        lv_style_set_bg_color(&s_items, lv_color_hex(0x1E2230));
        lv_style_set_border_color(&s_items, lv_color_hex(0x3B4252));
        lv_style_set_border_width(&s_items, 1);
        lv_style_set_radius(&s_items, 6);

        lv_style_init(&s_pressed);
        lv_style_set_bg_color(&s_pressed, lv_color_hex(0x00F5D4));
        lv_style_set_text_color(&s_pressed, lv_color_hex(0x0F172A));

        lv_style_init(&s_checked);
        lv_style_set_bg_color(&s_checked, lv_color_hex(0x2E3444));
        lv_style_set_text_color(&s_checked, lv_color_white());

        s_initialized = true;
    }

    mainStyle = &s_main;
    itemsStyle = &s_items;
    pressedStyle = &s_pressed;
    checkedStyle = &s_checked;
}

lv_obj_t* UIManager::getActiveKeyboard() {
    return (s_activeKeyboard && lv_obj_is_valid(s_activeKeyboard) &&
            !lv_obj_has_flag(s_activeKeyboard, LV_OBJ_FLAG_HIDDEN))
               ? s_activeKeyboard
               : nullptr;
}

static bool s_forceVirtualKb = false;

void UIManager::closeKeyboard() {
    lv_obj_t* prevTa = nullptr;
    if (s_activeKeyboard && lv_obj_is_valid(s_activeKeyboard)) {
        prevTa = lv_keyboard_get_textarea(s_activeKeyboard);
        lv_keyboard_set_textarea(s_activeKeyboard, nullptr);
        lv_obj_add_flag(s_activeKeyboard, LV_OBJ_FLAG_HIDDEN);
    } else {
        s_activeKeyboard = nullptr;
    }
    UIManager::getInstance().getHeaderBar().setEdgeHandleVisible(true);
    if (prevTa && lv_obj_is_valid(prevTa)) {
        if (const auto* opts = findKbOptions(prevTa)) {
            if (opts->onVisibilityChanged) {
                opts->onVisibilityChanged(false, 0);
            }
        }
    }
}

static void kb_event_cb(lv_event_t* ev) {
    lv_event_code_t c = lv_event_get_code(ev);
    lv_obj_t* kb = (lv_obj_t*)lv_event_get_target(ev);
    if (c == LV_EVENT_READY) {
        lv_obj_t* ta = lv_keyboard_get_textarea(kb);
        if (ta && lv_obj_is_valid(ta)) {
            if (const auto* opts = findKbOptions(ta)) {
                if (opts->onSubmit) {
                    const char* text = lv_textarea_get_text(ta);
                    opts->onSubmit(text ? text : "");
                }
                if (opts->nextFocusTarget && lv_obj_is_valid(opts->nextFocusTarget)) {
                    lv_keyboard_set_textarea(kb, opts->nextFocusTarget);
                    lv_obj_send_event(opts->nextFocusTarget, LV_EVENT_FOCUSED, NULL);
                    lv_obj_scroll_to_view(opts->nextFocusTarget, LV_ANIM_ON);
                    return;
                }
                if (opts->autoCloseOnSubmit) {
                    UIManager::closeKeyboard();
                }
                return;
            }
        }
        UIManager::closeKeyboard();
    } else if (c == LV_EVENT_CANCEL) {
        UIManager::closeKeyboard();
    } else if (c == LV_EVENT_DELETE) {
        if (s_activeKeyboard == kb) {
            s_activeKeyboard = nullptr;
        }
    }
}

static void ta_event_cb(lv_event_t* e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t* targetTa = (lv_obj_t*)lv_event_get_target(e);

    if (code == LV_EVENT_FOCUSED || code == LV_EVENT_CLICKED) {
        const bool forceVirtual = s_forceVirtualKb;
        s_forceVirtualKb = false;

        if (!forceVirtual && cbdos::input::hasPhysicalKeyboard()) {
            if (s_activeKeyboard && lv_obj_is_valid(s_activeKeyboard)) {
                lv_obj_t* prevTa = lv_keyboard_get_textarea(s_activeKeyboard);
                lv_keyboard_set_textarea(s_activeKeyboard, nullptr);
                lv_obj_add_flag(s_activeKeyboard, LV_OBJ_FLAG_HIDDEN);
                if (prevTa && lv_obj_is_valid(prevTa)) {
                    if (const auto* prevOpts = findKbOptions(prevTa)) {
                        if (prevOpts->onVisibilityChanged) {
                            prevOpts->onVisibilityChanged(false, 0);
                        }
                    }
                }
            }
            lv_obj_scroll_to_view(targetTa, LV_ANIM_ON);
            return;
        }

        lv_obj_t* prevTa = nullptr;
        const UiMetrics metrics = UiMetrics::current();
        if (!s_activeKeyboard || !lv_obj_is_valid(s_activeKeyboard)) {
            lv_obj_t* topLayer = lv_layer_top();
            s_activeKeyboard = lv_keyboard_create(topLayer);

            lv_style_t *mainStyle, *itemsStyle, *pressedStyle, *checkedStyle;
            ensureKeyboardStyles(mainStyle, itemsStyle, pressedStyle, checkedStyle);

            lv_obj_add_style(s_activeKeyboard, mainStyle, 0);
            lv_obj_add_style(s_activeKeyboard, itemsStyle, LV_PART_ITEMS);
            lv_obj_add_style(s_activeKeyboard, pressedStyle, (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_PRESSED);
            lv_obj_add_style(s_activeKeyboard, checkedStyle, (lv_style_selector_t)LV_PART_ITEMS | (lv_style_selector_t)LV_STATE_CHECKED);

            lv_obj_add_event_cb(s_activeKeyboard, kb_event_cb, LV_EVENT_READY, NULL);
            lv_obj_add_event_cb(s_activeKeyboard, kb_event_cb, LV_EVENT_CANCEL, NULL);
            lv_obj_add_event_cb(s_activeKeyboard, kb_event_cb, LV_EVENT_DELETE, NULL);
        } else {
            prevTa = lv_keyboard_get_textarea(s_activeKeyboard);
            lv_obj_remove_flag(s_activeKeyboard, LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_to_index(s_activeKeyboard, -1);
        }

        if (prevTa && prevTa != targetTa && lv_obj_is_valid(prevTa)) {
            if (const auto* prevOpts = findKbOptions(prevTa)) {
                if (prevOpts->onVisibilityChanged) {
                    prevOpts->onVisibilityChanged(false, 0);
                }
            }
        }

        auto& uiMgr = UIManager::getInstance();
        auto& hdr = uiMgr.getHeaderBar();
        if (uiMgr.getResolvedHeaderLayout() == HeaderLayoutResolved::SideBarOverlay) {
            hdr.closeOverlay();
            hdr.setEdgeHandleVisible(false);
        }

        int32_t reservedW = hdr.getReservedWidth();
        int32_t availW = std::max<int32_t>(160, static_cast<int32_t>(metrics.width) - reservedW);
        int32_t kbW = std::min<int32_t>(metrics.keyboardMaxWidth(), availW);
        int32_t kbH = metrics.keyboardHeight();
        lv_obj_set_size(s_activeKeyboard, kbW, kbH);
        lv_obj_align(s_activeKeyboard, LV_ALIGN_BOTTOM_MID, reservedW / 2, 0);
        lv_keyboard_set_textarea(s_activeKeyboard, targetTa);
        if (const auto* opts = findKbOptions(targetTa)) {
            if (opts->onVisibilityChanged) {
                opts->onVisibilityChanged(true, kbH);
            }
        }
        lv_obj_scroll_to_view(targetTa, LV_ANIM_ON);
    } else if (code == LV_EVENT_DELETE) {
        eraseKbOptions(targetTa);
        if (s_activeKeyboard && lv_obj_is_valid(s_activeKeyboard)) {
            if (lv_keyboard_get_textarea(s_activeKeyboard) == targetTa) {
                UIManager::closeKeyboard();
            }
        }
    }
}

void UIManager::attachKeyboard(lv_obj_t* ta, const KeyboardOptions& opts) {
    if (!ta) return;
    if (auto* existing = findKbOptions(ta)) {
        *existing = opts;
        return;
    }
    s_kbOptions.emplace_back(ta, opts);
    lv_obj_add_event_cb(ta, ta_event_cb, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(ta, ta_event_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(ta, ta_event_cb, LV_EVENT_DELETE, NULL);
}

void UIManager::openKeyboard(lv_obj_t* ta, bool forceVirtual) {
    if (!ta || !lv_obj_is_valid(ta)) return;
    s_forceVirtualKb = forceVirtual;
    lv_obj_send_event(ta, LV_EVENT_FOCUSED, NULL);
}

HeaderLayoutResolved UIManager::resolveHeaderLayout() const {
    switch (m_headerLayoutPolicy) {
        case HeaderLayoutPolicy::TopBar:
            return HeaderLayoutResolved::TopBar;
        case HeaderLayoutPolicy::SideBarDocked:
            return HeaderLayoutResolved::SideBarDocked;
        case HeaderLayoutPolicy::SideBarOverlay:
            return HeaderLayoutResolved::SideBarOverlay;
        case HeaderLayoutPolicy::Auto:
        default: {
            const UiMetrics metrics = UiMetrics::current();
            if (cbdos::display::isLandscape()) {
                return metrics.isWide()
                    ? HeaderLayoutResolved::SideBarDocked
                    : HeaderLayoutResolved::SideBarOverlay;
            }
            return HeaderLayoutResolved::TopBar;
        }
    }
}

void UIManager::requestHeaderLayoutPolicy(HeaderLayoutPolicy policy) {
    m_pendingHeaderLayoutPolicy.store(static_cast<int8_t>(policy));
}

void UIManager::setHeaderLayoutPolicy(HeaderLayoutPolicy policy) {
    m_headerLayoutPolicy = policy;
    ConfigManager::getInstance().setHeaderLayoutPolicy(static_cast<uint8_t>(policy));

    ViewMode activeMode = ViewMode::Translucent;
    if (auto current = getCurrentView()) {
        activeMode = current->getViewMode();
    }
    applyViewMode(activeMode);
    if (m_rootScreen && lv_obj_is_valid(m_rootScreen)) {
        lv_obj_update_layout(m_rootScreen);
    }
}

void UIManager::returnToRootView() {
    auto& pm = cbdos::permissions::PermissionManager::getInstance();
    if (pm.isCapabilityInUse(cbdos::permissions::Capability::Camera)) {
        pm.revokeActive(cbdos::permissions::Capability::Camera);
    }
    if (m_viewStack.size() <= 1) return;

    closeKeyboard();
    m_headerBar.clearRightAction();
    m_headerBar.showWifi(true);

    // Guardar foco y ocultar vista actual
    auto current = getCurrentView();
    if (current) {
        lv_group_t* grp = lv_group_get_default();
        lv_obj_t* focused = grp ? lv_group_get_focused(grp) : nullptr;
        if (m_focusStack.size() != m_viewStack.size()) m_focusStack.assign(m_viewStack.size(), nullptr);
        if (m_focusStack.back() && m_focusStack.back() != focused) {
            lv_obj_remove_event_cb(m_focusStack.back(), focusTargetDeleteCb);
        }
        if (focused && lv_obj_is_valid(focused)) {
            lv_obj_remove_event_cb(focused, focusTargetDeleteCb);
            lv_obj_add_event_cb(focused, focusTargetDeleteCb, LV_EVENT_DELETE, nullptr);
            m_focusStack.back() = focused;
        } else {
            m_focusStack.back() = nullptr;
        }
        current->onHide();
    }

    // Minimizar apps abiertas (excepto root) a segundo plano, sin destruirlas
    for (size_t i = 1; i < m_viewStack.size(); ++i) {
        if (m_viewStack[i]) {
            // evitar duplicados por appId
            const std::string id = m_viewStack[i]->getAppId();
            if (!id.empty()) {
                auto it = std::find_if(m_backgroundViews.begin(), m_backgroundViews.end(),
                    [&](const std::shared_ptr<BaseView>& v){ return v && v->getAppId() == id; });
                if (it != m_backgroundViews.end()) *it = m_viewStack[i];
                else m_backgroundViews.push_back(m_viewStack[i]);
            } else {
                m_backgroundViews.push_back(m_viewStack[i]);
            }
        }
    }
    // Mantener solo root
    while (m_viewStack.size() > 1) {
        m_viewStack.pop_back();
        if (!m_focusStack.empty()) m_focusStack.pop_back();
    }

    auto root = m_viewStack.front();
    if (root) {
        syncOrientation(root->getViewOrientation());
        applyViewMode(root->getViewMode());
        if (root->getViewMode() == ViewMode::Translucent && WallpaperManager::getInstance().isAnimated()) {
            AnimatedWallpaper::getInstance().start();
        }
        root->onShow();
    }
    updateHeaderForStack();
    if (m_rootScreen && lv_obj_is_valid(m_rootScreen)) {
        lv_obj_update_layout(m_rootScreen);
    }
}

void UIManager::applyViewMode(ViewMode mode) {
    if (!m_contentContainer || !lv_obj_is_valid(m_contentContainer)) return;

    m_currentViewMode = mode;

    int32_t screenWidth = 480;
    int32_t screenHeight = 800;
    lv_display_t* disp = lv_display_get_default();
    if (disp) {
        screenWidth = lv_display_get_horizontal_resolution(disp);
        screenHeight = lv_display_get_vertical_resolution(disp);
    } else if (m_rootScreen) {
        screenWidth = lv_obj_get_width(m_rootScreen);
        screenHeight = lv_obj_get_height(m_rootScreen);
        if (screenWidth <= 0) screenWidth = 480;
        if (screenHeight <= 0) screenHeight = 800;
    }

    const auto& palette = ThemeEngine::getInstance().getPalette();
    m_headerLayoutResolved = resolveHeaderLayout();
    bool landscape = cbdos::display::isLandscape();

    if (mode == ViewMode::Immersive) {
        m_headerBar.setLayoutMode(m_headerLayoutResolved, mode);
        m_headerBar.setVisible(false);
        lv_obj_set_pos(m_contentContainer, 0, 0);
        lv_obj_set_size(m_contentContainer, screenWidth, screenHeight);
        lv_obj_set_style_bg_color(m_contentContainer, lv_color_hex(palette.bg), 0);
        lv_obj_set_style_bg_opa(m_contentContainer, LV_OPA_COVER, 0);
        updatePrivacyPill();
        return;
    }

    m_headerBar.setVisible(true);
    m_headerBar.setLayoutMode(m_headerLayoutResolved, mode);

    if (m_headerLayoutResolved == HeaderLayoutResolved::SideBarDocked) {
        int32_t sidebarOffset = m_headerBar.getReservedWidth();
        lv_obj_set_pos(m_contentContainer, sidebarOffset, 0);
        lv_obj_set_size(m_contentContainer, std::max<int32_t>(1, screenWidth - sidebarOffset), screenHeight);
        if (mode == ViewMode::Translucent) {
            lv_obj_set_style_bg_opa(m_contentContainer, LV_OPA_TRANSP, 0);
        } else {
            lv_obj_set_style_bg_color(m_contentContainer, lv_color_hex(palette.bg), 0);
            lv_obj_set_style_bg_opa(m_contentContainer, LV_OPA_COVER, 0);
        }
        updatePrivacyPill();
        return;
    }

    if (m_headerLayoutResolved == HeaderLayoutResolved::SideBarOverlay) {
        lv_obj_set_pos(m_contentContainer, 0, 0);
        lv_obj_set_size(m_contentContainer, screenWidth, screenHeight);
        if (mode == ViewMode::Translucent) {
            lv_obj_set_style_bg_opa(m_contentContainer, LV_OPA_TRANSP, 0);
        } else {
            lv_obj_set_style_bg_color(m_contentContainer, lv_color_hex(palette.bg), 0);
            lv_obj_set_style_bg_opa(m_contentContainer, LV_OPA_COVER, 0);
        }
        m_headerBar.bringOverlayControlsToFront();
        updatePrivacyPill();
        return;
    }

    // HeaderLayoutResolved::TopBar
    switch (mode) {
        case ViewMode::Translucent: {
            int32_t topOffset = landscape ? 38 : 58;
#if defined(CONFIG_CBDOS_PROFILE_RED)
            topOffset = landscape ? 34 : 38;
#endif
            lv_obj_set_pos(m_contentContainer, 0, topOffset);
            lv_obj_set_size(m_contentContainer, screenWidth, screenHeight - topOffset);
            lv_obj_set_style_bg_opa(m_contentContainer, LV_OPA_TRANSP, 0);
            break;
        }
        case ViewMode::Solid: {
            int32_t headerHeight = landscape ? 34 : 38;
#if !defined(CONFIG_CBDOS_PROFILE_RED) && !defined(CONFIG_IDF_TARGET_ESP32S3)
            headerHeight = landscape ? 36 : 44;
#endif
            lv_obj_set_pos(m_contentContainer, 0, headerHeight);
            lv_obj_set_size(m_contentContainer, screenWidth, screenHeight - headerHeight);
            lv_obj_set_style_bg_color(m_contentContainer, lv_color_hex(palette.bg), 0);
            lv_obj_set_style_bg_opa(m_contentContainer, LV_OPA_COVER, 0);
            break;
        }
        case ViewMode::Immersive:
            break;
    }
    updatePrivacyPill();
}

void UIManager::updatePrivacyPill() {
    auto& pm = cbdos::permissions::PermissionManager::getInstance();
    const bool camInUse = pm.isCapabilityInUse(cbdos::permissions::Capability::Camera);
    const bool micInUse = pm.isCapabilityInUse(cbdos::permissions::Capability::Microphone);
    const bool recActive = cbdos::capture::isRecording();
    const bool shouldShow = (m_currentViewMode == ViewMode::Immersive) && (camInUse || micInUse || recActive);

    if (!shouldShow) {
        if (m_privacyPill && lv_obj_is_valid(m_privacyPill)) {
            lv_obj_add_flag(m_privacyPill, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }

    if (!m_privacyPill || !lv_obj_is_valid(m_privacyPill)) {
        lv_obj_t* layerTop = lv_layer_top();
        if (!layerTop) return;

        m_privacyPill = lv_obj_create(layerTop);
        lv_obj_remove_flag(m_privacyPill, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(m_privacyPill, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(m_privacyPill, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_align(m_privacyPill, LV_ALIGN_TOP_RIGHT, -10, 10);
        lv_obj_set_style_bg_color(m_privacyPill, lv_color_hex(camInUse ? 0xDC2626 : 0xEA580C), 0);
        lv_obj_set_style_bg_opa(m_privacyPill, LV_OPA_90, 0);
        lv_obj_set_style_border_color(m_privacyPill, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_border_width(m_privacyPill, 1, 0);
        lv_obj_set_style_radius(m_privacyPill, 12, 0);
        lv_obj_set_style_pad_hor(m_privacyPill, 10, 0);
        lv_obj_set_style_pad_ver(m_privacyPill, 4, 0);

        m_privacyPillLabel = lv_label_create(m_privacyPill);
        lv_obj_set_style_text_color(m_privacyPillLabel, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_font(m_privacyPillLabel, &lv_font_montserrat_12, 0);

        lv_obj_add_event_cb(m_privacyPill, [](lv_event_t* e) {
            (void)e;
            auto& perm = cbdos::permissions::PermissionManager::getInstance();
            const bool cam = perm.isCapabilityInUse(cbdos::permissions::Capability::Camera);
            const bool mic = perm.isCapabilityInUse(cbdos::permissions::Capability::Microphone);
            const bool rec = cbdos::capture::isRecording();
            if (cam) perm.revokeActive(cbdos::permissions::Capability::Camera);
            if (mic) perm.revokeActive(cbdos::permissions::Capability::Microphone);
            if (rec) cbdos::capture::stopRecording();

            if (!cam && !mic) return;

            const bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
            cbdos::notifications::NotificationItem item;
            item.id = "priv_cut_pill";
            item.title = isEn ? "Privacy cut" : "Acceso cortado";
            if (cam && mic) {
                item.body = isEn ? "Camera & microphone revoked" : "Camara y microfono cortados";
            } else if (cam) {
                item.body = isEn ? "Camera access revoked" : "Acceso a camara cortado";
            } else {
                item.body = isEn ? "Microphone access revoked" : "Acceso a microfono cortado";
            }
            item.sourceApp = "Permissions";
            item.priority = cbdos::notifications::Priority::High;
            cbdos::notifications::PushOptions opts;
            opts.showToast = true;
            opts.toastDurationMs = 2500;
            cbdos::notifications::NotificationCenter::getInstance().push(item, opts);
        }, LV_EVENT_CLICKED, nullptr);
    }

    lv_obj_set_style_bg_color(m_privacyPill, lv_color_hex((camInUse || recActive) ? 0xDC2626 : 0xEA580C), 0);
    if (recActive && !camInUse && !micInUse) {
        if (m_privacyPillLabel && lv_obj_is_valid(m_privacyPillLabel)) {
            lv_label_set_text(m_privacyPillLabel, "REC · STOP");
        }
    } else {
        const bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);
        std::string appName = camInUse
            ? pm.getActiveAppName(cbdos::permissions::Capability::Camera)
            : pm.getActiveAppName(cbdos::permissions::Capability::Microphone);
        if (appName.empty()) appName = "App";
        const char* resLabel = (camInUse && micInUse)
            ? (recActive ? "CAM/MIC/REC" : "CAM/MIC")
            : (camInUse ? (recActive ? "CAM/REC" : "CAM")
                        : (recActive ? "MIC/REC" : "MIC"));
        char pillBuf[64];
        snprintf(pillBuf, sizeof(pillBuf), "%s %s %s", appName.c_str(), isEn ? "using" : "usando", resLabel);
        if (m_privacyPillLabel && lv_obj_is_valid(m_privacyPillLabel)) {
            lv_label_set_text(m_privacyPillLabel, pillBuf);
        }
    }
    lv_obj_remove_flag(m_privacyPill, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_to_index(m_privacyPill, -1);
}

void UIManager::syncOrientation(ViewOrientation orientation) {
    if (orientation == ViewOrientation::Landscape && !cbdos::display::isLandscape()) {
        cbdos::display::setOrientation(cbdos::display::Orientation::Landscape);
    } else if (orientation == ViewOrientation::Portrait && cbdos::display::isLandscape()) {
        cbdos::display::setOrientation(cbdos::display::Orientation::Portrait);
    }
}

void UIManager::rebuildHeaderRail() {
    auto& registry = AppRegistry::getInstance();
    registry.initSystemApps();

    const auto& entries = ShellLayoutManager::getInstance().getRailEntries();
    const auto runningIds = getRunningAppIds();
    auto isRunningId = [&](const std::string& id) {
        return std::find(runningIds.begin(), runningIds.end(), id) != runningIds.end();
    };
    const bool hasSettingsEntry =
        std::find(entries.begin(), entries.end(), ShellLayoutManager::RAIL_SYS_SETTINGS) != entries.end();

    std::vector<RailItem> items;
    items.reserve(entries.size() + runningIds.size());

    for (const auto& entryId : entries) {
        if (entryId == ShellLayoutManager::RAIL_SYS_HOME) {
            items.push_back({
                entryId,
                "",
                LV_SYMBOL_HOME,
                0,
                false,
                [this]() { this->returnToRootView(); },
                nullptr
            });
        } else if (entryId == ShellLayoutManager::RAIL_SYS_APPS) {
            items.push_back({
                entryId,
                "",
                LV_SYMBOL_LIST,
                0,
                false,
                [this]() { this->openAppDrawer(); },
                nullptr
            });
        } else if (entryId == ShellLayoutManager::RAIL_SYS_SETTINGS) {
#if !CBDOS_FEATURE_KIOSK_LOCK
            bool cfgRunning = isRunningId("config");
            items.push_back({
                entryId,
                "",
                LV_SYMBOL_SETTINGS,
                0,
                cfgRunning,
                [this]() {
                    if (!m_viewStack.empty() && m_viewStack.back() &&
                        m_viewStack.back()->getViewName() == cbdos::lang::tr(cbdos::lang::StrId::STR_CFG_TITLE)) {
                        return;
                    }
                    this->launchApp("config");
                },
                cfgRunning ? std::function<void()>([this]() {
                    this->closeApp("config", false);
                    this->showToast("App cerrada");
                }) : nullptr
            });
#endif
        } else {
            const AppDescriptor* app = registry.findApp(entryId);
            if (!app) continue;
            std::string iconSrc = (app->icon.type == IconType::SYSTEM_BUILTIN) ? app->icon.source : "";
            std::string sym = app->icon.fallbackSymbol.empty() ? LV_SYMBOL_FILE : app->icon.fallbackSymbol;
            std::string appTitle = app->title;
            std::string appId = app->id;
            bool running = isRunningId(appId);
            items.push_back({
                app->id,
                iconSrc,
                sym,
                app->accentColor,
                running,
                [this, appTitle, appId]() {
                    if (!m_viewStack.empty() && m_viewStack.back() &&
                        m_viewStack.back()->getViewName() == appTitle &&
                        m_viewStack.back()->getAppId() == appId) {
                        return;
                    }
                    this->launchApp(appId);
                },
                running ? std::function<void()>([this, appId]() {
                    this->closeApp(appId, false);
                    this->showToast("App cerrada");
                }) : nullptr
            });
        }
    }

    // Apps abiertas (en stack o minimizadas) que no estén fijadas: ícono dinámico
    for (const auto& runId : runningIds) {
        if (std::find(entries.begin(), entries.end(), runId) != entries.end()) continue;
        if (hasSettingsEntry && runId == "config") continue;
        const AppDescriptor* app = registry.findApp(runId);
        if (!app) continue;
        std::string iconSrc = (app->icon.type == IconType::SYSTEM_BUILTIN) ? app->icon.source : "";
        std::string sym = app->icon.fallbackSymbol.empty() ? LV_SYMBOL_FILE : app->icon.fallbackSymbol;
        std::string appTitle = app->title;
        std::string appId = app->id;
        items.push_back({
            app->id,
            iconSrc,
            sym,
            app->accentColor,
            true,
            [this, appTitle, appId]() {
                if (!m_viewStack.empty() && m_viewStack.back() &&
                    m_viewStack.back()->getViewName() == appTitle &&
                    m_viewStack.back()->getAppId() == appId) {
                    return;
                }
                this->launchApp(appId);
            },
            [this, appId]() {
                this->closeApp(appId, false);
                this->showToast("App cerrada");
            }
        });
    }

    m_headerBar.setRailItems(items);
    updateHeaderForStack();
}

void UIManager::updateHeaderForStack() {
    m_headerBar.setRunningAppsCount(static_cast<int>(getRunningAppIds().size()));
    if (m_viewStack.size() > 1 && m_viewStack.back()) {
        const auto& viewName = m_viewStack.back()->getViewName();
        m_headerBar.setTitle(viewName.c_str());

        if (viewName == "Apps") {
            m_headerBar.setActiveRailItem(ShellLayoutManager::RAIL_SYS_APPS);
        } else if (viewName == cbdos::lang::tr(cbdos::lang::StrId::STR_CFG_TITLE)) {
            m_headerBar.setActiveRailItem(ShellLayoutManager::RAIL_SYS_SETTINGS);
        } else {
            std::string matchedId = m_viewStack.back()->getAppId();
            if (matchedId.empty() || matchedId.rfind("sys:", 0) == 0) {
                matchedId.clear();
                for (const auto& app : AppRegistry::getInstance().getVisibleApps()) {
                    if (app.title == viewName) {
                        matchedId = app.id;
                        break;
                    }
                }
            }
            m_headerBar.setActiveRailItem(matchedId);
        }

        m_headerBar.showBackButton(true,
            [this]() { this->popView(false); },
            [this]() { this->popView(true); }
        );
    } else {
        m_headerBar.setTitle("CBDos");
        m_headerBar.setActiveRailItem(ShellLayoutManager::RAIL_SYS_HOME);
        m_headerBar.showBackButton(false);
    }
}

void UIManager::focusTargetDeleteCb(lv_event_t* e) {
    lv_obj_t* target = static_cast<lv_obj_t*>(lv_event_get_target(e));
    if (!target) return;
    auto& stack = UIManager::getInstance().m_focusStack;
    for (lv_obj_t*& entry : stack) {
        if (entry == target) {
            entry = nullptr;
        }
    }
}

void UIManager::pushView(std::shared_ptr<BaseView> view) {
    if (!view) return;

    auto& pm = cbdos::permissions::PermissionManager::getInstance();
    if (pm.isCapabilityInUse(cbdos::permissions::Capability::Camera)) {
        pm.revokeActive(cbdos::permissions::Capability::Camera);
    }

    closeKeyboard();
    m_headerBar.clearRightAction();
    m_headerBar.showWifi(true);

    if (!m_viewStack.empty()) {
        lv_group_t* grp = lv_group_get_default();
        lv_obj_t* focused = grp ? lv_group_get_focused(grp) : nullptr;
        if (m_focusStack.empty()) {
            m_focusStack.resize(m_viewStack.size(), nullptr);
        }
        if (m_focusStack.back() && m_focusStack.back() != focused) {
            lv_obj_remove_event_cb(m_focusStack.back(), focusTargetDeleteCb);
        }
        if (focused && lv_obj_is_valid(focused)) {
            lv_obj_remove_event_cb(focused, focusTargetDeleteCb);
            lv_obj_add_event_cb(focused, focusTargetDeleteCb, LV_EVENT_DELETE, nullptr);
            m_focusStack.back() = focused;
        } else {
            m_focusStack.back() = nullptr;
        }
        m_viewStack.back()->onHide();
    }

    // 0. Adaptar orientación de la pantalla según ViewOrientation
    syncOrientation(view->getViewOrientation());

    m_viewStack.push_back(view);
    m_focusStack.push_back(nullptr);

    // 1. Adaptar HeaderBar y geometría según ViewMode
    applyViewMode(view->getViewMode());

    // 2. Control de Ciclos de CPU: Pausar Wallpaper animado cuando hay una app abierta o en modo Solid/Immersive
    if (m_viewStack.size() > 1 || view->getViewMode() == ViewMode::Solid || view->getViewMode() == ViewMode::Immersive) {
        AnimatedWallpaper::getInstance().stop();
    }

    view->onCreate(m_contentContainer);
    view->onShow();

    updateHeaderForStack();

    if (m_rootScreen && lv_obj_is_valid(m_rootScreen)) {
        lv_obj_update_layout(m_rootScreen);
    }
}

void UIManager::popView(bool forceClose) {
    if (m_viewStack.size() <= 1) {
        cbdos::system::log(cbdos::system::LogLevel::Warn, TAG, "No se puede hacer pop de la vista raíz");
        return;
    }

    auto& pm = cbdos::permissions::PermissionManager::getInstance();
    if (pm.isCapabilityInUse(cbdos::permissions::Capability::Camera)) {
        pm.revokeActive(cbdos::permissions::Capability::Camera);
    }

    closeKeyboard();
    m_headerBar.clearRightAction();
    m_headerBar.showWifi(true);

    auto topView = m_viewStack.back();
    topView->onHide();
    if (forceClose) {
        topView->onForceClose();
        showToast("App cerrada por completo");
    } else {
        const std::string& topId = topView->getAppId();
        const bool isRealApp = !topId.empty() && topId.rfind("sys:", 0) != 0;
        const bool isRootOfApp = (m_viewStack.size() >= 2) &&
            (!m_viewStack[m_viewStack.size() - 2] || m_viewStack[m_viewStack.size() - 2]->getAppId() != topId);

        if (isRealApp && isRootOfApp) {
            // Minimizar a segundo plano en vez de destruir (Volver != Cerrar)
            if (topView->getViewRoot() && lv_obj_is_valid(topView->getViewRoot())) {
                lv_obj_add_flag(topView->getViewRoot(), LV_OBJ_FLAG_HIDDEN);
            }
            auto it = std::find_if(m_backgroundViews.begin(), m_backgroundViews.end(),
                [&](const std::shared_ptr<BaseView>& v) { return v && v->getAppId() == topId; });
            if (it != m_backgroundViews.end()) *it = topView;
            else m_backgroundViews.push_back(topView);
        } else {
            topView->onDestroy();
        }
    }
    m_viewStack.pop_back();
    if (!m_focusStack.empty()) {
        if (m_focusStack.back()) {
            lv_obj_remove_event_cb(m_focusStack.back(), focusTargetDeleteCb);
        }
        m_focusStack.pop_back();
    }

    // Sincronizar inmediatamente la telemetría de radio en HeaderBar
    m_headerBar.updateBluetoothStatus();

    if (!m_viewStack.empty()) {
        auto current = m_viewStack.back();

        // 0. Restaurar orientación de la vista padre
        syncOrientation(current->getViewOrientation());

        // 1. Restaurar modo de vista de la vista padre
        applyViewMode(current->getViewMode());

        // 2. Solo reanudar wallpaper animado al volver al escritorio (m_viewStack.size() <= 1)
        if (m_viewStack.size() <= 1 && current->getViewMode() == ViewMode::Translucent) {
            if (WallpaperManager::getInstance().isAnimated()) {
                AnimatedWallpaper::getInstance().start();
            }
        } else {
            AnimatedWallpaper::getInstance().stop();
        }

        current->onShow();
        rebuildHeaderRail(); // refresca íconos dinámicos de apps abiertas (y llama updateHeaderForStack)

        if (m_rootScreen && lv_obj_is_valid(m_rootScreen)) {
            lv_obj_update_layout(m_rootScreen);
        }

        // Restaurar foco lv_group de la vista padre solo si no fue destruido en onShow()
        if (!m_focusStack.empty() && m_focusStack.back()) {
            lv_obj_t* target = m_focusStack.back();
            m_focusStack.back() = nullptr;
            lv_obj_remove_event_cb(target, focusTargetDeleteCb);
            if (lv_obj_is_valid(target)) {
                lv_group_t* grp = lv_group_get_default();
                if (grp) {
                    lv_group_focus_obj(target);
                }
            }
        }
    }
}

void UIManager::switchView(std::shared_ptr<BaseView> view) {
    if (!view) return;

    closeKeyboard();

    while (!m_viewStack.empty()) {
        auto v = m_viewStack.back();
        v->onHide();
        v->onDestroy();
        m_viewStack.pop_back();
    }
    for (lv_obj_t* entry : m_focusStack) {
        if (entry) {
            lv_obj_remove_event_cb(entry, focusTargetDeleteCb);
        }
    }
    m_focusStack.clear();

    pushView(view);
}

std::shared_ptr<BaseView> UIManager::getCurrentView() const {
    if (m_viewStack.empty()) return nullptr;
    return m_viewStack.back();
}

std::shared_ptr<BaseView> UIManager::getViewByAppId(const std::string& appId) const {
    if (appId.empty()) return nullptr;
    for (const auto& v : m_viewStack) {
        if (v && v->getAppId() == appId) return v;
    }
    for (const auto& v : m_backgroundViews) {
        if (v && v->getAppId() == appId) return v;
    }
    return nullptr;
}

std::vector<std::string> UIManager::getRunningAppIds() const {
    std::vector<std::string> ids;
    auto add = [&](const std::shared_ptr<BaseView>& v) {
        if (!v) return;
        const std::string& id = v->getAppId();
        if (id.empty()) return;
        if (id.rfind("sys:", 0) == 0) return;
        if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    };
    for (size_t i = 1; i < m_viewStack.size(); ++i) add(m_viewStack[i]); // skip root
    for (const auto& v : m_backgroundViews) add(v);
    return ids;
}

std::string UIManager::getActiveAppId() const {
    if (m_viewStack.empty()) return {};
    auto v = m_viewStack.back();
    return v ? v->getAppId() : std::string{};
}

void UIManager::launchApp(const std::string& appId, const std::string& arg) {
    if (appId.empty()) return;

    auto current = getCurrentView();
    if (current && current->getAppId() == appId) return;

    // Si ya está abierta (en stack o minimizada), tráela al frente sin destruirla
    if (auto existing = getViewByAppId(appId)) {
        if (current) {
            lv_group_t* grp = lv_group_get_default();
            lv_obj_t* focused = grp ? lv_group_get_focused(grp) : nullptr;
            if (m_focusStack.size() != m_viewStack.size()) m_focusStack.assign(m_viewStack.size(), nullptr);
            if (m_focusStack.back() && m_focusStack.back() != focused) {
                lv_obj_remove_event_cb(m_focusStack.back(), focusTargetDeleteCb);
            }
            if (focused && lv_obj_is_valid(focused)) {
                lv_obj_remove_event_cb(focused, focusTargetDeleteCb);
                lv_obj_add_event_cb(focused, focusTargetDeleteCb, LV_EVENT_DELETE, nullptr);
                m_focusStack.back() = focused;
            } else {
                m_focusStack.back() = nullptr;
            }
            current->onHide();
        }

        // Quitar de background si estaba minimizada
        m_backgroundViews.erase(
            std::remove_if(m_backgroundViews.begin(), m_backgroundViews.end(),
                [&](const std::shared_ptr<BaseView>& v){ return v && v->getAppId() == appId; }),
            m_backgroundViews.end());

        // Quitar de stack si ya estaba (y reinsertar al tope)
        bool wasInStack = false;
        for (size_t i = 0; i < m_viewStack.size(); ++i) {
            if (m_viewStack[i] == existing) {
                m_viewStack.erase(m_viewStack.begin() + i);
                lv_obj_t* fs = nullptr;
                if (i < m_focusStack.size()) { fs = m_focusStack[i]; m_focusStack.erase(m_focusStack.begin() + i); }
                (void)fs;
                wasInStack = true;
                break;
            }
        }
        if (!wasInStack) {
            // venía de background: no tenía foco guardado en stack
        }

        m_viewStack.push_back(existing);
        if (m_focusStack.size() < m_viewStack.size()) m_focusStack.resize(m_viewStack.size(), nullptr);

        closeKeyboard();
        m_headerBar.clearRightAction();
        m_headerBar.showWifi(true);
        syncOrientation(existing->getViewOrientation());
        applyViewMode(existing->getViewMode());
        if (m_viewStack.size() > 1 || existing->getViewMode() == ViewMode::Solid || existing->getViewMode() == ViewMode::Immersive) {
            AnimatedWallpaper::getInstance().stop();
        } else if (WallpaperManager::getInstance().isAnimated()) {
            AnimatedWallpaper::getInstance().start();
        }
        if (existing->getViewRoot() && lv_obj_is_valid(existing->getViewRoot())) {
            lv_obj_remove_flag(existing->getViewRoot(), LV_OBJ_FLAG_HIDDEN);
            lv_obj_move_to_index(existing->getViewRoot(), -1);
        }
        existing->onShow();
        updateHeaderForStack();
        rebuildHeaderRail();
        if (m_rootScreen && lv_obj_is_valid(m_rootScreen)) {
            lv_obj_update_layout(m_rootScreen);
        }
        return;
    }

    // No estaba abierta: lanzar normalmente via registry
    auto& registry = AppRegistry::getInstance();
    const AppDescriptor* app = registry.findApp(appId);
    if (!app) return;

    const size_t before = m_viewStack.size();
    if (!arg.empty() && app->launchWithArg) {
        app->launchWithArg(arg);
    } else if (app->launchAction) {
        app->launchAction();
    } else {
        return;
    }
    if (m_viewStack.size() > before && m_viewStack.back()) {
        if (m_viewStack.back()->getAppId().empty()) {
            m_viewStack.back()->setAppId(appId);
        }
    }
    rebuildHeaderRail();
}

void UIManager::showRunningAppsMenu() {
    auto running = getRunningAppIds();
    if (running.empty()) {
        showToast("No hay apps abiertas", 1500);
        return;
    }

    // Cerrar menú previo si existe
    lv_obj_t* top = lv_layer_top();
    if (!top) return;

    // Buscar y borrar menú anterior
    uint32_t childCount = lv_obj_get_child_count(top);
    for (int32_t i = (int32_t)childCount - 1; i >= 0; --i) {
        lv_obj_t* ch = lv_obj_get_child(top, i);
        if (ch && lv_obj_get_user_data(ch) == (void*)0xC0DEBEEF) {
            lv_obj_delete(ch);
        }
    }

    const auto& palette = ThemeEngine::getInstance().getPalette();
    const auto metrics = UiMetrics::current();
    auto& registry = AppRegistry::getInstance();
    const std::string activeId = getActiveAppId();

    lv_obj_t* mask = lv_obj_create(top);
    lv_obj_set_user_data(mask, (void*)0xC0DEBEEF);
    lv_obj_remove_flag(mask, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(mask, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(mask, LV_PCT(100), LV_PCT(100));
    lv_obj_set_pos(mask, 0, 0);
    lv_obj_set_style_bg_color(mask, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(mask, LV_OPA_50, 0);
    lv_obj_set_style_border_width(mask, 0, 0);
    lv_obj_add_event_cb(mask, [](lv_event_t* e) {
        lv_obj_t* m = (lv_obj_t*)lv_event_get_current_target(e);
        if (m && lv_obj_is_valid(m)) lv_obj_delete(m);
    }, LV_EVENT_CLICKED, nullptr);

    int32_t cardW = std::min<int32_t>((int32_t)metrics.width - 24, 360);
    int32_t cardH = std::min<int32_t>((int32_t)metrics.height - 40, 60 + (int32_t)running.size() * 56 + 20);
    lv_obj_t* card = lv_obj_create(mask);
    lv_obj_set_size(card, cardW, cardH);
    lv_obj_center(card);
    DefaultTheme::applyRaisedCard(card, 14);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(card, 12, 0);
    lv_obj_set_style_pad_row(card, 8, 0);
    lv_obj_set_scroll_dir(card, LV_DIR_VER);

    // Consumir click en card para no cerrar por backdrop
    lv_obj_add_event_cb(card, [](lv_event_t* e) { lv_event_stop_bubbling(e); }, LV_EVENT_CLICKED, nullptr);

    lv_obj_t* title = lv_label_create(card);
    lv_label_set_text(title, "Apps en ejecucion");
    lv_obj_set_style_text_color(title, lv_color_hex(palette.textPrimary), 0);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);

    struct RowCtx {
        UIManager* mgr;
        std::string appId;
        lv_obj_t* mask;
    };

    for (const auto& appId : running) {
        const AppDescriptor* app = registry.findApp(appId);
        std::string name = app ? app->title : appId;
        bool isActive = (appId == activeId);

        lv_obj_t* row = lv_obj_create(card);
        lv_obj_set_size(row, LV_PCT(100), 46);
        DefaultTheme::applyButton(row, 10);
        lv_obj_set_style_bg_color(row, lv_color_hex(isActive ? 0x1F3A2A : palette.panel), 0);
        lv_obj_set_style_border_color(row, lv_color_hex(isActive ? 0x10B981 : palette.panelBorder), 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_pad_hor(row, 10, 0);
        lv_obj_set_style_pad_ver(row, 4, 0);
        lv_obj_set_style_pad_column(row, 8, 0);

        lv_obj_t* lbl = lv_label_create(row);
        std::string label = isActive ? (name + "  (activa)") : name;
        lv_label_set_text(lbl, label.c_str());
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_DOT);
        lv_obj_set_flex_grow(lbl, 1);
        lv_obj_set_style_text_color(lbl, lv_color_hex(palette.textPrimary), 0);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_14, 0);

        // Botón cerrar app
        lv_obj_t* closeBtn = lv_button_create(row);
        lv_obj_set_size(closeBtn, 34, 30);
        DefaultTheme::applyButton(closeBtn, 8);
        lv_obj_set_style_bg_color(closeBtn, lv_color_hex(0x7F1D1D), 0);
        lv_obj_t* closeLbl = lv_label_create(closeBtn);
        lv_label_set_text(closeLbl, LV_SYMBOL_CLOSE);
        lv_obj_set_style_text_color(closeLbl, lv_color_hex(0xFCA5A5), 0);
        lv_obj_center(closeLbl);

        // Contexto en heap (se libera al cerrar el menú por diseño simple: se filtra por mask delete)
        auto* ctxOpen = new RowCtx{this, appId, mask};
        auto* ctxClose = new RowCtx{this, appId, mask};

        lv_obj_set_user_data(row, ctxOpen);
        lv_obj_add_event_cb(row, [](lv_event_t* e) {
            auto* ctx = static_cast<RowCtx*>(lv_event_get_user_data(e));
            if (!ctx || !ctx->mgr) return;
            std::string id = ctx->appId;
            lv_obj_t* m = ctx->mask;
            if (m && lv_obj_is_valid(m)) lv_obj_delete(m);
            ctx->mgr->launchApp(id);
        }, LV_EVENT_CLICKED, ctxOpen);
        lv_obj_add_event_cb(row, [](lv_event_t* e) {
            auto* ctx = static_cast<RowCtx*>(lv_event_get_user_data(e));
            delete ctx;
        }, LV_EVENT_DELETE, ctxOpen);

        lv_obj_set_user_data(closeBtn, ctxClose);
        lv_obj_add_event_cb(closeBtn, [](lv_event_t* e) {
            lv_event_stop_bubbling(e);
            auto* ctx = static_cast<RowCtx*>(lv_event_get_user_data(e));
            if (!ctx || !ctx->mgr) return;
            std::string id = ctx->appId;
            lv_obj_t* m = ctx->mask;
            UIManager* mgr = ctx->mgr;
            if (m && lv_obj_is_valid(m)) lv_obj_delete(m);
            mgr->closeApp(id, true);
        }, LV_EVENT_CLICKED, ctxClose);
        lv_obj_add_event_cb(closeBtn, [](lv_event_t* e) {
            auto* ctx = static_cast<RowCtx*>(lv_event_get_user_data(e));
            delete ctx;
        }, LV_EVENT_DELETE, ctxClose);
    }

    // Hint
    lv_obj_t* hint = lv_label_create(card);
    lv_label_set_text(hint, "Toca para abrir. X para cerrar.");
    lv_obj_set_style_text_color(hint, lv_color_hex(palette.textSecondary), 0);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_12, 0);
}

void UIManager::closeApp(const std::string& appId, bool reopenMenu) {
    bool closedAny = false;
    bool closedTop = false;

    // 1. Cerrar TODAS las instancias en el stack activo (puede haber subvistas con mismo appId)
    for (size_t i = m_viewStack.size(); i > 1; --i) {
        size_t idx = i - 1;
        auto v = m_viewStack[idx];
        if (v && v->getAppId() == appId) {
            bool wasTop = (idx == m_viewStack.size() - 1);
            if (wasTop) {
                closedTop = true;
                popView(true);
            } else {
                v->onHide();
                v->onForceClose();
                m_viewStack.erase(m_viewStack.begin() + idx);
                if (idx < m_focusStack.size()) {
                    if (m_focusStack[idx]) {
                        lv_obj_remove_event_cb(m_focusStack[idx], focusTargetDeleteCb);
                    }
                    m_focusStack.erase(m_focusStack.begin() + idx);
                }
            }
            closedAny = true;
        }
    }

    // 2. Cerrar TODAS las instancias en segundo plano (sin return prematuro si también estaba en stack)
    for (size_t i = m_backgroundViews.size(); i > 0; --i) {
        size_t idx = i - 1;
        auto v = m_backgroundViews[idx];
        if (v && v->getAppId() == appId) {
            v->onForceClose();
            m_backgroundViews.erase(m_backgroundViews.begin() + idx);
            closedAny = true;
        }
    }

    if (closedAny) {
        if (!closedTop) {
            rebuildHeaderRail();
        } else {
            // popView(true) ya llama rebuildHeaderRail(), aseguramos estado al día tras limpiar background
            rebuildHeaderRail();
        }
        if (reopenMenu && !getRunningAppIds().empty()) showRunningAppsMenu();
    }
}

void UIManager::openDashboard() {
#if CBDOS_FEATURE_DASHBOARD
    switchView(std::make_shared<DashboardView>());
#endif
}

void UIManager::openAppDrawer() {
    if (!m_viewStack.empty() && m_viewStack.back() &&
        m_viewStack.back()->getViewName() == "Apps") {
        return;
    }
    auto v = std::make_shared<AppDrawerView>();
    v->setAppId("sys:apps");
    pushView(v);
}

void UIManager::openTableHubKds() {
    AppRegistry::getInstance().open("tablehub_kds");
}

void UIManager::openTableHubTabletop() {
    AppRegistry::getInstance().open("tablehub_tabletop");
}

void UIManager::showNotification(const char* message, uint32_t durationMs) {
    if (!message || !m_rootScreen) return;

    const auto& palette = ThemeEngine::getInstance().getPalette();

    // Toast flotante animado (centrado respecto a m_contentContainer)
    int32_t toastXOffset = m_headerBar.getReservedWidth() / 2;
    lv_obj_t* toast = lv_obj_create(m_rootScreen);
    lv_obj_set_size(toast, LV_PCT(80), LV_SIZE_CONTENT);
    lv_obj_align(toast, LV_ALIGN_BOTTOM_MID, toastXOffset, -20);
    lv_obj_set_style_bg_color(toast, lv_color_hex(palette.panel), 0);
    lv_obj_set_style_border_color(toast, lv_color_hex(palette.primary), 0);
    lv_obj_set_style_border_width(toast, 1, 0);
    lv_obj_set_style_radius(toast, 8, 0);
    lv_obj_set_style_pad_all(toast, 10, 0);

    lv_obj_t* lbl = lv_label_create(toast);
    lv_label_set_text(lbl, message);
    lv_obj_set_style_text_color(lbl, lv_color_hex(palette.textPrimary), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(lbl);

    // Auto-destrucción tras timeout
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, toast);
    lv_anim_set_values(&a, 255, 0);
    lv_anim_set_duration(&a, 300);
    lv_anim_set_delay(&a, durationMs);
    lv_anim_set_exec_cb(&a, [](void* var, int32_t v) {
        lv_obj_set_style_opa(static_cast<lv_obj_t*>(var), (lv_opa_t)v, 0);
    });
    lv_anim_set_completed_cb(&a, [](lv_anim_t* anim) {
        auto* obj = static_cast<lv_obj_t*>(anim->var);
        if (obj && lv_obj_is_valid(obj)) {
            lv_obj_delete(obj);
        }
    });
    lv_anim_start(&a);
}

void UIManager::onThemeChanged(cbdos::theme::ThemeType theme, const cbdos::theme::ThemePalette& palette) {
    if (m_rootScreen && lv_obj_is_valid(m_rootScreen)) {
        lv_obj_set_style_bg_color(m_rootScreen, lv_color_hex(palette.bg), 0);
        lv_obj_set_style_text_color(m_rootScreen, lv_color_hex(palette.textPrimary), 0);
    }
    if (m_contentContainer && lv_obj_is_valid(m_contentContainer)) {
        lv_obj_set_style_text_color(m_contentContainer, lv_color_hex(palette.textPrimary), 0);
        auto currentView = getCurrentView();
        if (currentView && currentView->getViewMode() != ViewMode::Translucent) {
            lv_obj_set_style_bg_color(m_contentContainer, lv_color_hex(palette.bg), 0);
        }
    }

    m_headerBar.onThemeChanged(theme, palette);

    for (auto& view : m_viewStack) {
        if (view) {
            view->onThemeChanged(theme, palette);
        }
    }
}

} // namespace ui
} // namespace cbdos
