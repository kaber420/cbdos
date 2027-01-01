#pragma once

#include "cbdos/IService.hpp"
#include <atomic>
#include <vector>

namespace cbdos {

enum class ServicePolicy : uint8_t {
    Disabled = 0,  ///< Bloqueado: no arranca ni al inicio ni bajo demanda.
    OnDemand = 1,  ///< Se inicia automáticamente al ser requerido por una app/módulo.
    AutoStart = 2  ///< Se inicia automáticamente al arrancar el sistema.
};

struct ServiceEntry {
    IService* service = nullptr;
    ServicePolicy policy = ServicePolicy::OnDemand;
};

/**
 * @brief Gestor central de ciclo de vida y políticas de activación de servicios.
 */
class ServiceManager {
public:
    static ServiceManager& instance();

    bool registerService(IService* service, ServicePolicy defaultPolicy = ServicePolicy::OnDemand);
    void registerDefaultServices();

    /// Inicia todos los servicios configurados como AutoStart.
    void startAutoServices();

    /// Inicia manualmente un servicio (respeta Disabled salvo force=true).
    bool startService(const char* name, bool force = false);

    /// Detiene manualmente un servicio.
    bool stopService(const char* name);

    /**
     * @brief Obtiene un servicio listo para usar.
     * Si está en OnDemand y detenido, lo inicia automáticamente.
     * Si está Disabled o falla al iniciar, retorna nullptr.
     */
    IService* require(const char* name);

    /// Detiene todos los servicios no esenciales que estén corriendo (alivio de presión).
    void stopNonEssentialServices();

    bool setPolicy(const char* name, ServicePolicy policy);
    ServicePolicy getPolicy(const char* name) const;

    const std::vector<ServiceEntry>& getServices() const { return m_services; }

    bool consumeDirty();
    void markDirty();

private:
    ServiceManager() = default;
    ServiceEntry* findEntry(const char* name);
    const ServiceEntry* findEntry(const char* name) const;

    std::vector<ServiceEntry> m_services;
    std::atomic<bool> m_dirty{false};
};

} // namespace cbdos
