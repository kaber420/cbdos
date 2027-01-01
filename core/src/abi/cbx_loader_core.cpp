#include "cbx_loader_core.hpp"
#include <cstring>

namespace cbdos {
namespace abi {

const char* cbxResultStr(CbxResult r) {
    switch (r) {
        case CbxResult::Ok:                return "ok";
        case CbxResult::BadMagic:          return "magic invalido";
        case CbxResult::BadVersion:        return "version de formato no soportada";
        case CbxResult::BadHeader:         return "cabecera inconsistente";
        case CbxResult::Truncated:         return "archivo truncado";
        case CbxResult::BadImageCrc:       return "CRC de imagen incorrecto";
        case CbxResult::BadRelocCrc:       return "CRC de relocalizaciones incorrecto";
        case CbxResult::RelocOutOfRange:   return "relocalizacion fuera de rango";
        case CbxResult::RelocUnknownType:  return "tipo de relocalizacion desconocido";
        case CbxResult::RelocOrphanLow:    return "LO12 sin su auipc";
        case CbxResult::ImportMissing:     return "import REQUIRED no disponible";
        case CbxResult::ImportTableInvalid:return "tabla de imports invalida";
    }
    return "?";
}

uint32_t crc32(uint32_t crc, const void* data, size_t len) {
    const uint8_t* p = static_cast<const uint8_t*>(data);
    crc = ~crc;
    for (size_t i = 0; i < len; i++) {
        crc ^= p[i];
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

CbxResult cbxValidateHeader(const cbx_header_t& h, size_t fileSize) {
    if (h.magic != CBX_MAGIC) return CbxResult::BadMagic;
    if (h.format_version != CBX_FORMAT_VERSION) return CbxResult::BadVersion;
    if (h.header_size != sizeof(cbx_header_t)) return CbxResult::BadHeader;

    // Aritmetica en 64 bits: los campos vienen de un archivo no confiable.
    uint64_t need = (uint64_t)h.header_size + h.slow_size + h.fast_size +
                    (uint64_t)h.reloc_count * sizeof(cbx_reloc_t);
    if (need > fileSize) return CbxResult::Truncated;
    if (h.slow_size == 0) return CbxResult::BadHeader;
    if (h.entry_offset >= h.slow_size) return CbxResult::BadHeader;
    if ((uint64_t)h.manifest_offset + sizeof(cbx_manifest_t) > h.slow_size)
        return CbxResult::BadHeader;
    if ((uint64_t)h.reloc_offset != (uint64_t)h.header_size + h.slow_size + h.fast_size)
        return CbxResult::BadHeader;
    return CbxResult::Ok;
}

namespace {

inline uint32_t rd32(const uint8_t* p) { uint32_t v; std::memcpy(&v, p, 4); return v; }
inline void wr32(uint8_t* p, uint32_t v) { std::memcpy(p, &v, 4); }

// Deltas de auipc cruzados, para que los PCREL_LO12 encuentren su parte HI.
// El empaquetador emite cada HI justo antes de sus LO.
constexpr uint32_t kRing = 32;
struct PcrelRing {
    struct { uint32_t key; uint32_t delta; } e[kRing];
    uint32_t pos = 0;
    PcrelRing() { for (auto& x : e) { x.key = 0xFFFFFFFFu; x.delta = 0; } }
};

} // namespace

CbxResult cbxApplyRelocs(const cbx_header_t& h, const CbxRegions& r,
                         const cbx_reloc_t* rel, uint32_t n) {
    PcrelRing ring;
    const uint32_t slowSpan = h.slow_size + h.bss_size;
    const uint32_t fastSpan = h.fast_size + h.fast_bss_size;

    for (uint32_t i = 0; i < n; i++) {
        uint32_t off  = CBX_RELOC_OFF(&rel[i]);
        uint32_t type = CBX_RELOC_TYPE(&rel[i]);
        bool siteFast = (rel[i].off_type & CBX_RELOC_SITE_FAST) != 0;
        bool valFast  = (rel[i].value & CBX_RELOC_VAL_FAST) != 0;
        uint32_t val  = rel[i].value & ~CBX_RELOC_VAL_FAST;

        if (siteFast && !r.fast) return CbxResult::RelocOutOfRange;
        if (valFast && !r.fast && type <= CBX_R_PCREL_HI20) return CbxResult::RelocOutOfRange;

        uint32_t siteSize = siteFast ? h.fast_size : h.slow_size;
        if ((uint64_t)off + 4 > siteSize) return CbxResult::RelocOutOfRange;
        if (type <= CBX_R_PCREL_HI20 && val > (valFast ? fastSpan : slowSpan))
            return CbxResult::RelocOutOfRange;

        uint8_t* site = (siteFast ? r.fast : r.slow) + off;
        uint32_t pc   = (siteFast ? r.fastExec : r.slowExec) + off;
        uint32_t v    = (valFast ? r.fastExec : r.slowExec) + val;
        uint32_t insn = rd32(site);

        switch (type) {
            case CBX_R_PCREL_HI20: {
                v -= pc;
                auto& e = ring.e[ring.pos % kRing];
                e.key = off | (siteFast ? CBX_RELOC_VAL_FAST : 0);
                e.delta = v;
                ring.pos++;
                type = CBX_R_HI20;
                break;
            }
            case CBX_R_PCREL_LO12_I:
            case CBX_R_PCREL_LO12_S: {
                uint32_t k = 0;
                while (k < kRing && ring.e[k].key != rel[i].value) k++;
                if (k == kRing) return CbxResult::RelocOrphanLow;
                v = ring.e[k].delta;
                type = (type == CBX_R_PCREL_LO12_I) ? CBX_R_LO12_I : CBX_R_LO12_S;
                break;
            }
            case CBX_R_DIFF32: {
                // FAST se movio (fastExec - link base) respecto a SLOW (slowExec).
                uint32_t shift = (r.fastExec - CBX_FAST_LINK_BASE) - r.slowExec;
                wr32(site, insn + (rel[i].value == 1 ? shift : (0u - shift)));
                continue;
            }
            default: break;
        }

        uint32_t lo = v & 0xFFF;
        switch (type) {
            case CBX_R_ABS32:
                insn = v;
                break;
            case CBX_R_HI20:
                insn = (insn & 0xFFFu) | ((v + 0x800u) & 0xFFFFF000u);
                break;
            case CBX_R_LO12_I:
                insn = (insn & 0x000FFFFFu) | (lo << 20);
                break;
            case CBX_R_LO12_S:
                insn = (insn & 0x01FFF07Fu) | ((lo >> 5) << 25) | ((lo & 0x1Fu) << 7);
                break;
            default:
                return CbxResult::RelocUnknownType;
        }
        wr32(site, insn);
    }
    return CbxResult::Ok;
}

CbxResult cbxResolveImports(cbd_import_t* imports, uint32_t count, CbxProviderLookup lookup) {
    if (count && (!imports || !lookup)) return CbxResult::ImportTableInvalid;
    for (uint32_t i = 0; i < count; i++) {
        const cbd_iface_hdr_t* p = lookup(imports[i].id);
        bool ok = p && p->id == imports[i].id && p->version >= imports[i].min_version;
        if (ok) {
            imports[i].ptr = p;
        } else if (imports[i].flags == CBD_IMPORT_OPTIONAL) {
            imports[i].ptr = nullptr;
        } else {
            imports[i].ptr = nullptr;
            return CbxResult::ImportMissing;
        }
    }
    return CbxResult::Ok;
}

} // namespace abi
} // namespace cbdos
