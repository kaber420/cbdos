# Reproductor de Musica Unificado y Metadatos ID3v2

## 1. Objetivo

Unificar la lista de canciones y el reproductor en una sola vista (`MusicPlayerView`) dentro de `core/src/ui/views/music/`, garantizando:
- Persistencia del estado de reproduccion al salir y volver a entrar en la vista (sin detener el motor de audio `AudioPlayer`).
- Auto-avance a la siguiente pista cuando una cancion local finaliza de forma natural (EOF).
- Extraccion bajo demanda de metadatos ID3v2 (`TIT2`, `TPE1`, `TALB`, `APIC`) para la pista activa.
- Caratula real desde `APIC` o archivo de carpeta (`cover.jpg`, `folder.jpg`, `cover.png`, `folder.png`), con placeholder limpio y barras animadas en LVGL cuando no hay imagen.
- Desacoplamiento total de `RobotMascotWidget`, el cual permanece intacto en `core/src/ui/mascot/` para su uso en otras aplicaciones.

## 2. Arquitectura y Organizacion de Archivos

- `core/src/ui/views/music/` (autocontenido para la app):
  - `MusicPlayerView.hpp` / `MusicPlayerView.cpp`: Vista unificada responsive.
  - `MusicPlayerLanguage.hpp`: Cadenas ES/EN locales de la app (consulta unicamente `cbdos::lang::getLanguage()`).
- `core/src/audio/` (capa reutilizable de audio):
  - `Id3Metadata.hpp` / `Id3Metadata.cpp`: Parser ligero ID3v2.3 / ID3v2.4 y fallback de caratula en carpeta.
  - `AudioPlayer.hpp` / `AudioPlayer.cpp`: Estado persistente, metadatos de pista activa y deteccion de fin natural.
- `core/include/cbdos/audio.hpp` y `core/src/system/audio.cpp`:
  - API publica `TrackMetadata`, `isPlaying()`, `isPaused()`, `hasActiveTrack()`, `getCurrentFilePath()`, `getTrackMetadata()` y `consumeTrackFinished()`.

## 3. Diseno Responsive de `MusicPlayerView`

- **Portrait (`!cbdos::display::isLandscape()`):**
  - Contenedor raiz en `LV_FLEX_FLOW_COLUMN`.
  - Tarjeta superior fija del reproductor (`m_playerCard`): caratula cuadrada a la izquierda (`76x76` en S3 / `96x96` en P4) + columna derecha con titulo (scroll circular), artista y estado/formato; debajo, barra de progreso interactiva con `seek()` y tiempos `mm:ss`; al pie, controles `[Prev] [Play/Pause] [Next]`.
  - Lista de canciones scrolleable (`m_listContainer`) con `flex_grow = 1` ocupando el espacio restante.
- **Landscape (`cbdos::display::isLandscape()`):**
  - Contenedor raiz en `LV_FLEX_FLOW_ROW` (Split View en 2 columnas).
  - Izquierda (`46%` ancho): panel del reproductor centrado con caratula (`100x100` en S3 / `140x140` en P4), titulo, artista, barra de progreso/tiempos y controles.
  - Derecha (`flex_grow = 1`): lista scrolleable de canciones.
- No se reemplaza la accion derecha del `HeaderBar` (se eliminan los botones `VIEW_PLAYER` / `VIEW_LIST`).

## 4. Persistencia de Estado y Sincronizacion

- `MusicPlayerView::onDestroy()` **no** llama `cbdos::audio::stop()`.
- `MusicPlayerView::onCreate()` invoca `syncFromAudioEngine()` para consultar `getCurrentFilePath()`, `isPlaying()`, `isPaused()` y `getTrackMetadata()`.
- Si existe una pista activa en la lista, se restaura `m_currentTrackIndex`, se resalta la fila activa, se desplaza el scroll hacia ella y se actualizan caratula, metadatos, barra de progreso y estado Play/Pause.
- `AudioPlayer::play()` corrige `m_isStream = false` y resetea `m_trackFinishedNaturally = false`.
- `AudioPlayer::runPlayback()` marca `m_trackFinishedNaturally = true` unicamente al terminar sin `m_stopRequested` en reproduccion local.

## 5. Politica de Memoria y Cache de Caratulas (LVGL v9.5)

- `LV_USE_TJPGD` y `LV_USE_LODEPNG` operan con `LV_IMAGE_SRC_FILE` usando la unidad virtual `A:` (`/sdcard`), evitando activar `LV_USE_FS_MEMFS`.
- Las caratulas `APIC` extraidas se escriben en chunks de 4 KB a archivos temporales alternantes en la raiz de la SD (`/.cbdos_cover_0.<ext>` y `/.cbdos_cover_1.<ext>`) y se cargan con `lv_image_cache_drop()` previo a `lv_image_set_src()`.
- Limites de seguridad:
  - Tamano maximo de imagen embebida `APIC`: 512 KB.
  - PNG: maximo `600x600` (porque `lodepng` decodifica `ARGB8888` completo en RAM).
  - JPEG: maximo `2000x2000`, rechazando JPEG progresivo (`SOF2` / `0xFF 0xC2`) ya que `tjpgd` solo soporta baseline DCT (`SOF0`).
- Cuando no hay caratula valida, se muestra `m_placeholderBox` con el icono `LV_SYMBOL_AUDIO` y 4 barras verticales suaves animadas en el timer unicamente mientras `isPlaying()` es `true`.
