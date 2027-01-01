#include "LVGL_Port.h"
#include "DisplayHAL.h"
#include "TouchHAL.h"
#include "hal_usb_hid_host_p4.hpp"
#include "cbdos/ui.hpp"
#include "cbdos/lua_bridge.hpp"
#include "misc/cache/instance/lv_image_cache.h"
#include <esp_log.h>
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <esp_cache.h>
#include <esp_timer.h>

static const char *TAG = "LVGL_Port";

static uint32_t lvgl_tick_cb(void) {
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

LVGL_Port::LVGL_Port() {}
LVGL_Port::~LVGL_Port() {
    running = false;
    if (lvglMux) {
        vSemaphoreDelete(lvglMux);
        lvglMux = nullptr;
    }
    if (vsyncSem) {
        vSemaphoreDelete(vsyncSem);
        vsyncSem = nullptr;
    }
    if (lvRenderBuf) {
        free(lvRenderBuf);
        lvRenderBuf = nullptr;
    }
}

bool LVGL_Port::lock(uint32_t timeout_ms) {
    if (!lvglMux) return true;
    TickType_t ticks = (timeout_ms == portMAX_DELAY) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    return xSemaphoreTake(lvglMux, ticks) == pdTRUE;
}

void LVGL_Port::unlock() {
    if (lvglMux) {
        xSemaphoreGive(lvglMux);
    }
}

void LVGL_Port::setOrientation(cbdos::display::Orientation orientation) {
    if (!display) return;
    currentOrientation = orientation;
    lv_display_rotation_t lv_rot = LV_DISPLAY_ROTATION_0;
    switch (orientation) {
        case cbdos::display::Orientation::Landscape:
            lv_rot = LV_DISPLAY_ROTATION_90;
            break;
        case cbdos::display::Orientation::PortraitInverted:
            lv_rot = LV_DISPLAY_ROTATION_180;
            break;
        case cbdos::display::Orientation::LandscapeInverted:
            lv_rot = LV_DISPLAY_ROTATION_270;
            break;
        case cbdos::display::Orientation::Portrait:
        default:
            lv_rot = LV_DISPLAY_ROTATION_0;
            break;
    }
    lv_display_set_rotation(display, lv_rot);
    lv_obj_t* scr = lv_screen_active();
    if (scr && lv_obj_is_valid(scr)) {
        lv_obj_invalidate(scr);
    }
}

IRAM_ATTR bool LVGL_Port::onFrameBufComplete(esp_lcd_panel_handle_t panel, esp_lcd_dpi_panel_event_data_t* edata, void* user_ctx) {
    (void)panel;
    (void)edata;
    LVGL_Port* self = static_cast<LVGL_Port*>(user_ctx);
    BaseType_t woken = pdFALSE;
    if (self && self->vsyncSem) {
        xSemaphoreGiveFromISR(self->vsyncSem, &woken);
    }
    return woken == pdTRUE;
}

void LVGL_Port::flushCallback(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
    (void)area;
    if (!LuaBridge::isUIPaused()) {
        esp_lcd_panel_handle_t panel_handle = DisplayHAL::getInstance().getPanelHandle();
        if (panel_handle) {
            int w = DisplayHAL::getInstance().getWidth();
            int h = DisplayHAL::getInstance().getHeight();
            size_t fb_bytes = (size_t)w * h * sizeof(uint16_t);

            LVGL_Port& self = LVGL_Port::getInstance();
            lv_display_rotation_t rot = lv_display_get_rotation(disp);

            if (self.usingDirectDpiFbs && rot == LV_DISPLAY_ROTATION_0) {
                if (!lv_display_flush_is_last(disp)) {
                    lv_display_flush_ready(disp);
                    return;
                }
                if (self.vsyncSem) {
                    xSemaphoreTake(self.vsyncSem, 0);
                }
                // px_map ya es fb0 o fb1: esp_lcd_panel_draw_bitmap hace cache msync y conmuta sin memcpy
                esp_lcd_panel_draw_bitmap(panel_handle, 0, 0, w, h, px_map);
            } else {
                if (self.vsyncSem) {
                    xSemaphoreTake(self.vsyncSem, 0);
                }
                self.activeDpiFb = (self.activeDpiFb == 0) ? 1 : 0;
                uint8_t* target_fb = (uint8_t*)DisplayHAL::getInstance().getFrameBuffer(self.activeDpiFb);

                if (!target_fb) {
                    target_fb = px_map;
                } else if (rot == LV_DISPLAY_ROTATION_0) {
                    memcpy(target_fb, px_map, fb_bytes);
                } else {
                    int32_t src_w = (rot == LV_DISPLAY_ROTATION_90 || rot == LV_DISPLAY_ROTATION_270) ? h : w;
                    int32_t src_h = (rot == LV_DISPLAY_ROTATION_90 || rot == LV_DISPLAY_ROTATION_270) ? w : h;
                    lv_draw_rotate(px_map, target_fb, src_w, src_h,
                                   (uint32_t)src_w * sizeof(uint16_t),
                                   (uint32_t)w * sizeof(uint16_t),
                                   rot, LV_COLOR_FORMAT_RGB565);
                }

                esp_cache_msync(target_fb, fb_bytes, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
                esp_lcd_panel_draw_bitmap(panel_handle, 0, 0, w, h, target_fb);
            }

            // Esperar a que el controlador DPI complete el intercambio en VSYNC antes de liberar el buffer
            if (self.vsyncSem) {
                xSemaphoreTake(self.vsyncSem, pdMS_TO_TICKS(50));
            }
        }
    }
    lv_display_flush_ready(disp);
}

void LVGL_Port::touchReadCallback(lv_indev_t* indev, lv_indev_data_t* data) {
    if (LuaBridge::isUIPaused()) {
        data->state = LV_INDEV_STATE_RELEASED;
        return;
    }

    uint16_t x = 0;
    uint16_t y = 0;
    bool pressed = false;

    if (TouchHAL::getInstance().read(&x, &y, &pressed)) {
        if (pressed) {
            data->point.x = x;
            data->point.y = y;
            data->state = LV_INDEV_STATE_PRESSED;
        } else {
            data->state = LV_INDEV_STATE_RELEASED;
        }
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

void LVGL_Port::keyboardReadCallback(lv_indev_t* indev, lv_indev_data_t* data) {
    QueueHandle_t q = cbdos::bsp::getUsbKeyboardQueue();
    static cbdos::bsp::KeyboardEvent lastEvent = {0, false};
    cbdos::bsp::KeyboardEvent ev;

    if (q && xQueueReceive(q, &ev, 0) == pdTRUE) {
        lastEvent = ev;
        data->key = ev.key;
        data->state = ev.pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    } else {
        data->key = lastEvent.key;
        data->state = lastEvent.pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    }
}

void LVGL_Port::lvglTask(void* arg) {
    LVGL_Port* self = static_cast<LVGL_Port*>(arg);
    ESP_LOGI(TAG, "Tarea LVGL 9 iniciada en Core %d", xPortGetCoreID());

    while (self->running) {
        if (LuaBridge::isUIPaused()) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        uint32_t next_ms = 10;
        if (self->lock(10)) {
            next_ms = lv_timer_handler();
            cbdos::ui::update();
            self->unlock();
        }
        if (next_ms < 5) next_ms = 5;
        if (next_ms > 16) next_ms = 16;
        vTaskDelay(pdMS_TO_TICKS(next_ms));
    }
    vTaskDelete(NULL);
}

esp_err_t LVGL_Port::init(int h_res, int v_res) {
    width = h_res;
    height = v_res;

    ESP_LOGI(TAG, "=== Inicializando LVGL 9.5 Port para ESP32-P4 ===");

    // 1. Crear Mutex de sincronización
    lvglMux = xSemaphoreCreateRecursiveMutex();
    if (!lvglMux) {
        ESP_LOGE(TAG, "No se pudo crear el mutex de LVGL");
        return ESP_ERR_NO_MEM;
    }

    // 2. Inicializar el Core de LVGL 9, Caché de Imágenes en PSRAM y Tick Timer
    lv_init();
    lv_tick_set_cb(lvgl_tick_cb);
    lv_image_cache_resize(8 * 1024 * 1024, true);
    ESP_LOGI(TAG, "Caché de imágenes LVGL 9 configurado a 8 MB (activado: %s)",
             lv_image_cache_is_enabled() ? "SÍ" : "NO");

    // 3. Configurar doble buffer directo sobre los framebuffers DPI (sin memcpy de 1.2 MB)
    size_t buffer_size_bytes = width * height * sizeof(lv_color16_t);
    void* fb0 = DisplayHAL::getInstance().getFrameBuffer(0);
    void* fb1 = DisplayHAL::getInstance().getFrameBuffer(1);

    vsyncSem = xSemaphoreCreateBinary();
    esp_lcd_panel_handle_t panel_handle = DisplayHAL::getInstance().getPanelHandle();
    if (panel_handle && vsyncSem) {
        esp_lcd_dpi_panel_event_callbacks_t cbs = {};
        cbs.on_frame_buf_complete = onFrameBufComplete;
        if (esp_lcd_dpi_panel_register_event_callbacks(panel_handle, &cbs, this) == ESP_OK) {
            ESP_LOGI(TAG, "Callback VSYNC (on_frame_buf_complete) registrado en panel DPI");
        }
    }

    display = lv_display_create(width, height);
    if (!display) {
        ESP_LOGE(TAG, "Error creando display LVGL 9");
        return ESP_FAIL;
    }

    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);

    if (fb0 && fb1) {
        usingDirectDpiFbs = true;
        lv_display_set_buffers(display, fb0, fb1, buffer_size_bytes, LV_DISPLAY_RENDER_MODE_DIRECT);
        ESP_LOGI(TAG, "LVGL 9 usando doble buffer DPI DIRECT: fb0=%p, fb1=%p (%u KB c/u)",
                 fb0, fb1, (unsigned)(buffer_size_bytes / 1024));
    } else {
        usingDirectDpiFbs = false;
        lvRenderBuf = heap_caps_aligned_alloc(64, buffer_size_bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!lvRenderBuf) {
            ESP_LOGE(TAG, "Error: No hay suficiente PSRAM para lvRenderBuf");
            return ESP_ERR_NO_MEM;
        }
        memset(lvRenderBuf, 0, buffer_size_bytes);
        activeDpiFb = 0;
        lv_display_set_buffers(display, lvRenderBuf, NULL, buffer_size_bytes, LV_DISPLAY_RENDER_MODE_FULL);
        ESP_LOGI(TAG, "Búfer de renderizado LVGL fallback en PSRAM: %p (%u KB)",
                 lvRenderBuf, (unsigned)(buffer_size_bytes / 1024));
    }

    lv_display_set_flush_cb(display, flushCallback);

    // 5. Crear e Inicializar Dispositivo de Entrada Táctil
    indev = lv_indev_create();
    if (indev) {
        lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(indev, touchReadCallback);
        lv_indev_set_display(indev, display);
    }

    // 5.1. Crear e Inicializar Dispositivo de Entrada de Teclado Físico
    kbIndev = lv_indev_create();
    if (kbIndev) {
        lv_indev_set_type(kbIndev, LV_INDEV_TYPE_KEYPAD);
        lv_indev_set_read_cb(kbIndev, keyboardReadCallback);
        lv_indev_set_display(kbIndev, display);

        // Crear grupo global por defecto de LVGL para navegación por foco y teclas
        defaultGroup = lv_group_create();
        lv_group_set_default(defaultGroup);
        lv_indev_set_group(kbIndev, defaultGroup);
        ESP_LOGI(TAG, "Dispositivo de entrada KEYPAD y grupo de navegación creados con éxito");
    }

    // 6. Lanzar Tarea FreeRTOS para el loop de LVGL
    running = true;
    BaseType_t res = xTaskCreatePinnedToCore(
        lvglTask,
        "lvgl_task",
        32 * 1024,
        this,
        5,
        &taskHandle,
        1 // Pin to Core 1
    );

    if (res != pdPASS) {
        ESP_LOGE(TAG, "Fallo al crear tarea FreeRTOS de LVGL");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "LVGL 9.5 Port inicializado exitosamente!");
    return ESP_OK;
}
