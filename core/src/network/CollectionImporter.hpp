#pragma once

#include <string>

namespace cbdos {
namespace network {

enum class CollectionFormat {
    Unknown,
    PostmanV2,
    OpenApi3,
    YamlUnsupported
};

struct CollectionImportResult {
    bool ok = false;
    CollectionFormat format = CollectionFormat::Unknown;
    int imported = 0;
    int skipped = 0;
    int unresolvedVars = 0;
    std::string collectionName;
    std::string errorMessage;
};

class CollectionImporter {
public:
    static constexpr size_t kMaxFileBytes = 262144;    // 256 KB
    static constexpr int    kMaxEndpoints = 128;
    static constexpr size_t kMaxHeaders   = 16;
    static constexpr size_t kMaxUrlBytes  = 512;
    static constexpr size_t kMaxBodyBytes = 8192;      // 8 KB

    // Detecta el formato sin importar
    static CollectionFormat sniffFormat(const std::string& content);

    // Importa una colección Postman v2.x o spec OpenAPI 3 / Swagger 2 (JSON)
    // y persiste cada endpoint usando RestProberService::saveRequest().
    static CollectionImportResult import(const std::string& content,
                                         const std::string& collectionName = "");
};

} // namespace network
} // namespace cbdos
