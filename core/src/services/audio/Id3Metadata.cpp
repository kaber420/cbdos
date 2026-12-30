#include "Id3Metadata.hpp"
#include "cbdos/log.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <vector>

static const char* TAG = "Id3Metadata";

namespace cbdos {
namespace audio {

namespace {

constexpr uint32_t kMaxApicBytes = 512u * 1024u;
constexpr uint16_t kMaxPngDim = 600;
constexpr uint16_t kMaxJpegDim = 2000;
static uint8_t s_coverSlot = 0;

FILE* openFileWithSdFallback(const std::string& path, const char* mode) {
    FILE* f = fopen(path.c_str(), mode);
    if (f) return f;

    std::string altPath = path;
    if (altPath.rfind("/sdcard/", 0) == 0) {
        altPath = "/sd/" + altPath.substr(8);
        f = fopen(altPath.c_str(), mode);
    } else if (altPath.rfind("/sd/", 0) == 0) {
        altPath = "/sdcard/" + altPath.substr(4);
        f = fopen(altPath.c_str(), mode);
    }
    return f;
}

std::string toLowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

std::string toLvglPath(const std::string& fsPath) {
    if (fsPath.rfind("A:", 0) == 0 || fsPath.rfind("a:", 0) == 0) {
        return fsPath;
    }
    if (fsPath.rfind("/sdcard/", 0) == 0) {
        return "A:/" + fsPath.substr(8);
    }
    if (fsPath.rfind("/sd/", 0) == 0) {
        return "A:/" + fsPath.substr(4);
    }
    if (!fsPath.empty() && fsPath[0] == '/') {
        return "A:" + fsPath;
    }
    return "A:/" + fsPath;
}

std::string baseNameWithoutExt(const std::string& path) {
    size_t slash = path.find_last_of("/\\");
    std::string name = (slash != std::string::npos) ? path.substr(slash + 1) : path;
    size_t dot = name.find_last_of('.');
    if (dot != std::string::npos) {
        name = name.substr(0, dot);
    }
    return name;
}

std::string directoryOf(const std::string& path) {
    size_t slash = path.find_last_of("/\\");
    if (slash == std::string::npos) return "";
    return path.substr(0, slash);
}

void trimTrailing(std::string& s) {
    while (!s.empty() && (s.back() == '\0' || s.back() == ' ' || s.back() == '\r' || s.back() == '\n' || s.back() == '\t')) {
        s.pop_back();
    }
    size_t start = 0;
    while (start < s.size() && (s[start] == ' ' || s[start] == '\t')) {
        start++;
    }
    if (start > 0) {
        s.erase(0, start);
    }
}

uint32_t readSynchsafe32(const uint8_t* b) {
    return (static_cast<uint32_t>(b[0] & 0x7F) << 21) |
           (static_cast<uint32_t>(b[1] & 0x7F) << 14) |
           (static_cast<uint32_t>(b[2] & 0x7F) << 7)  |
            static_cast<uint32_t>(b[3] & 0x7F);
}

uint32_t readBigEndian32(const uint8_t* b) {
    return (static_cast<uint32_t>(b[0]) << 24) |
           (static_cast<uint32_t>(b[1]) << 16) |
           (static_cast<uint32_t>(b[2]) << 8)  |
            static_cast<uint32_t>(b[3]);
}

uint16_t readBigEndian16(const uint8_t* b) {
    return static_cast<uint16_t>((static_cast<uint16_t>(b[0]) << 8) | b[1]);
}

std::string decodeId3Text(const uint8_t* data, size_t len) {
    if (!data || len == 0) return "";
    uint8_t encoding = data[0];
    const uint8_t* p = data + 1;
    size_t rem = len - 1;
    std::string out;

    if (encoding == 0 || encoding == 3) {
        // ISO-8859-1 or UTF-8
        out.reserve(rem);
        for (size_t i = 0; i < rem; i++) {
            if (p[i] == 0) break;
            if (encoding == 0 && p[i] >= 0x80) {
                // Convert Latin-1 byte to UTF-8
                out.push_back(static_cast<char>(0xC0 | (p[i] >> 6)));
                out.push_back(static_cast<char>(0x80 | (p[i] & 0x3F)));
            } else {
                out.push_back(static_cast<char>(p[i]));
            }
        }
    } else if (encoding == 1 || encoding == 2) {
        // UTF-16 (with BOM for encoding 1, BE for encoding 2)
        bool littleEndian = false;
        size_t i = 0;
        if (rem >= 2) {
            if (p[0] == 0xFF && p[1] == 0xFE) {
                littleEndian = true;
                i = 2;
            } else if (p[0] == 0xFE && p[1] == 0xFF) {
                littleEndian = false;
                i = 2;
            } else if (encoding == 1) {
                littleEndian = true;
            }
        }
        out.reserve(rem / 2);
        while (i + 1 < rem) {
            uint16_t codeUnit = littleEndian
                ? static_cast<uint16_t>(p[i] | (p[i + 1] << 8))
                : static_cast<uint16_t>((p[i] << 8) | p[i + 1]);
            i += 2;
            if (codeUnit == 0) break;
            if (codeUnit < 0x80) {
                out.push_back(static_cast<char>(codeUnit));
            } else if (codeUnit < 0x100) {
                out.push_back(static_cast<char>(0xC0 | (codeUnit >> 6)));
                out.push_back(static_cast<char>(0x80 | (codeUnit & 0x3F)));
            } else {
                out.push_back('?');
            }
        }
    }

    trimTrailing(out);
    return out;
}

bool isPngMagic(const uint8_t* b, size_t n) {
    static const uint8_t kPngMagic[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
    return n >= 8 && std::memcmp(b, kPngMagic, 8) == 0;
}

bool isJpegMagic(const uint8_t* b, size_t n) {
    return n >= 2 && b[0] == 0xFF && b[1] == 0xD8;
}

bool probePngDimensions(FILE* f, long baseOffset, size_t fileLen, uint16_t& outW, uint16_t& outH) {
    if (fileLen < 24) return false;
    uint8_t hdr[24];
    fseek(f, baseOffset, SEEK_SET);
    if (fread(hdr, 1, sizeof(hdr), f) != sizeof(hdr)) return false;
    if (!isPngMagic(hdr, sizeof(hdr))) return false;
    uint32_t w = readBigEndian32(hdr + 16);
    uint32_t h = readBigEndian32(hdr + 20);
    if (w == 0 || h == 0 || w > kMaxPngDim || h > kMaxPngDim) {
        CBD_LOG_W(TAG, "PNG caratula rechazada por dimensiones: %lux%lu", (unsigned long)w, (unsigned long)h);
        return false;
    }
    outW = static_cast<uint16_t>(w);
    outH = static_cast<uint16_t>(h);
    return true;
}

bool probeJpegDimensions(FILE* f, long baseOffset, size_t fileLen, uint16_t& outW, uint16_t& outH) {
    if (fileLen < 4) return false;
    fseek(f, baseOffset, SEEK_SET);
    uint8_t magic[2];
    if (fread(magic, 1, 2, f) != 2 || !isJpegMagic(magic, 2)) return false;

    size_t consumed = 2;
    while (consumed + 4 <= fileLen) {
        int c = fgetc(f);
        if (c == EOF) break;
        consumed++;
        if (c != 0xFF) continue;

        // Skip fill 0xFF bytes
        int marker = fgetc(f);
        while (marker == 0xFF) {
            consumed++;
            marker = fgetc(f);
        }
        if (marker == EOF) break;
        consumed++;

        // Standalone markers without length
        if (marker == 0x00 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD9)) {
            continue;
        }
        if (marker == 0xDA) {
            // SOS reached without SOF
            break;
        }

        uint8_t lenBuf[2];
        if (fread(lenBuf, 1, 2, f) != 2) break;
        consumed += 2;
        uint16_t segLen = readBigEndian16(lenBuf);
        if (segLen < 2 || consumed + (segLen - 2) > fileLen) break;

        if (marker == 0xC2) {
            // Progressive JPEG: unsupported by LVGL tjpgd
            CBD_LOG_W(TAG, "JPEG progresivo (SOF2) no soportado por tjpgd; se omite caratula");
            return false;
        }

        if (marker == 0xC0 || marker == 0xC1) {
            uint8_t sof[5];
            if (segLen < 7 || fread(sof, 1, 5, f) != 5) return false;
            uint16_t h = readBigEndian16(sof + 1);
            uint16_t w = readBigEndian16(sof + 3);
            if (w == 0 || h == 0 || w > kMaxJpegDim || h > kMaxJpegDim) {
                CBD_LOG_W(TAG, "JPEG caratula rechazada por dimensiones: %ux%u", w, h);
                return false;
            }
            outW = w;
            outH = h;
            return true;
        }

        fseek(f, static_cast<long>(segLen - 2), SEEK_CUR);
        consumed += (segLen - 2);
    }

    return false;
}

bool extractApicToTempFile(FILE* f, uint32_t framePos, uint32_t frameSize, TrackMetadata& out) {
    if (frameSize < 4 || frameSize > kMaxApicBytes + 2048) return false;

    const size_t headerScan = std::min<size_t>(frameSize, 512);
    std::vector<uint8_t> hdr(headerScan);
    fseek(f, static_cast<long>(framePos), SEEK_SET);
    if (fread(hdr.data(), 1, headerScan, f) != headerScan) return false;

    uint8_t textEnc = hdr[0];
    size_t idx = 1;

    // MIME type (null-terminated ASCII)
    std::string mime;
    while (idx < headerScan && hdr[idx] != 0) {
        mime.push_back(static_cast<char>(std::tolower(hdr[idx])));
        idx++;
    }
    if (idx >= headerScan) return false;
    idx++; // skip MIME null terminator

    if (idx >= headerScan) return false;
    idx++; // skip picture type byte

    // Description (null-terminated, 2 bytes for UTF-16)
    if (textEnc == 1 || textEnc == 2) {
        while (idx + 1 < headerScan && !(hdr[idx] == 0 && hdr[idx + 1] == 0)) {
            idx += 2;
        }
        if (idx + 1 >= headerScan) return false;
        idx += 2;
    } else {
        while (idx < headerScan && hdr[idx] != 0) {
            idx++;
        }
        if (idx >= headerScan) return false;
        idx++;
    }

    if (idx >= frameSize) return false;
    uint32_t imgOffset = framePos + static_cast<uint32_t>(idx);
    uint32_t imgSize = frameSize - static_cast<uint32_t>(idx);
    if (imgSize < 24 || imgSize > kMaxApicBytes) {
        CBD_LOG_W(TAG, "APIC fuera de limite de tamano: %lu bytes", (unsigned long)imgSize);
        return false;
    }

    uint8_t magic[8] = {0};
    fseek(f, static_cast<long>(imgOffset), SEEK_SET);
    if (fread(magic, 1, sizeof(magic), f) != sizeof(magic)) return false;

    bool isJpeg = (mime == "image/jpeg" || mime == "image/jpg" || isJpegMagic(magic, sizeof(magic))) && isJpegMagic(magic, sizeof(magic));
    bool isPng = (mime == "image/png" || isPngMagic(magic, sizeof(magic))) && isPngMagic(magic, sizeof(magic));
    if (!isJpeg && !isPng) return false;

    uint16_t w = 0;
    uint16_t h = 0;
    bool dimsOk = isJpeg
        ? probeJpegDimensions(f, static_cast<long>(imgOffset), imgSize, w, h)
        : probePngDimensions(f, static_cast<long>(imgOffset), imgSize, w, h);
    if (!dimsOk) return false;

    const char* ext = isJpeg ? "jpg" : "png";
    uint8_t nextSlot = s_coverSlot ^ 1;
    char tmpName[48];
    std::snprintf(tmpName, sizeof(tmpName), ".cbdos_cover_%u.%s", nextSlot, ext);

    std::string tmpPathPrimary = std::string("/sdcard/") + tmpName;
    FILE* dst = openFileWithSdFallback(tmpPathPrimary, "wb");
    if (!dst) {
        CBD_LOG_W(TAG, "No se pudo crear archivo temporal de caratula: %s", tmpPathPrimary.c_str());
        return false;
    }

    fseek(f, static_cast<long>(imgOffset), SEEK_SET);
    uint8_t chunk[4096];
    uint32_t remaining = imgSize;
    bool writeOk = true;
    while (remaining > 0) {
        size_t toRead = std::min<size_t>(sizeof(chunk), remaining);
        size_t nRead = fread(chunk, 1, toRead, f);
        if (nRead == 0) {
            writeOk = false;
            break;
        }
        if (fwrite(chunk, 1, nRead, dst) != nRead) {
            writeOk = false;
            break;
        }
        remaining -= static_cast<uint32_t>(nRead);
    }
    fclose(dst);

    if (!writeOk) {
        return false;
    }

    s_coverSlot = nextSlot;
    out.coverLvglPath = std::string("A:/") + tmpName;
    out.coverWidth = w;
    out.coverHeight = h;
    out.hasCover = true;
    CBD_LOG_I(TAG, "Caratula APIC extraida: %s (%ux%u, %lu bytes)", out.coverLvglPath.c_str(), w, h, (unsigned long)imgSize);
    return true;
}

bool tryFolderCoverFallback(const std::string& audioPath, TrackMetadata& out) {
    std::string dir = directoryOf(audioPath);
    if (dir.empty()) return false;

    static const char* kCandidates[] = {
        "cover.jpg",
        "folder.jpg",
        "Cover.jpg",
        "Folder.jpg",
        "cover.png",
        "folder.png"
    };

    for (const char* name : kCandidates) {
        std::string fullPath = dir + "/" + name;
        FILE* f = openFileWithSdFallback(fullPath, "rb");
        if (!f) continue;

        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz <= 24 || sz > static_cast<long>(kMaxApicBytes * 2)) {
            fclose(f);
            continue;
        }

        std::string lower = toLowerCopy(name);
        uint16_t w = 0;
        uint16_t h = 0;
        bool ok = false;
        if (lower.ends_with(".jpg") || lower.ends_with(".jpeg")) {
            ok = probeJpegDimensions(f, 0, static_cast<size_t>(sz), w, h);
        } else if (lower.ends_with(".png")) {
            ok = probePngDimensions(f, 0, static_cast<size_t>(sz), w, h);
        }
        fclose(f);

        if (ok) {
            out.coverLvglPath = toLvglPath(fullPath);
            out.coverWidth = w;
            out.coverHeight = h;
            out.hasCover = true;
            CBD_LOG_I(TAG, "Caratula de carpeta detectada: %s (%ux%u)", out.coverLvglPath.c_str(), w, h);
            return true;
        }
    }
    return false;
}

} // namespace

bool parseTrackMetadata(const std::string& filepath, TrackMetadata& out) {
    out = TrackMetadata{};
    if (filepath.empty()) return false;

    std::string lowerPath = toLowerCopy(filepath);
    if (lowerPath.ends_with(".mp3")) {
        FILE* f = openFileWithSdFallback(filepath, "rb");
        if (f) {
            uint8_t header[10];
            if (fread(header, 1, sizeof(header), f) == sizeof(header) &&
                header[0] == 'I' && header[1] == 'D' && header[2] == '3') {

                uint8_t verMajor = header[3];
                uint32_t tagSize = readSynchsafe32(header + 6);
                uint32_t tagEnd = 10 + tagSize;

                // Skip extended header if present (bit 6 of flags)
                uint32_t pos = 10;
                if ((header[5] & 0x40) != 0 && pos + 4 <= tagEnd) {
                    uint8_t extHdr[4];
                    fseek(f, pos, SEEK_SET);
                    if (fread(extHdr, 1, 4, f) == 4) {
                        uint32_t extSize = (verMajor == 4) ? readSynchsafe32(extHdr) : readBigEndian32(extHdr);
                        pos += (verMajor == 4) ? extSize : (extSize + 4);
                    }
                }

                if (verMajor == 3 || verMajor == 4) {
                    int maxFrames = 64;
                    while (pos + 10 <= tagEnd && maxFrames-- > 0) {
                        uint8_t fhdr[10];
                        fseek(f, static_cast<long>(pos), SEEK_SET);
                        if (fread(fhdr, 1, 10, f) != 10) break;

                        if (fhdr[0] == 0 && fhdr[1] == 0 && fhdr[2] == 0 && fhdr[3] == 0) {
                            break; // padding reached
                        }

                        char frameId[5] = {
                            static_cast<char>(fhdr[0]),
                            static_cast<char>(fhdr[1]),
                            static_cast<char>(fhdr[2]),
                            static_cast<char>(fhdr[3]),
                            '\0'
                        };

                        uint32_t frameSize = (verMajor == 4)
                            ? readSynchsafe32(fhdr + 4)
                            : readBigEndian32(fhdr + 4);

                        if (frameSize == 0 || pos + 10 + frameSize > tagEnd) {
                            break;
                        }

                        uint32_t contentPos = pos + 10;
                        if (std::strcmp(frameId, "TIT2") == 0 ||
                            std::strcmp(frameId, "TPE1") == 0 ||
                            std::strcmp(frameId, "TALB") == 0) {
                            if (frameSize <= 512) {
                                std::vector<uint8_t> buf(frameSize);
                                fseek(f, static_cast<long>(contentPos), SEEK_SET);
                                if (fread(buf.data(), 1, frameSize, f) == frameSize) {
                                    std::string txt = decodeId3Text(buf.data(), frameSize);
                                    if (!txt.empty()) {
                                        if (std::strcmp(frameId, "TIT2") == 0) out.title = txt;
                                        else if (std::strcmp(frameId, "TPE1") == 0) out.artist = txt;
                                        else if (std::strcmp(frameId, "TALB") == 0) out.album = txt;
                                        out.hasMetadata = true;
                                    }
                                }
                            }
                        } else if (std::strcmp(frameId, "APIC") == 0 && !out.hasCover) {
                            extractApicToTempFile(f, contentPos, frameSize, out);
                        }

                        pos = contentPos + frameSize;
                    }
                }
            }
            fclose(f);
        }
    }

    if (!out.hasCover) {
        tryFolderCoverFallback(filepath, out);
    }

    if (out.title.empty()) {
        out.title = baseNameWithoutExt(filepath);
    }

    return out.hasMetadata || out.hasCover;
}

} // namespace audio
} // namespace cbdos
