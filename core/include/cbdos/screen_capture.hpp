#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cbdos {
namespace capture {

// Backend de compresión provisto por el BSP (ej. encoder JPEG por hardware del ESP32-P4).
class IScreenEncoder {
public:
    virtual ~IScreenEncoder() = default;
    // Comprime un frame RGB565 (little-endian, strideBytes por fila) al buffer 'out'.
    virtual bool encodeRgb565(const uint8_t* pixels, uint32_t width, uint32_t height,
                              uint32_t strideBytes, uint8_t quality,
                              std::vector<uint8_t>& out) = 0;
    virtual const char* extension() const = 0; // ej. "jpg"
};

void setEncoder(IScreenEncoder* encoder);
bool hasEncoder();

// Solicita una captura asíncrona (hilo propio, fuera del hilo LVGL).
// Devuelve false si no hay encoder o ya hay una captura en curso.
// El resultado (ruta guardada o error) se informa vía NotificationCenter.
bool requestScreenshot();
bool isBusy();

// Grabación de pantalla (MJPEG/AVI) para demos. Usa el encoder HW del BSP.
bool startRecording(uint8_t fps = 6, uint8_t quality = 70);
bool stopRecording();
bool isRecording();
std::string currentRecordingPath();
bool consumeStateDirty();

// Captura un frame actual como JPEG (para webcam/streaming). Thread-safe con el hilo LVGL.
bool captureJpegFrame(std::vector<uint8_t>& out, uint8_t quality = 70, uint16_t* outW = nullptr, uint16_t* outH = nullptr);

// Botón flotante de captura (capa superior de LVGL, excluido de las capturas).
void setFloatingButtonEnabled(bool enabled); // persiste la preferencia
bool isFloatingButtonEnabled();
void setFloatingButtonEnabledFromUi(bool enabled); // Igual, pero desde el hilo LVGL (lock ya tomado)

} // namespace capture
} // namespace cbdos
