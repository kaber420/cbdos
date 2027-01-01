#pragma once
#include "cbdos/abi/cbdos_abi.h"

namespace cbdos {
namespace abi {

// Devuelve la tabla del host para una interfaz (CBD_SYS, CBD_MEM...) o nullptr
// si el firmware no la provee. El loader la usa para resolver cbd_import_t.
const cbd_iface_hdr_t* findProvider(uint32_t id);

} // namespace abi
} // namespace cbdos
