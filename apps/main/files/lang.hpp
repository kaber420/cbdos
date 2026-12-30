#pragma once

#include "cbdos/language.hpp"
#include <cstdint>
#include <lvgl.h>

namespace cbdos {
namespace files {
namespace lang {

enum class Str : uint16_t {
    APP_TITLE,          // "Archivos" / "Files"
    TITLE,              // "Explorador" / "File Explorer"
    TAB_SD,             // "MicroSD" / "MicroSD"
    TAB_FLASH,          // "Flash Interna" / "Internal Flash"
    TAB_USB,            // "USB" / "USB"
    CALC,               // "Calculando..." / "Calculating..."
    EMPTY_DEL,          // "Papelera vacia / No hay archivos borrados"
    EMPTY,              // "Carpeta vacia" / "Empty folder"
    DIR,                // "<DIR>"
    CANCEL,             // "Cancelar" / "Cancel"
    DEL_BTN,            // "Eliminar" / "Delete"
    DEL_TITLE,          // "Confirmar Eliminacion" / "Confirm Deletion"
    FOR_TITLE,          // "Recuperacion Forense" / "Forensic Recovery"
    BACKUP_FLASH,       // "Backup a Flash Interna" / "Backup to Flash"
    RESTORE_SD,         // "Restaurar en MicroSD" / "Restore to SD"
    CLOSE,              // "Cerrar" / "Close"
    BTN_OPEN,           // "Abrir" / "Open"
    BTN_COPY,           // "Copiar" / "Copy"
    BTN_MOVE,           // "Mover" / "Move"
    BTN_MKDIR,          // "+Dir" / "+Dir"
    BTN_DEL,            // "Borrar" / "Del"
    SORT_NAME,          // "A-Z" / "A-Z"
    SORT_SIZE,          // "Tam" / "Size"
    SORT_TYPE,          // "Tipo" / "Type"
    NEW_DIR_TITLE,      // "Nueva Carpeta" / "New Folder"
    NEW_DIR_PLACEHOLDER,// "Nombre de carpeta..." / "Folder name..."
    CREATE,             // "Crear" / "Create"
    NO_SELECTION,       // "Selecciona un elemento" / "Select an item"
    PANE_SINGLE,        // "1 Panel" / "1 Pane"
    PANE_DUAL,          // "2 Paneles" / "2 Panes"
    COPY_OK,            // "Copiado al otro panel" / "Copied to other pane"
    MOVE_OK,            // "Movido al otro panel" / "Moved to other pane"
    SAME_PATH_ERR,      // "Origen y destino son iguales" / "Source and destination match"
    DIR_OP_UNSUPPORTED, // "Copiar/mover carpetas no soportado" / "Folder copy/move not supported"
    COUNT
};

inline const char* tr(Str id) {
    bool isEn = (cbdos::lang::getLanguage() == cbdos::lang::Lang::EN);

    if (isEn) {
        switch (id) {
            case Str::APP_TITLE:    return "Files";
            case Str::TITLE:        return "File Explorer";
            case Str::TAB_SD:             return "MicroSD";
            case Str::TAB_FLASH:          return "Internal Flash";
            case Str::TAB_USB:            return "USB";
            case Str::CALC:               return "Calculating...";
            case Str::EMPTY_DEL:          return "Trash empty / No deleted files";
            case Str::EMPTY:              return "Empty directory";
            case Str::DIR:                return "<DIR>";
            case Str::CANCEL:             return "Cancel";
            case Str::DEL_BTN:            return "Delete";
            case Str::DEL_TITLE:          return "Confirm Deletion";
            case Str::FOR_TITLE:          return "Forensic Recovery";
            case Str::BACKUP_FLASH:       return "Backup to Internal Flash";
            case Str::RESTORE_SD:         return "Restore to MicroSD";
            case Str::CLOSE:              return "Close";
            case Str::BTN_OPEN:           return "Open";
            case Str::BTN_COPY:           return "Copy";
            case Str::BTN_MOVE:           return "Move";
            case Str::BTN_MKDIR:          return "+Dir";
            case Str::BTN_DEL:            return "Del";
            case Str::SORT_NAME:          return "A-Z";
            case Str::SORT_SIZE:          return "Size";
            case Str::SORT_TYPE:          return "Type";
            case Str::NEW_DIR_TITLE:      return "New Folder";
            case Str::NEW_DIR_PLACEHOLDER:return "Folder name...";
            case Str::CREATE:             return "Create";
            case Str::NO_SELECTION:       return "Select an item";
            case Str::PANE_SINGLE:        return "1 Pane";
            case Str::PANE_DUAL:          return "2 Panes";
            case Str::COPY_OK:            return "Copied to other pane";
            case Str::MOVE_OK:            return "Moved to other pane";
            case Str::SAME_PATH_ERR:      return "Source and destination match";
            case Str::DIR_OP_UNSUPPORTED: return "Folder copy/move not supported";
            default: break;
        }
    }

    // Default / Spanish (sin acentos para compatibilidad con montserrat)
    switch (id) {
        case Str::APP_TITLE:    return "Archivos";
        case Str::TITLE:        return "Explorador";
        case Str::TAB_SD:             return "MicroSD";
        case Str::TAB_FLASH:          return "Flash Interna";
        case Str::TAB_USB:            return "USB";
        case Str::CALC:               return "Calculando...";
        case Str::EMPTY_DEL:          return "Papelera vacia / Sin archivos borrados";
        case Str::EMPTY:              return "Carpeta vacia";
        case Str::DIR:                return "<DIR>";
        case Str::CANCEL:             return "Cancelar";
        case Str::DEL_BTN:            return "Eliminar";
        case Str::DEL_TITLE:          return "Confirmar Eliminacion";
        case Str::FOR_TITLE:          return "Recuperacion Forense";
        case Str::BACKUP_FLASH:       return "Backup a Flash Interna";
        case Str::RESTORE_SD:         return "Restaurar en MicroSD";
        case Str::CLOSE:              return "Cerrar";
        case Str::BTN_OPEN:           return "Abrir";
        case Str::BTN_COPY:           return "Copiar";
        case Str::BTN_MOVE:           return "Mover";
        case Str::BTN_MKDIR:          return "+Dir";
        case Str::BTN_DEL:            return "Borrar";
        case Str::SORT_NAME:          return "A-Z";
        case Str::SORT_SIZE:          return "Tam";
        case Str::SORT_TYPE:          return "Tipo";
        case Str::NEW_DIR_TITLE:      return "Nueva Carpeta";
        case Str::NEW_DIR_PLACEHOLDER:return "Nombre de carpeta...";
        case Str::CREATE:             return "Crear";
        case Str::NO_SELECTION:       return "Selecciona un elemento";
        case Str::PANE_SINGLE:        return "1 Panel";
        case Str::PANE_DUAL:          return "2 Paneles";
        case Str::COPY_OK:            return "Copiado al otro panel";
        case Str::MOVE_OK:            return "Movido al otro panel";
        case Str::SAME_PATH_ERR:      return "Origen y destino son iguales";
        case Str::DIR_OP_UNSUPPORTED: return "Copiar/mover carpetas no soportado";
        default: break;
    }
    return "";
}

} // namespace lang
} // namespace files
} // namespace cbdos
