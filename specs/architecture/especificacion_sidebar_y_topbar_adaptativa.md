# Especificación Técnica: Barra Adaptativa (`TopBar` / `SideBar` Fija / `SideBar` Overlay) y Vistas Split-Pane

**Proyecto:** CBDos (Core UI)  
**Versión:** 1.1  
**Fecha:** Diciembre 2026  
**Estado:** Especificación Propuesta (Pendiente de Implementación)  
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

### 3.1 Dimensiones y Acabado Visual

| Parámetro | `TopBar` (actual) | `SideBar` (`ViewMode::Translucent`) | `SideBar` (`ViewMode::Solid`) |
| :--- | :--- | :--- | :--- |
| **Ancho** | `94%` (`Translucent`) / `100%` (`Solid`/RED) | `58 px` (Wide) / `52 px` (compacta) | `56 px` (Wide) / `50 px` (compacta) |
| **Alto** | `34–44 px` | `screenHeight - 16 px` (isla vertical centrada, `X = 8`) | `100%` (`screenHeight`, acoplada a `X = 0, Y = 0`) |
| **Radio / Borde** | `14 px` (`Translucent`) / `0 px` (`Solid`) | `14 px` (isla flotante) | `0 px` con borde derecho `1 px` |

*(En `CONFIG_CBDOS_PROFILE_RED`, la `SideBar` mantiene estética táctica opaca `#0A0A0A`, borde `1 px` `#330005` en el lado derecho y `radius = 0`).*

**Lenguaje visual del rail (sin alterar los temas de CBDos):**
- Superficie plana sin sombras pesadas (`shadow_width = 0`), contraste limpio entre fondo del rail, botones activos y borde separador usando la paleta activa de `ThemeEngine`.
- **Marcador lateral activo (`m_railMarker`):** pequeña barra vertical de acento (`3 px` de ancho, `palette.accent` / `palette.primary`) junto al botón o estado activo para lectura rápida.
- Botones táctiles cuadrados/compactos bien centrados (`40–44 px`), sin texto recortado.

### 3.2 Estructura Interna de la `SideBar`

El flujo vertical (`LV_FLEX_FLOW_COLUMN`, `LV_FLEX_ALIGN_SPACE_BETWEEN`) organiza los controles en dos bloques principales:

1. **Bloque Superior (Navegación):**
   - **Botón Inicio (`Home`):** Icono táctil (`LV_SYMBOL_HOME`, área `42×42 px`). Al pulsar, regresa a la vista raíz (`openDashboard()`). Se atenúa u oculta si ya estamos en la vista raíz.
   - **Botón Atrás (`Back`):** Visible cuando `m_viewStack.size() > 1` (reutiliza `m_btnBack` en formato compacto `LV_SYMBOL_LEFT` y conserva íntegra la pulsación larga `m_backLongPressTimer` para `onForceCloseCb`).
   - **Acción contextual (`m_btnRightAction`):** Si la vista activa registra una acción con `setRightAction()`, se muestra como botón compacto debajo de Atrás/Inicio.

2. **Bloque Inferior (Estado y Quick Settings):**
   - **Iconos de conectividad:** `m_labelWifi`, `m_labelEthernet`, `m_labelBluetooth`, `m_labelKeyboard` apilados en columna o en una mini-rejilla 2×2 compacta.
   - **Reloj (`m_labelClock`):** Formato compacto `HH:MM` (fuente `12 px` o apilado `HH` / `MM` según ancho de la barra).
   - **Acceso a `QuickSettingsPanel`:** Tocar el bloque de estado/reloj (o el fondo del rail) dispara `m_onClickCb` (y mantiene `m_staffPinTimer` cuando `CBDOS_FEATURE_STAFF_PIN` está activo).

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
