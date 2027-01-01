#pragma once
/*
 * Nucleo del cargador .cbx: logica PURA (sin ESP-IDF, sin cache, sin MMU).
 * Opera sobre buffers ya reservados, por lo que se puede probar en el PC.
 * La parte dependiente del hardware (PSRAM, cache, tarea) va en el BSP.
 */
#include <cstddef>
#include <cstdint>
#include "cbdos/abi/cbdos_abi.h"

namespace cbdos {
namespace abi {

enum class CbxResult {
    Ok = 0,
    BadMagic,
    BadVersion,
    BadHeader,
    Truncated,
    BadImageCrc,
    BadRelocCrc,
    RelocOutOfRange,
    RelocUnknownType,
    RelocOrphanLow,
    ImportMissing,       // REQUIRED sin proveedor o version insuficiente
    ImportTableInvalid
};

const char* cbxResultStr(CbxResult r);

uint32_t crc32(uint32_t crc, const void* data, size_t len);

// Valida la cabecera contra el tamano total del archivo.
CbxResult cbxValidateHeader(const cbx_header_t& h, size_t fileSize);

// Regiones ya reservadas por el loader del BSP.
//  slow/fast: memoria donde se copio la imagen (escribible durante la carga).
//  slowExec/fastExec: direccion en la que el codigo se EJECUTARA (puede ser un
//  alias MMU distinto de slow/fast; en PC de pruebas suelen coincidir).
struct CbxRegions {
    uint8_t* slow;
    uint8_t* fast;        // nullptr si fast_size == 0
    uint32_t slowExec;
    uint32_t fastExec;
};

// Aplica las relocalizaciones. `relocs` ya esta en memoria (n registros).
// Debe llamarse con TODOS los registros en orden (los PCREL_LO12 dependen de su HI).
CbxResult cbxApplyRelocs(const cbx_header_t& h, const CbxRegions& r,
                         const cbx_reloc_t* relocs, uint32_t n);

// Rellena imports[i].ptr con el proveedor del host. `lookup` devuelve
// nullptr si la interfaz no existe.
typedef const cbd_iface_hdr_t* (*CbxProviderLookup)(uint32_t id);
CbxResult cbxResolveImports(cbd_import_t* imports, uint32_t count, CbxProviderLookup lookup);

} // namespace abi
} // namespace cbdos
