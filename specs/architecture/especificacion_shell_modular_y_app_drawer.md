# Especificación Técnica: Shell Modular (`ShellLayoutManager`, `AppDrawerView` y Rail Dinámico)

**Proyecto:** CBDos (Core UI)  
**Versión:** 1.0  
**Fecha:** Diciembre 2026  
**Estado:** Implementada  
**Relación:** Complementa [`especificacion_sidebar_y_topbar_adaptativa.md`](file:///home/kaber420/Documentos/proyectos/cbdos/specs/architecture/especificacion_sidebar_y_topbar_adaptativa.md)

---

## 1. Objetivo

Desacoplar completamente el escritorio, el catálogo completo de aplicaciones y el rail lateral para que CBDos opere como un **sistema operativo modular y configurable para múltiples usos**, sin listas hardcodeadas en el código UI y **sin depender de NVS** para la composición de pantallas.

---

## 2. Esquema de Configuración en Filesystem (`/spiffs/shell_layout.json`)

El gestor [`ShellLayoutManager`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/ShellLayoutManager.hpp) usa la abstracción agnóstica `cbdos::storage` y `cJSON` (incluido en `core/`) para cargar y guardar:

```json
{
  "version": 1,
  "dashboard": ["files", "terminal", "browser", "utilities", "radio", "config"],
  "rail": ["sys:home", "sys:apps", "sys:settings"]
}
```

- **`dashboard`**: IDs de aplicaciones registradas en `AppRegistry` que se muestran en el escritorio principal.
- **`rail`**: Entradas del rail lateral, pudiendo mezclar acciones del sistema (`"sys:home"`, `"sys:apps"`, `"sys:settings"`) o cualquier `app_id` de `AppRegistry` (nativas C++, `.luapp` o cartuchos).
- Si `/spiffs/shell_layout.json` no existe o es inválido, se aplican los defaults limpios en memoria sin bloquear el arranque.

---

## 3. Componentes

### 3.1 `AppDrawerView` (Menú de Apps Paginado tipo Android)
- Ubicación: [`AppDrawerView.hpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/AppDrawerView.hpp) / [`AppDrawerView.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/AppDrawerView.cpp).
- **Paginado horizontal nativo LVGL v9** (`LV_DIR_HOR`, `LV_SCROLL_SNAP_CENTER`, `LV_OBJ_FLAG_SCROLL_ONE`) con indicadores inferiores clicables (puntitos).
- Calcula dinámicamente `cols × rows` por página a partir del espacio disponible y las métricas proporcionales de [`UiMetrics.hpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/UiMetrics.hpp) (`appGridIconSize()`, `appGridItemWidth()`, `appGridIconRadius()`, `appGridGlyphSize()`, `appGridGap()`), evitando mostrar todas las apps apretadas a la vez.
- Tarjetas limpias (sin sombras pesadas, borde sutil `LV_OPA_30`) con un punto indicador de acento en las que están fijadas en el Dashboard.
- **Pulsación larga** abre un menú contextual ligero en `lv_layer_top()` para:
  - Añadir / Quitar del Dashboard.
  - Añadir / Quitar de la Barra Lateral.

### 3.2 `DashboardView` (Escritorio Limpio)
- Muestra únicamente las apps configuradas en `"dashboard"` (ordenadas según el JSON) usando las mismas métricas proporcionales de `UiMetrics`.
- En modo `TopBar` (o si el Dashboard queda vacío), incluye una tarjeta de acceso directo **"Apps"** que abre `AppDrawerView`.
- **Pulsación larga** permite quitar la app del Dashboard o añadirla/quitarla del Rail al instante.
- Al volver al Dashboard (`onShow()`), refresca el grid para reflejar cambios hechos desde el Menú de Apps.

### 3.3 `HeaderBar` (Rail Dinámico Genérico)
- Expone `struct RailItem { id, iconSource, symbol, accentColor, onClick }`, `setRailItems(...)` y `setActiveRailItem(...)`.
- Renderiza el **icono real (`SystemIcons`)** escalado proporcionalmente cuando `iconSource` está presente, reservando `symbol` para acciones de sistema (`sys:home`, `sys:apps`, `sys:settings`) o apps sin imagen ARGB8888.
- Ya no tiene botones fijos hardcodeados (`Home` / `Settings`). Renderiza dinámicamente los slots entregados por `UIManager::rebuildHeaderRail()`.
- Conserva `m_btnBack` en la posición superior (índice 0) cuando `m_viewStack.size() > 1`, con pulsación larga para cierre forzado.
- Mantiene el marcador vertical activo (`m_railMarker`) alineado dinámicamente al elemento activo (o a `m_btnBack` si la vista actual no está anclada en el rail).
- En modo `TopBar`, oculta los botones dinámicos del rail y conserva la barra horizontal clásica.

### 3.4 `ShellConfigView` (Editor Completo en Ajustes)
- Ubicación: [`ShellConfigView.hpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/ShellConfigView.hpp) / [`ShellConfigView.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/views/ShellConfigView.cpp).
- Accesible desde **Configuración → Barra del Sistema**, reemplazando el modal simple anterior.
- Permite gestionar en una sola vista scrollable:
  1. **Modo de Barra del Sistema** (`Auto`, `Barra Superior`, `Barra Lateral Fija`, `Barra Lateral Ocultable`).
  2. **Elementos del Rail Lateral:** reordenar (`↑`/`↓`), quitar (`×`) manteniendo al menos 1 elemento, y añadir tanto acciones de sistema (`sys:home`, `sys:apps`, `sys:settings`) como apps de `AppRegistry`.
  3. **Apps del Dashboard:** reordenar (`↑`/`↓`), quitar (`×`) y añadir desde selector scrollable.
  4. **Restaurar Shell por defecto** (`ShellLayoutManager::resetDefaults()`).

