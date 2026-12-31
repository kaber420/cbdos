#include "cbdos/camera.hpp"
#include "cbdos_device_tree.h"
#include "TouchHAL.h"

#include <cstring>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/time.h>
#include <unistd.h>
#include <vector>

#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <driver/jpeg_encode.h>
#include <esp_log.h>
#include <esp_timer.h>
#include <esp_video_device.h>
#include <esp_video_init.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <linux/videodev2.h>

namespace {

static const char* TAG = "CameraHAL_P4";
static constexpr int MAX_V4L2_BUFS = 2;

struct SensorProbeEntry {
    const char* name;
    uint8_t sccbAddr;
    uint16_t regHi;
    uint16_t regLo;
    uint16_t expectedId;
};

static constexpr SensorProbeEntry kKnownSensors[] = {
    { "OV02C10", 0x36, 0x300A, 0x300B, 0x5602 },
    { "OV5647",  0x36, 0x300A, 0x300B, 0x5647 },
    { "SC202CS", 0x36, 0x3107, 0x3108, 0xEB52 },
    { "SC2336",  0x30, 0x3107, 0x3108, 0xCB3A },
};

static cbdos::camera::PixelFormat fromV4l2Fmt(uint32_t pixfmt) {
    switch (pixfmt) {
        case V4L2_PIX_FMT_RGB565: return cbdos::camera::PixelFormat::RGB565;
        case V4L2_PIX_FMT_YUV420: return cbdos::camera::PixelFormat::YUV420;
        case V4L2_PIX_FMT_JPEG:   return cbdos::camera::PixelFormat::JPEG;
        default:                  return cbdos::camera::PixelFormat::Unknown;
    }
}

static uint32_t toV4l2Fmt(cbdos::camera::PixelFormat fmt) {
    switch (fmt) {
        case cbdos::camera::PixelFormat::YUV420: return V4L2_PIX_FMT_YUV420;
        case cbdos::camera::PixelFormat::JPEG:   return V4L2_PIX_FMT_JPEG;
        case cbdos::camera::PixelFormat::RGB565:
        default:                                 return V4L2_PIX_FMT_RGB565;
    }
}

class P4CameraProvider final : public cbdos::camera::ICameraProvider {
public:
    bool isHardwareDeclared() const override {
        return cbdos::board::camera::HAS_CAMERA;
    }

    std::vector<uint8_t> scanI2cBus() override {
        std::vector<uint8_t> found;
        if (!cbdos::board::camera::HAS_CAMERA) return found;

        i2c_master_bus_handle_t bus = TouchHAL::getInstance().getI2cBusHandle();
        if (!bus) {
            ESP_LOGW(TAG, "Bus I2C no inicializado (TouchHAL)");
            return found;
        }

        for (uint8_t addr = 0x08; addr <= 0x77; ++addr) {
            if (i2c_master_probe(bus, addr, 25) == ESP_OK) {
                found.push_back(addr);
            }
        }
        return found;
    }

    bool probeSensor(cbdos::camera::CameraSensorInfo& outInfo) override {
        outInfo = cbdos::camera::CameraSensorInfo{};
        if (!cbdos::board::camera::HAS_CAMERA) return false;

        i2c_master_bus_handle_t bus = TouchHAL::getInstance().getI2cBusHandle();
        if (!bus) {
            ESP_LOGW(TAG, "Bus I2C no inicializado (TouchHAL)");
            return false;
        }

        // Probar direcciones unicas con wake_probe (hasta 10 x 50 ms para sensores con despertar lento como OV02C10)
        const uint8_t candidateAddrs[] = { 0x36, 0x30 };
        for (uint8_t addr : candidateAddrs) {
            if (i2c_master_probe(bus, addr, 50) != ESP_OK) {
                continue;
            }

            i2c_master_dev_handle_t dev = nullptr;
            i2c_device_config_t devCfg = {};
            devCfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
            devCfg.device_address = addr;
            devCfg.scl_speed_hz = cbdos::board::camera::SCCB_FREQ;
            if (i2c_master_bus_add_device(bus, &devCfg, &dev) != ESP_OK) {
                continue;
            }

            for (int attempt = 1; attempt <= 10; ++attempt) {
                for (const auto& entry : kKnownSensors) {
                    if (entry.sccbAddr != addr) continue;
                    uint8_t regHi[2] = { static_cast<uint8_t>(entry.regHi >> 8), static_cast<uint8_t>(entry.regHi & 0xFF) };
                    uint8_t regLo[2] = { static_cast<uint8_t>(entry.regLo >> 8), static_cast<uint8_t>(entry.regLo & 0xFF) };
                    uint8_t hi = 0;
                    uint8_t lo = 0;

                    esp_err_t e1 = i2c_master_transmit_receive(dev, regHi, 2, &hi, 1, 100);
                    esp_err_t e2 = i2c_master_transmit_receive(dev, regLo, 2, &lo, 1, 100);
                    if (e1 == ESP_OK && e2 == ESP_OK) {
                        uint16_t chipId = static_cast<uint16_t>((static_cast<uint16_t>(hi) << 8) | lo);
                        if (chipId == entry.expectedId) {
                            outInfo.detected = true;
                            outInfo.name = entry.name;
                            outInfo.sccbAddr = addr;
                            outInfo.chipId = chipId;
                            ESP_LOGI(TAG, "Sensor detectado: %s (addr=0x%02X, id=0x%04X, intento %d)",
                                     entry.name, addr, chipId, attempt);
                            i2c_master_bus_rm_device(dev);
                            return true;
                        }
                    }
                }
                vTaskDelay(pdMS_TO_TICKS(50));
            }

            i2c_master_bus_rm_device(dev);
        }

        ESP_LOGW(TAG, "Ningun sensor MIPI-CSI conocido respondio en I2C");
        return false;
    }

    bool openStream(cbdos::camera::PixelFormat preferredFormat, cbdos::camera::CameraSensorInfo& outInfo) override {
        if (m_streamOpen) {
            outInfo = m_activeInfo;
            return true;
        }
        if (!probeSensor(outInfo)) {
            return false;
        }

        i2c_master_bus_handle_t bus = TouchHAL::getInstance().getI2cBusHandle();
        if (!bus) {
            ESP_LOGE(TAG, "Bus I2C nulo al abrir stream");
            return false;
        }

        if (!m_videoInited) {
            esp_video_init_csi_config_t csi = {};
            csi.sccb_config.init_sccb = false;
            csi.sccb_config.i2c_handle = bus;
            csi.sccb_config.freq = cbdos::board::camera::SCCB_FREQ;
            csi.reset_pin = static_cast<gpio_num_t>(cbdos::board::camera::PIN_RESET);
            csi.pwdn_pin = static_cast<gpio_num_t>(cbdos::board::camera::PIN_PWDN);

            esp_video_init_config_t vc = {};
            vc.csi = &csi;

            esp_err_t err = esp_video_init(&vc);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "esp_video_init fallo: %s", esp_err_to_name(err));
                return false;
            }
            m_videoInited = true;
        }

        m_fd = open(ESP_VIDEO_MIPI_CSI_DEVICE_NAME, O_RDONLY);
        if (m_fd < 0) {
            ESP_LOGE(TAG, "No se pudo abrir %s", ESP_VIDEO_MIPI_CSI_DEVICE_NAME);
            return false;
        }

        struct v4l2_capability cap = {};
        if (ioctl(m_fd, VIDIOC_QUERYCAP, &cap) == 0 && cap.card[0] != '\0') {
            outInfo.name = reinterpret_cast<const char*>(cap.card);
        }

        struct v4l2_format fmt = {};
        fmt.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        if (ioctl(m_fd, VIDIOC_G_FMT, &fmt) != 0) {
            ESP_LOGE(TAG, "VIDIOC_G_FMT fallo");
            closeStream();
            return false;
        }

        fmt.fmt.pix.pixelformat = toV4l2Fmt(preferredFormat);
        if (ioctl(m_fd, VIDIOC_S_FMT, &fmt) != 0) {
            ESP_LOGW(TAG, "VIDIOC_S_FMT rechazado para %s; usando formato nativo del driver",
                     cbdos::camera::pixelFormatName(preferredFormat));
            if (ioctl(m_fd, VIDIOC_G_FMT, &fmt) != 0) {
                closeStream();
                return false;
            }
        }

        m_width = static_cast<uint16_t>(fmt.fmt.pix.width);
        m_height = static_cast<uint16_t>(fmt.fmt.pix.height);
        m_pixFmt = fromV4l2Fmt(fmt.fmt.pix.pixelformat);
        outInfo.nativeWidth = m_width;
        outInfo.nativeHeight = m_height;
        outInfo.fps = 30;

        struct v4l2_requestbuffers req = {};
        req.count = MAX_V4L2_BUFS;
        req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        req.memory = V4L2_MEMORY_MMAP;
        if (ioctl(m_fd, VIDIOC_REQBUFS, &req) != 0 || req.count == 0) {
            ESP_LOGE(TAG, "VIDIOC_REQBUFS fallo");
            closeStream();
            return false;
        }
        m_numBufs = (req.count > MAX_V4L2_BUFS) ? MAX_V4L2_BUFS : static_cast<int>(req.count);

        for (int i = 0; i < m_numBufs; ++i) {
            struct v4l2_buffer buf = {};
            buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
            buf.memory = V4L2_MEMORY_MMAP;
            buf.index = static_cast<uint32_t>(i);
            if (ioctl(m_fd, VIDIOC_QUERYBUF, &buf) != 0) {
                ESP_LOGE(TAG, "VIDIOC_QUERYBUF[%d] fallo", i);
                closeStream();
                return false;
            }

            void* mapped = mmap(nullptr, buf.length, PROT_READ | PROT_WRITE, MAP_SHARED, m_fd, buf.m.offset);
            if (mapped == MAP_FAILED) {
                ESP_LOGE(TAG, "mmap[%d] fallo", i);
                closeStream();
                return false;
            }
            m_bufs[i] = static_cast<uint8_t*>(mapped);
            m_bufLens[i] = buf.length;

            if (ioctl(m_fd, VIDIOC_QBUF, &buf) != 0) {
                ESP_LOGE(TAG, "VIDIOC_QBUF[%d] fallo", i);
                closeStream();
                return false;
            }
        }

        int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        if (ioctl(m_fd, VIDIOC_STREAMON, &type) != 0) {
            ESP_LOGE(TAG, "VIDIOC_STREAMON fallo");
            closeStream();
            return false;
        }

        m_activeInfo = outInfo;
        m_streamOpen = true;
        ESP_LOGI(TAG, "Stream CSI abierto: %s %ux%u fmt=%s bufs=%d",
                 m_activeInfo.name.c_str(), m_width, m_height,
                 cbdos::camera::pixelFormatName(m_pixFmt), m_numBufs);
        return true;
    }

    void closeStream() override {
        if (m_fd >= 0) {
            if (m_streamOpen) {
                int type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
                ioctl(m_fd, VIDIOC_STREAMOFF, &type);
            }

            for (int i = 0; i < MAX_V4L2_BUFS; ++i) {
                if (m_bufs[i]) {
                    std::memset(m_bufs[i], 0, m_bufLens[i]);
                    munmap(m_bufs[i], m_bufLens[i]);
                    m_bufs[i] = nullptr;
                    m_bufLens[i] = 0;
                }
            }

            struct v4l2_requestbuffers req = {};
            req.count = 0;
            req.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
            req.memory = V4L2_MEMORY_MMAP;
            ioctl(m_fd, VIDIOC_REQBUFS, &req);

            close(m_fd);
            m_fd = -1;
        }
        if (m_jpegEnc) {
            jpeg_del_encoder_engine(m_jpegEnc);
            m_jpegEnc = nullptr;
        }
        m_numBufs = 0;
        m_width = 0;
        m_height = 0;
        m_pixFmt = cbdos::camera::PixelFormat::Unknown;
        m_streamOpen = false;
        ESP_LOGI(TAG, "Stream CSI cerrado y buffers limpiados");
    }

    bool captureFrame(cbdos::camera::CameraFrame& outFrame, uint32_t timeoutMs) override {
        outFrame = cbdos::camera::CameraFrame{};
        if (!m_streamOpen || m_fd < 0) return false;

        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(m_fd, &fds);

        struct timeval tv = {};
        tv.tv_sec = static_cast<time_t>(timeoutMs / 1000);
        tv.tv_usec = static_cast<suseconds_t>((timeoutMs % 1000) * 1000);

        int sel = select(m_fd + 1, &fds, nullptr, nullptr, &tv);
        if (sel <= 0) {
            return false;
        }

        struct v4l2_buffer buf = {};
        buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
        buf.memory = V4L2_MEMORY_MMAP;
        if (ioctl(m_fd, VIDIOC_DQBUF, &buf) != 0) {
            return false;
        }

        if (buf.index >= static_cast<uint32_t>(m_numBufs) || !m_bufs[buf.index]) {
            ioctl(m_fd, VIDIOC_QBUF, &buf);
            return false;
        }

        outFrame.data = m_bufs[buf.index];
        outFrame.size = (buf.bytesused > 0) ? buf.bytesused : m_bufLens[buf.index];
        outFrame.width = m_width;
        outFrame.height = m_height;
        outFrame.format = m_pixFmt;
        outFrame.timestampUs = static_cast<uint64_t>(esp_timer_get_time());
        outFrame.driverIndex = static_cast<int32_t>(buf.index);
        return true;
    }

    void releaseFrame(cbdos::camera::CameraFrame& frame) override {
        if (m_fd >= 0 && frame.driverIndex >= 0 && frame.driverIndex < m_numBufs) {
            struct v4l2_buffer buf = {};
            buf.type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
            buf.memory = V4L2_MEMORY_MMAP;
            buf.index = static_cast<uint32_t>(frame.driverIndex);
            ioctl(m_fd, VIDIOC_QBUF, &buf);
        }
        frame.data = nullptr;
        frame.size = 0;
        frame.driverIndex = -1;
    }

    bool encodeJpeg(const cbdos::camera::CameraFrame& frame, std::vector<uint8_t>& outJpeg, uint8_t quality) override {
        outJpeg.clear();
        if (!frame.data || frame.size == 0 || frame.format != cbdos::camera::PixelFormat::RGB565) {
            return false;
        }

        if (!m_jpegEnc) {
            jpeg_encode_engine_cfg_t engCfg = {};
            engCfg.intr_priority = 0;
            engCfg.timeout_ms = 200;
            esp_err_t err = jpeg_new_encoder_engine(&engCfg, &m_jpegEnc);
            if (err != ESP_OK || !m_jpegEnc) {
                ESP_LOGE(TAG, "jpeg_new_encoder_engine fallo: %s", esp_err_to_name(err));
                return false;
            }
        }

        size_t reqOutCap = (frame.size / 2 > 256u * 1024u) ? (frame.size / 2) : (256u * 1024u);
        size_t actualOutCap = 0;
        jpeg_encode_memory_alloc_cfg_t outMemCfg = {};
        outMemCfg.buffer_direction = JPEG_ENC_ALLOC_OUTPUT_BUFFER;
        uint8_t* outBuf = static_cast<uint8_t*>(jpeg_alloc_encoder_mem(reqOutCap, &outMemCfg, &actualOutCap));
        if (!outBuf || actualOutCap == 0) {
            ESP_LOGE(TAG, "jpeg_alloc_encoder_mem fallo");
            return false;
        }

        jpeg_encode_cfg_t cfg = {};
        cfg.src_type = JPEG_ENCODE_IN_FORMAT_RGB565;
        cfg.sub_sample = JPEG_DOWN_SAMPLING_YUV422;
        cfg.image_quality = (quality < 1) ? 1 : ((quality > 100) ? 100 : quality);
        cfg.width = frame.width;
        cfg.height = frame.height;

        uint32_t outLen = 0;
        esp_err_t err = jpeg_encoder_process(m_jpegEnc, &cfg, frame.data, frame.size, outBuf, actualOutCap, &outLen);
        bool ok = (err == ESP_OK && outLen > 0);
        if (ok) {
            outJpeg.assign(outBuf, outBuf + outLen);
            ESP_LOGI(TAG, "JPEG HW codificado: %ux%u q=%u bytes=%u",
                     frame.width, frame.height, cfg.image_quality, static_cast<unsigned>(outLen));
        } else {
            ESP_LOGE(TAG, "jpeg_encoder_process fallo: %s", esp_err_to_name(err));
        }

        std::memset(outBuf, 0, actualOutCap);
        free(outBuf);
        return ok;
    }

    bool isStreamOpen() const override {
        return m_streamOpen;
    }

private:
    bool m_videoInited = false;
    bool m_streamOpen = false;
    int m_fd = -1;
    int m_numBufs = 0;
    jpeg_encoder_handle_t m_jpegEnc = nullptr;
    uint8_t* m_bufs[MAX_V4L2_BUFS] = { nullptr, nullptr };
    size_t m_bufLens[MAX_V4L2_BUFS] = { 0, 0 };
    uint16_t m_width = 0;
    uint16_t m_height = 0;
    cbdos::camera::PixelFormat m_pixFmt = cbdos::camera::PixelFormat::Unknown;
    cbdos::camera::CameraSensorInfo m_activeInfo;
};

static P4CameraProvider s_cameraProvider;

} // namespace

namespace cbdos {
namespace bsp {

void initCameraBackendP4() {
    cbdos::camera::setCameraProvider(&s_cameraProvider);
    ESP_LOGI(TAG, "CameraBackend P4 registrado (HAS_CAMERA=%s, bus=%s, i2c=%d)",
             cbdos::board::camera::HAS_CAMERA ? "true" : "false",
             cbdos::board::camera::BUS,
             cbdos::board::camera::I2C_PORT);
}

} // namespace bsp
} // namespace cbdos
