# Plan de Arquitectura: Mejora de la Galería de CBDos

**Documento:** `specs/architecture/plan_mejora_galeria.md`  
**Estado:** Implementación en `core/src/ui/views/GalleryListView.*` y `core/src/ui/views/GalleryView.*`  
**Objetivo:** Modernizar el explorador y visor de imágenes/GIFs de CBDos con arquitectura multi-target (ESP32-S3 320×480, ESP32-P4 480×800 / 1024×600), estrictamente en LVGL v9.5, sin simulaciones ni datos falsos y con higiene estricta de memoria.

---

## 1. Modelo de Datos (`GalleryMediaItem`)

Cada elemento multimedia indexado desde la tarjeta MicroSD mantiene rutas duales y metadatos reales:

- `id`: identificador secuencial de sesión.
- `name`: nombre de archivo real (ej. `IMG_001.jpg`).
- `folder`: carpeta contenedora (`Raiz` o nombre de subcarpeta como `DCIM`, `fotos`, `wallpapers`, `camera`).
- `path`: ruta virtual para el driver FS de LVGL (`A:/...`).
- `sdPath`: ruta POSIX/VFS real (`/sdcard/...`) usada para operaciones de almacenamiento como `cbdos::storage::deleteFile`.
- `sizeBytes`: tamaño real del archivo en bytes (`FileEntry::size`).
- `isGif`: indicador de animación `.gif`.
- `icon`: símbolo LVGL de respaldo según tipo (`LV_SYMBOL_IMAGE` / `LV_SYMBOL_PLAY`).

---

## 2. Reglas de Escaneo Limpio de MicroSD

1. Se escanea `/sdcard` y sus subcarpetas de primer nivel mediante `cbdos::storage::listDir`.
2. Se excluyen directorios y archivos ocultos o de sistema (case-insensitive):
   - Nombres que inician con `.` (ej. `.Trash`, `.Spotlight-V100`, `._archivo`).
   - `System Volume Information`.
   - `$RECYCLE.BIN`.
   - `FOUND.000`.
3. Extensiones soportadas: `.jpg`, `.jpeg`, `.png`, `.bmp`, `.gif`.
4. **Honestidad absoluta:** si la MicroSD está vacía o no tiene medios compatibles, `m_mediaItems` permanece realmente vacío (no se inyectan ítems ficticios).

---

## 3. Explorador (`GalleryListView`)

### 3.1. Barra superior fija (sin píldoras dinámicas)
- Se eliminan por completo los chips/píldoras de carpetas en la barra superior para garantizar escalabilidad sin importar cuántos directorios existan en la MicroSD.
- Nivel principal: selector segmentado fijo de 2 pestañas (**`Fotos`** | **`Albumes`**) + botón compacto de orden (**`A-Z`** / **`Tam`**) y contador discreto.
- Nivel de álbum abierto: `HeaderBar` muestra el nombre de la carpeta y su botón Atrás regresa a **`Albumes`**.

### 3.2. Vista `Fotos` (y cuadrícula dentro de un álbum)
- Cuadrícula vertical scrollable (`LV_FLEX_FLOW_ROW_WRAP`) con miniaturas cuadradas reales recortadas al centro (*cover*) y bordes redondeados:
  - **Wide (1024×600 / 800×480):** 5 columnas.
  - **Medium (480×800) / Compact (320×480):** 3 columnas.
- Sin títulos estorbosos bajo cada miniatura; los archivos `.gif` muestran un badge discreto `GIF`.
- Al tocar cualquier celda se abre `GalleryView` con la lista visible actual y ese índice exacto.

### 3.3. Vista `Albumes`
- Agrupa los medios reales por carpeta (`DCIM`, `fotos`, `wallpapers`, `Raiz`, etc.) en orden alfabético.
- Cuadrícula de tarjetas (4 columnas en Wide, 2 en Medium/Compact) con **miniatura real de portada** (primera foto estática del álbum), nombre de la carpeta y conteo real.

### 3.4. Motor progresivo de miniaturas en PSRAM
- Decodificación bajo demanda 1 a 1 mediante `lv_image_decoder_open` (`no_cache = true`), soporte tanto de buffer completo (`dsc.decoded`) como incremental por bandas (`lv_image_decoder_get_area`), y cierre inmediato (`lv_image_decoder_close`) para liberar la imagen de alta resolución al instante.
- Reescalado y recorte cuadrado centrado a **`128×128` RGB565** (`96×96` en pantallas compactas) con soporte para `RGB565`, `RGB888`, `ARGB8888` y `XRGB8888`.
- Caché LRU acotada en RAM (`48` miniaturas en Medium/Wide, `16` en Compact), liberada limpiamente (`lv_image_cache_drop` + `lv_draw_buf_destroy`) al refrescar o destruir la vista.
- Cola progresiva ejecutada por un `lv_timer_t` de 20 ms que se **auto-destruye** al terminar (cero polling en reposo).

---

## 4. Visor (`GalleryView`)

### 4.1. Compatibilidad de constructores
- Constructor clásico `GalleryView(imagePath, imageName)` preservado para `FileManagerView.cpp`.
- Constructor extendido `GalleryView(items, startIndex, onListChanged)` usado por `GalleryListView` para navegación continua y notificación de borrados.

### 4.2. Renderizado, Zoom, Rotación e Inmersión
- `ViewMode::Solid` por defecto; toque simple (`LV_EVENT_SHORT_CLICKED`) alterna a `ViewMode::Immersive` ocultando/mostrando `HeaderBar` y la barra inferior flotante.
- Cálculo de escala *Fit* con `lv_image_decoder_get_info` considerando la rotación actual (0°, 90°, 180°, 270°).
- Ciclo de zoom para imágenes estáticas: `Fit` → `100%` → `150%` → `200%` → `Fit`. En modo ampliado se habilita scroll libre (`LV_DIR_ALL`) para paneo; en modo `Fit` se centra y el gesto horizontal navega al medio anterior/siguiente.

### 4.3. Barra flotante de acciones
- **Anterior / Siguiente** (`<` / `>`, solo cuando hay > 1 ítem).
- **Zoom** (deshabilitado en GIFs).
- **Rotar 90°** (deshabilitado en GIFs).
- **Slideshow** (Play/Pause, `lv_timer_t` de 3500 ms creado bajo demanda y destruido al pausar o salir; solo cuando hay > 1 ítem).
- **Info** (`LV_SYMBOL_LIST`): modal con nombre, carpeta, ruta SD, tamaño formateado, resolución real (`W x H px`) y formato.
- **Fondo de pantalla** (`LV_SYMBOL_IMAGE`): invoca `WallpaperManager::getInstance().setWallpaper(item.path)` (solo imágenes estáticas) y muestra toast con el resultado real.
- **Eliminar** (`LV_SYMBOL_TRASH`): modal de confirmación → `cbdos::storage::deleteFile(item.sdPath.c_str())` → `lv_image_cache_drop` → callback `m_onListChanged()`.

---

## 5. Alineación con Subsistema de Cámara (Futuro)

Alineado con `specs/architecture/plan_subsistema_camara_permisos_y_privacidad.md`:
- Las carpetas `/sdcard/DCIM` y `/sdcard/camera` se indexan y exponen automáticamente como álbumes al aparecer capturas reales.
- Punto de extensión limpio en la barra de acciones de `GalleryView` para incorporar **"Leer QR de esta imagen"** cuando se integre `quirc` en `core/`.
- El acceso rápido a cámara desde la galería se habilitará únicamente cuando `CameraBroker::isHardwarePresent() == true`.
