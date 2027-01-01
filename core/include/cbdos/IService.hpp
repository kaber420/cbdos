#pragma once

namespace cbdos {

/**
 * @brief Interfaz base para daemons y servicios gestionados por ServiceManager.
 */
class IService {
public:
    virtual ~IService() = default;

    /// Nombre único del servicio (ej. "ble_shield", "kerberos").
    virtual const char* name() const = 0;

    /// Indica si el servicio se encuentra activo actualmente.
    virtual bool isRunning() const = 0;

    /// Inicia el servicio. Retorna true si quedó activo.
    virtual bool start() = 0;

    /// Detiene el servicio de forma limpia.
    virtual void stop() = 0;

    /// Los servicios esenciales no se detienen automáticamente ante presión de memoria.
    virtual bool isEssential() const { return false; }

    /// Hook opcional para registrar bindings Lua propios del servicio.
    virtual void registerLuaBindings(void* luaState) { (void)luaState; }
};

} // namespace cbdos
