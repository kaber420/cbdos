#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "cbdos/http.hpp"
#include "cbdos/rtos.hpp"

namespace cbdos {
namespace network {

struct SavedRequestInfo {
    std::string name;
    std::string filename;
    http::HttpRequest request;
};

struct EnvVar {
    std::string key;
    std::string value;
};

struct HistoryEntry {
    http::HttpRequest request;
    int statusCode = 0;
    uint32_t rttMs = 0;
    bool success = false;
    std::string errorMessage;
};

class RestProberService {
public:
    static RestProberService& getInstance();

    RestProberService(const RestProberService&) = delete;
    RestProberService& operator=(const RestProberService&) = delete;

    // Ejecuta una petición HTTP en segundo plano en Core 0.
    // Si retorna false, no se invoca onComplete; el detalle queda en getLastResponse().
    bool sendRequestAsync(const http::HttpRequest& request,
                          std::function<void(const http::HttpResponse&)> onComplete = nullptr);

    // Estado del servicio
    bool isBusy() const { return m_busy.load(std::memory_order_acquire); }
    http::HttpResponse getLastResponse() const;
    http::HttpRequest getLastRequest() const;

    // Historial de sesión (últimas 10 peticiones, la más reciente primero)
    std::vector<HistoryEntry> getHistory() const;
    void clearHistory();

    // Variables de entorno ({{clave}})
    std::vector<EnvVar> listEnvVars();
    bool setEnvVar(const std::string& key, const std::string& value);
    bool deleteEnvVar(const std::string& key);
    std::string resolveVariables(const std::string& input, int* unresolvedCount = nullptr);

    // Utilidades de red y formato
    std::string getDetectedGatewayIp() const;
    std::string getDetectedSubnetPrefix() const;
    static bool formatJsonPretty(const std::string& raw, std::string& outPretty, std::string& outError);
    static std::string encodeBase64(const std::string& input);

    // Gestión de Colecciones / Peticiones Guardadas (cbdos::storage)
    bool saveRequest(const std::string& name, const http::HttpRequest& req);
    bool loadRequest(const std::string& filename, http::HttpRequest& outReq);
    std::vector<SavedRequestInfo> listSavedRequests();
    bool deleteRequest(const std::string& filename);

    // Presets integrados para diagnóstico e IoT
    std::vector<SavedRequestInfo> getBuiltinPresets() const;

private:
    static constexpr size_t kMaxHistoryEntries = 10;

    RestProberService();
    ~RestProberService();

    static void taskWorker(void* param);
    void runWorker();

    std::string getStorageDirectory();
    std::string getEnvVarsPath();
    bool saveEnvVars(const std::vector<EnvVar>& vars);

    cbdos::rtos::MutexHandle m_mutex{nullptr};
    std::atomic<bool> m_busy{false};

    http::HttpRequest m_activeRequest;
    http::HttpResponse m_lastResponse;
    std::vector<HistoryEntry> m_history;
    std::function<void(const http::HttpResponse&)> m_onComplete;
};

} // namespace network
} // namespace cbdos
