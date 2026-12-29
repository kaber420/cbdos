# Especificación Técnica: Barra Adaptativa (`TopBar` / `SideBar` Fija / `SideBar` Overlay) y Vistas Split-Pane

**Proyecto:** CBDos (Core UI)  
**Versión:** 1.2  
**Fecha:** Diciembre 2026  
**Estado:** Implementada (Fase 1 + Rediseño Proporcional del Rail)  
**Referencia previa:** [`especificacion_modos_vista_adaptativos_y_redisenio_headerbar.md`](file:///home/kaber420/Documentos/proyectos/cbdos/specs/architecture/especificacion_modos_vista_adaptativos_y_redisenio_headerbar.md)  
**Referencia visual del rail lateral:** [`references/tessera-deck/esp/main/ui/ui.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/references/tessera-deck/esp/main/ui/ui.cpp) *(solo lenguaje visual del rail limpio; colores e identidad gobernados por `ThemeEngine` de CBDos)*

---

## 1. Objetivo

Evolucionar la barra del sistema (`HeaderBar`) para soportar **tres disposiciones en caliente** sin duplicar vistas ni romper compatibilidad con pantallas de 3.5" (ESP32-S3 320×480), 4.3" (ESP32-P4 480×800) y 7" (800×480 / 1024×600):

1. **`TopBar`:** Barra horizontal superior clásica (isla flotante en `Translucent` o plana pegada en `Solid`).
2. **`SideBarDocked` (Fija):** Rail vertical acoplado a la izquierda que reserva ancho fijo (ideal para pantallas anchas de 7" en Landscape y layouts *master-detail*).
3. **`SideBarOverlay` (Ocultable con pestaña y gesto):** La aplicación activa ocupa el **100% de la pantalla** sin re-layout; la `SideBar` permanece oculta tras una pestaña discreta en el borde izquierdo y se despliega **encima** mediante toque o gesto de arrastre (estilo dispositivo inteligente táctil / Android), permitiendo consultar hora, Wi-Fi, Ethernet, BLE, teclado o volver atrás mientras la app sigue ejecutándose debajo.

---

## 2. Modos de Disposición (`HeaderLayoutPolicy`) y Persistencia

Se definen dos niveles de abstracción:

1. **Preferencia de usuario / perfil (persistida en NVS):**
   ```cpp
   enum class HeaderLayoutPolicy : uint8_t {
       Auto = 0,           // Resuelve según tamaño y orientación (ver regla abajo)
       TopBar = 1,         // Siempre horizontal arriba
       SideBarDocked = 2,  // Siempre rail lateral izquierdo fijo
       SideBarOverlay = 3  // Siempre rail lateral ocultable sobre la app (100% pantalla)
   };
   ```
2. **Estado resuelto en tiempo de ejecución:**
   ```cpp
   enum class HeaderLayoutResolved : uint8_t {
       TopBar = 0,
       SideBarDocked = 1,
       SideBarOverlay = 2
   };
   ```
   - **Resolución en `Auto`:**
     - En pantallas `Wide` (`>= 800 px`, ej. 7" Landscape): resuelve `SideBarDocked`.
     - En Landscape compacto/medio (ej. 480×320): resuelve `SideBarOverlay` para no sacrificar ancho útil de la app.
     - En Portrait (`320×480`, `480×800`): resuelve `TopBar` (el usuario puede elegir manualmente `SideBarOverlay` si desea pantalla completa con pestaña lateral).
   - El cambio de política desde Ajustes o por rotación de pantalla invoca `UIManager::applyViewMode(currentView->getViewMode())`, reacomodando el layout **en caliente sin reiniciar**.

---

## 3. Diseño de `HeaderBar` en Modo `SideBar` (Estética Rail Limpio)

En [`HeaderBar.hpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/components/HeaderBar.hpp) / [`HeaderBar.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/components/HeaderBar.cpp), el mismo contenedor `m_container` cambia entre `LV_FLEX_FLOW_ROW` (`TopBar`) y `LV_FLEX_FLOW_COLUMN` (`SideBarDocked` / `SideBarOverlay`).

### 3.1 Dimensiones Proporcionales y Acabado Visual (`UiMetrics`)

En lugar de tablas fijas por resolución, la `SideBar` se dimensiona de forma **proporcional con límites ergonómicos (`clamp`)** desde [`UiMetrics.hpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/UiMetrics.hpp):

| Parámetro | Fórmula / Regla | Comportamiento (`SideBarDocked` y `SideBarOverlay`) |
| :--- | :--- | :--- |
| **Ancho del rail (`railW`)** | `clamp(width × 8.5%, 56 px, 92 px)` | Ej.: `87 px` en `1024×600`, `68 px` en `800×480`, `56 px` en compactas (`480`/`320`). |
| **Alto y anclaje** | `100%` (`lv_pct(100)`), `X = 0, Y = 0` | Rail sólido/translúcido de altura completa pegado al borde izquierdo (`radius = 0`), con borde separador derecho de `1 px` (`LV_BORDER_SIDE_RIGHT`) y `shadow_width = 0`. |
| **Botones del rail** | `btnSize = railW × 65%`, `radius = max(8, btnSize / 3)` | Cuadrados redondeados (*squircle*), sin borde; fondo transparente en reposo y tono elevado (`palette.panelBorder`) en estado activo. |
| **Separación (`pad_row`)** | `max(6, railW / 10)` | Espaciado uniforme entre controles de navegación. |
| **Marcador lateral activo** | `ancho = max(3, railW / 20)`, `alto = btnSize × 66%` | Píldora vertical (`palette.accent` / `#EF4444` en RED) pegada a `X = 0` y alineada dinámicamente al centro del botón activo. |
| **Opacidad** | `Solid`: `LV_OPA_COVER` / `Translucent`: `LV_OPA_80` (`LV_OPA_90` en overlay) | Identidad gobernada por `ThemeEngine`; en `CONFIG_CBDOS_PROFILE_RED` se mantiene `#0A0A0A` opaco con borde derecho `#330005`. |

### 3.2 Estructura Interna de la `SideBar` (Minimalista y Extensible)

El rail vertical (`LV_FLEX_FLOW_COLUMN`) usa un espaciador elástico (`flex_grow = 1`) para separar limpiamente dos bloques principales:

1. **Bloque Superior (Navegación en orden fijo):**
   - **Botón Atrás (`Back`):** En la posición superior cuando `m_viewStack.size() > 1` (icono `LV_SYMBOL_LEFT`, conservando pulsación larga de `1000 ms` para `onForceCloseCb`).
   - **Botón Inicio (`Home`):** Siempre visible en modo `SideBar`; marcado como activo en el Dashboard y atenuado cuando hay una app abierta.
   - **Botón Configuración (`Settings`):** Acceso directo (`LV_SYMBOL_SETTINGS`) que abre `ConfigView` (respetando `LockPolicy::SettingsOnly`) cuando `!CBDOS_FEATURE_KIOSK_LOCK`, marcado activo al estar en Configuración.
   - *(Extensibilidad futura para perfiles MCU dedicados)*: El bloque de navegación está preparado para alojar accesos directos fijos de aplicaciones en sistemas embebidos que solo operen con un conjunto reducido de vistas.

2. **Bloque Inferior Agrupado al Pie (Estado y Reloj):**
   - **Iconos de conectividad (`m_rightBox`):** `m_labelWifi`, `m_labelEthernet`, `m_labelBluetooth`, `m_labelKeyboard` (y acción contextual `m_btnRightAction` si una vista la registra) centrados en `LV_FLEX_FLOW_ROW_WRAP` justo encima del reloj.
   - **Reloj (`m_labelClock`):** Formato `HH:MM` con tamaño de fuente seleccionado proporcionalmente a `railW` (`20 px` / `16 px` / `14 px` según disponibilidad del target) y toque directo a `QuickSettingsPanel`.

---

## 4. Comportamiento de `SideBarOverlay` (Pestaña, Gestos y Auto-Ocultado)

Pensado para pantallas de 3.5", 4.3" o uso a pantalla completa sin re-layout ni penalización de FPS en ESP32-S3 (QSPI):

1. **Estado Oculto (Reposo):**
   - `m_contentContainer` ocupa `(0, 0)` con tamaño `(screenWidth, screenHeight)` (100% libre).
   - En el borde izquierdo (`X = 0`, centrado verticalmente) vive un **Edge Handle** (`m_edgeHandle`):
     - Zona táctil transparente de ~`18 px` de ancho × `96–120 px` de alto (cómoda al dedo sin interferir con el contenido).
     - Indicador visual sutil (píldora vertical de `4 px` de ancho × `44–56 px` de alto, radio `2 px`, opacidad baja) pegado al borde izquierdo.
   - **Cero polling en reposo:** no existe ningún timer activo mientras la barra está oculta.

2. **Apertura (Reactiva por evento táctil):**
   - **Toque en `m_edgeHandle`** o **gesto de arrastre izquierda → derecha (`LV_DIR_RIGHT`)** iniciado sobre `m_edgeHandle`.
   - Se muestra un **backdrop ligero** (`m_overlayBackdrop`, cubriendo la pantalla detrás del rail con opacidad suave o transparente clicable) y la `SideBar` aparece en primer plano encima de la app (`lv_obj_move_foreground()`), con transición corta opcional (`~150 ms` o inmediata en perfiles ligeros).
   - La aplicación debajo **continúa ejecutándose y actualizándose** sin cambiar de tamaño ni recalcular su layout.

3. **Cierre / Auto-Ocultado:**
   - **Toque fuera de la barra** (sobre `m_overlayBackdrop` / área de la app) → cierra de inmediato.
   - **Gesto derecha → izquierda (`LV_DIR_LEFT`)** sobre la `SideBar` → cierra de inmediato.
   - **Acción de navegación** (`Back`, `Home`, o abrir `QuickSettingsPanel`) → ejecuta la acción y cierra la barra.
   - **Timer de inactividad (*one-shot*):** al abrirse la barra, se arma un único `lv_timer` de auto-ocultado (ej. `4500 ms`, reiniciable si el usuario toca la barra y **eliminado al cerrarse** para mantener cero polling en reposo).

---

## 5. Geometría en `UIManager::applyViewMode()`

En [`UIManager.cpp`](file:///home/kaber420/Documentos/proyectos/cbdos/core/src/ui/UIManager.cpp), `applyViewMode(ViewMode mode)` calcula el área de `m_contentContainer` según el modo resuelto:

- **Si `ViewMode::Immersive`:** `HeaderBar` y `m_edgeHandle` ocultos; `m_contentContainer` en `(0, 0)` con tamaño `(screenWidth, screenHeight)`.
- **Si `HeaderLayoutResolved::TopBar`:** Se mantiene el cálculo actual (`m_contentContainer` en `(0, topOffset)` con tamaño `(screenWidth, screenHeight - topOffset)`).
- **Si `HeaderLayoutResolved::SideBarDocked`:**
  - **`ViewMode::Translucent`:** `HeaderBar` visible a la izquierda (ancho reservado `sidebarOffset`, p. ej. `66 px` en isla o `58 px` acoplada); `m_contentContainer` en `(sidebarOffset, 0)` con tamaño `(screenWidth - sidebarOffset, screenHeight)` y fondo transparente sobre el wallpaper.
  - **`ViewMode::Solid`:** `HeaderBar` acoplada en `(0, 0)` con ancho `sidebarW` (`56 px`); `m_contentContainer` en `(sidebarW, 0)` con tamaño `(screenWidth - sidebarW, screenHeight)` y fondo sólido `palette.bg`.
- **Si `HeaderLayoutResolved::SideBarOverlay`:**
  - `m_contentContainer` siempre ocupa `(0, 0)` con tamaño `(screenWidth, screenHeight)` (fondo transparente en `Translucent` o `palette.bg` en `Solid`).
  - `m_edgeHandle` permanece visible en el borde izquierdo; la `SideBar` solo se muestra superpuesta cuando el usuario la despliega.

### 5.1 Capas Superpuestas (`QuickSettingsPanel`, Teclado y Toasts)

- **`QuickSettingsPanel`:** En `SideBarDocked` se alinea en el área libre (`x >= sidebarW`); en `SideBarOverlay` cierra el overlay y se muestra centrado normalmente.
- **Teclado virtual (`UIManager::attachKeyboard`):** En `SideBarDocked` limita su ancho/posición al área libre (`screenWidth - sidebarW`); en `SideBarOverlay` usa el ancho completo y oculta temporalmente `m_edgeHandle` si se solapa.
- **Toasts (`UIManager::showNotification`):** Centrados respecto a `m_contentContainer`.

---

## 6. Vistas *Split-Pane* (Master-Detail) Progresivas

Ninguna vista existente requiere cambios obligatorios para funcionar con `SideBarDocked` o `SideBarOverlay`, ya que todas cuelgan de `m_contentContainer` con `lv_pct(100)`.

De forma progresiva, las vistas que se benefician de pantallas anchas (`UiMetrics::current().isWide()`) pueden adoptar un contenedor horizontal (`LV_FLEX_FLOW_ROW`):
- **Panel izquierdo (~35–40% del ancho):** Lista de elementos (canciones, archivos, categorías de ajustes, hosts).
- **Panel derecho (~60–65% del ancho):** Reproductor / controles / vista previa / formulario de detalle.

Candidatos iniciales recomendados:
1. Reproductor de audio / medios (`MusicPlayerView`, `AudioRecorderView`).
2. `GalleryView` / `GalleryListView`.
3. `ConfigView` y vistas de red (`NetworkManagerView`, `LanReconView`).

---

## 7. Fases de Implementación y Verificación

1. **Fase 1 — Infraestructura de Layout (`UIManager` + `HeaderBar`):**
   - Añadir `HeaderLayoutPolicy` / `HeaderLayoutResolved` (`TopBar`, `SideBarDocked`, `SideBarOverlay`) y persistencia NVS.
   - Implementar en `HeaderBar` la disposición vertical tipo rail (Botón Home, Back con long-press, acción contextual, iconos de estado, reloj y marcador lateral activo) manteniendo `TopBar` intacto.
   - Implementar el modo `SideBarOverlay` (`m_edgeHandle`, gestos izquierda↔derecha, backdrop clicable y timer *one-shot* de auto-ocultado).
   - Actualizar `UIManager::applyViewMode()` y alineación de teclado/toasts/`QuickSettingsPanel`.
2. **Fase 2 — Selector en Configuración:**
   - Añadir opción en la vista de configuración de UI (`Auto` / `Barra Superior` / `Barra Lateral Fija` / `Barra Lateral Ocultable`) con cambio en caliente.
3. **Fase 3 — Adopción *Split-Pane* en vistas clave:**
   - Adaptar vistas seleccionadas usando `UiMetrics::current().isWide()`.
4. **Fase 4 — Compilación Multi-Target:**
   - Verificar compilación limpia en **ESP32-P4** (`bsp/esp32_p4_jc4880`) y **ESP32-S3** (`bsp/esp32_s3_jc3248`).
