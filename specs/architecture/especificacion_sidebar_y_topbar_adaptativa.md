# Especificación Técnica: Barra Dual Adaptativa (`TopBar` / `SideBar`) y Vistas Split-Pane

**Proyecto:** CBDos (Core UI)  
**Versión:** 1.0  
**Fecha:** Diciembre 2026  
**Estado:** Especificación Propuesta (Pendiente de Implementación)  
**Referencia previa:** [`especificacion_modos_vista_adaptativos_y_redisenio_headerbar.md`](file:///home/kaber420/Documentos/proyectos/cbdos/specs/architecture/especificacion_modos_vista_adaptativos_y_redisenio_headerbar.md)

---

## 1. Objetivo

Evolucionar la barra del sistema (`HeaderBar`) para soportar **dos disposiciones en caliente** (`TopBar` horizontal arriba y `SideBar` dock vertical a la izquierda) sin duplicar vistas ni romper compatibilidad con pantallas verticales compactas (ESP32-S3 320×480 y ESP32-P4 480×800).

En pantallas apaisadas (800×480, 1024×600), mover la barra al lateral libera el 100% de la altura vertical para el contenido y habilita layouts *master-detail* (lista a la izquierda, reproductor/detalle a la derecha) en las aplicaciones que lo aprovechen.

---

## 2. Modos de Disposición (`HeaderLayoutMode`) y Persistencia

Se definen dos niveles de abstracción:

1. **Preferencia de usuario / perfil (persistida en NVS):**
   ```cpp
   enum class HeaderLayoutPolicy : uint8_t {
       Auto = 0,    // SideBar en Landscape, TopBar en Portrait (por defecto)
       TopBar = 1,  // Siempre horizontal arriba
       SideBar = 2  // Siempre dock lateral izquierdo
   };
   ```
2. **Estado resuelto en tiempo de ejecución:**
   ```cpp
   enum class HeaderLayoutResolved : uint8_t {
       TopBar = 0,
       SideBar = 1
   };
   ```
   - Si la política es `Auto`, `UIManager` resuelve `SideBar` cuando `cbdos::display::isLandscape()` es verdadero, y `TopBar` en caso contrario.
   - El cambio de política desde Ajustes o por rotación de pantalla invoca `UIManager::applyViewMode(currentView->getViewMode())`, reacomodando el layout **en caliente sin reiniciar**.

---

## 3. Diseño de `HeaderBar` en Modo `SideBar`

En [`HeaderBar.hpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/components/HeaderBar.hpp) / [`HeaderBar.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/components/HeaderBar.cpp), el mismo contenedor `m_container` cambia entre `LV_FLEX_FLOW_ROW` (`TopBar`) y `LV_FLEX_FLOW_COLUMN` (`SideBar`).

### 3.1 Dimensiones de Referencia

| Parámetro | `TopBar` (actual) | `SideBar` (`ViewMode::Translucent`) | `SideBar` (`ViewMode::Solid`) |
| :--- | :--- | :--- | :--- |
| **Ancho** | `94%` (o `100%` en `Solid`/RED) | `58 px` (P4 Wide) / `52 px` (compacta) | `56 px` (P4 Wide) / `50 px` (compacta) |
| **Alto** | `34–44 px` | `screenHeight - 16 px` (isla centrada verticalmente, `X = 8`) | `100%` (`screenHeight`, acoplada a `X = 0, Y = 0`) |
| **Radio / Borde** | `14 px` (`Translucent`) / `0 px` (`Solid`) | `14 px` (isla flotante) | `0 px` con borde derecho `1 px` |

*(En `CONFIG_CBDOS_PROFILE_RED`, la `SideBar` mantiene estética táctica opaca `#0A0A0A`, borde `1 px` `#330005` en el lado derecho y `radius = 0`).*

### 3.2 Estructura Interna de la `SideBar`

El flujo vertical (`LV_FLEX_FLOW_COLUMN`, `LV_FLEX_ALIGN_SPACE_BETWEEN`) organiza los controles en dos bloques principales y un bloque central opcional:

1. **Bloque Superior (Navegación):**
   - **Botón Inicio (`Home`):** Icono táctil (p. ej. `LV_SYMBOL_HOME`, área mínima `44×44 px`). Al pulsar, regresa a la vista raíz del stack (`switchView`/pop hasta la vista principal o `openDashboard()`). Se oculta o atenúa si ya estamos en la vista raíz.
   - **Botón Atrás (`Back`):** Visible cuando `m_viewStack.size() > 1` (reutiliza `m_btnBack` y conserva la pulsación larga `m_backLongPressTimer` para `onForceCloseCb`).
   - **Acción contextual (`m_btnRightAction`):** Si la vista activa registra una acción con `setRightAction()`, se muestra como botón compacto debajo de Atrás/Inicio.

2. **Bloque Inferior (Estado y Quick Settings):**
   - **Iconos de conectividad:** `m_labelWifi`, `m_labelEthernet`, `m_labelBluetooth`, `m_labelKeyboard` apilados en columna o en una mini-rejilla 2×2 compacta.
   - **Reloj (`m_labelClock`):** Formato compacto `HH:MM` (por ejemplo en una línea con fuente `12 px` o apilado `HH` / `MM` según ancho de la barra).
   - **Acceso a `QuickSettingsPanel`:** Tocar el bloque de estado/reloj (o el fondo de la barra) dispara `m_onClickCb` (y mantiene la lógica de `m_staffPinTimer` cuando `CBDOS_FEATURE_STAFF_PIN` está activo).

---

## 4. Geometría en `UIManager::applyViewMode()`

En [`UIManager.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/UIManager.cpp), `applyViewMode(ViewMode mode)` calcula el área reservada por la barra según el modo resuelto:

- **Si `HeaderLayoutResolved::TopBar`:** Se mantiene el cálculo actual (`m_contentContainer` en `(0, topOffset)` con tamaño `(screenWidth, screenHeight - topOffset)`).
- **Si `HeaderLayoutResolved::SideBar`:**
  - **`ViewMode::Translucent`:** `HeaderBar` visible a la izquierda (ancho total reservado `sidebarOffset`, p. ej. `66 px` si es isla con margen `X = 8` + `58 px` + separación, o `58 px` acoplada); `m_contentContainer` en `(sidebarOffset, 0)` con tamaño `(screenWidth - sidebarOffset, screenHeight)` y fondo transparente sobre el wallpaper.
  - **`ViewMode::Solid`:** `HeaderBar` acoplada en `(0, 0)` con ancho `sidebarW` (`56 px`); `m_contentContainer` en `(sidebarW, 0)` con tamaño `(screenWidth - sidebarW, screenHeight)` y fondo sólido `palette.bg`.
  - **`ViewMode::Immersive`:** `HeaderBar` oculta (`LV_OBJ_FLAG_HIDDEN`); `m_contentContainer` en `(0, 0)` con tamaño `(screenWidth, screenHeight)`.

### 4.1 Capas Superpuestas (`QuickSettingsPanel`, Teclado y Toasts)

- **`QuickSettingsPanel`:** Cuando `SideBar` está activa, se alinea en el área libre (`x >= sidebarW`) o centrado respecto al área de contenido.
- **Teclado virtual (`UIManager::attachKeyboard`):** Limita su ancho/posición al área libre (`screenWidth - sidebarW`) para no tapar los botones de Inicio/Atrás de la `SideBar`.
- **Toasts (`UIManager::showNotification`):** Centrados respecto a `m_contentContainer` (o desplazados `+sidebarW / 2`) para mantener simetría visual.

---

## 5. Vistas *Split-Pane* (Master-Detail) Progresivas

Ninguna vista existente requiere cambios obligatorios para funcionar con la `SideBar`, ya que todas cuelgan de `m_contentContainer`.

De forma progresiva, las vistas que se benefician de pantallas anchas (`UiMetrics::current().isWide()`) pueden adoptar un contenedor horizontal (`LV_FLEX_FLOW_ROW`):
- **Panel izquierdo (~35–40% del ancho):** Lista de elementos (canciones, archivos, categorías de ajustes, hosts).
- **Panel derecho (~60–65% del ancho):** Reproductor / controles / vista previa / formulario de detalle.

Candidatos iniciales recomendados:
1. Reproductor de audio / medios (`AudioRecorderView` o futuro reproductor de música).
2. `GalleryView` / `GalleryListView`.
3. `ConfigView` y vistas de red (`NetworkManagerView`, `LanReconView`).

---

## 6. Fases de Implementación y Verificación

1. **Fase 1 — Infraestructura de Layout (`UIManager` + `HeaderBar`):**
   - Añadir `HeaderLayoutPolicy` / `HeaderLayoutResolved` y persistencia NVS.
   - Implementar modo `SideBar` en `HeaderBar` (botón Home, Back, iconos, reloj) manteniendo `TopBar` intacto.
   - Actualizar `UIManager::applyViewMode()` y alineación de teclado/toasts/`QuickSettingsPanel`.
2. **Fase 2 — Selector en Configuración:**
   - Añadir opción en la vista de configuración de UI (`Auto` / `Barra Superior` / `Barra Lateral`) con cambio en caliente.
3. **Fase 3 — Adopción *Split-Pane* en vistas clave:**
   - Adaptar vistas seleccionadas usando `UiMetrics::current().isWide()`.
4. **Fase 4 — Compilación Multi-Target:**
   - Verificar compilación limpia en **ESP32-P4** (`esp32_p4_jc4880` y `esp32_p4_v3`) y **ESP32-S3** (`esp32_s3_jc3248`).
