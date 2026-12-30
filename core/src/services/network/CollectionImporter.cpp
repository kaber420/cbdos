#include "CollectionImporter.hpp"
#include "RestProberService.hpp"
#include "cJSON.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <strings.h>

namespace cbdos {
namespace network {

namespace {

int countTemplateVars(const std::string& s) {
    int count = 0;
    size_t pos = 0;
    while ((pos = s.find("{{", pos)) != std::string::npos) {
        size_t close = s.find("}}", pos + 2);
        if (close == std::string::npos) break;
        count++;
        pos = close + 2;
    }
    return count;
}

std::string toLowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

bool isHttpMethodKey(const std::string& lower) {
    return lower == "get" || lower == "post" || lower == "put" ||
           lower == "delete" || lower == "patch" || lower == "head";
}

bool hasHeaderCaseInsensitive(const std::vector<http::HttpHeader>& headers, const char* key) {
    for (const auto& h : headers) {
        if (strcasecmp(h.key.c_str(), key) == 0) return true;
    }
    return false;
}

void saveImportedEndpoint(const std::string& name,
                          const http::HttpRequest& req,
                          CollectionImportResult& result) {
    if (result.imported >= CollectionImporter::kMaxEndpoints) {
        result.skipped++;
        return;
    }
    if (req.url.empty() || req.url.size() > CollectionImporter::kMaxUrlBytes) {
        result.skipped++;
        return;
    }

    http::HttpRequest cleanReq = req;
    if (cleanReq.body.size() > CollectionImporter::kMaxBodyBytes) {
        cleanReq.body.resize(CollectionImporter::kMaxBodyBytes);
    }
    if (cleanReq.headers.size() > CollectionImporter::kMaxHeaders) {
        cleanReq.headers.resize(CollectionImporter::kMaxHeaders);
    }

    result.unresolvedVars += countTemplateVars(cleanReq.url);
    result.unresolvedVars += countTemplateVars(cleanReq.body);
    for (const auto& h : cleanReq.headers) {
        result.unresolvedVars += countTemplateVars(h.key);
        result.unresolvedVars += countTemplateVars(h.value);
    }

    if (RestProberService::getInstance().saveRequest(name, cleanReq)) {
        result.imported++;
    } else {
        result.skipped++;
    }
}

void walkPostmanItems(cJSON* items,
                      const std::string& prefix,
                      int depth,
                      CollectionImportResult& result) {
    if (!items || !cJSON_IsArray(items) || depth > 3) return;

    cJSON* entry = nullptr;
    cJSON_ArrayForEach(entry, items) {
        if (!cJSON_IsObject(entry)) continue;
        if (result.imported >= CollectionImporter::kMaxEndpoints) {
            result.skipped++;
            continue;
        }

        cJSON* nameObj = cJSON_GetObjectItemCaseSensitive(entry, "name");
        std::string itemName = (cJSON_IsString(nameObj) && nameObj->valuestring)
                                   ? nameObj->valuestring
                                   : "req";
        std::string fullName = prefix.empty() ? itemName : (prefix + "_" + itemName);

        cJSON* subItems = cJSON_GetObjectItemCaseSensitive(entry, "item");
        if (subItems && cJSON_IsArray(subItems)) {
            walkPostmanItems(subItems, fullName, depth + 1, result);
            continue;
        }

        cJSON* reqObj = cJSON_GetObjectItemCaseSensitive(entry, "request");
        if (!reqObj || !cJSON_IsObject(reqObj)) {
            result.skipped++;
            continue;
        }

        http::HttpRequest req;

        cJSON* methodObj = cJSON_GetObjectItemCaseSensitive(reqObj, "method");
        if (cJSON_IsString(methodObj) && methodObj->valuestring) {
            req.method = http::stringToHttpMethod(methodObj->valuestring);
        }

        cJSON* urlObj = cJSON_GetObjectItemCaseSensitive(reqObj, "url");
        if (cJSON_IsString(urlObj) && urlObj->valuestring) {
            req.url = urlObj->valuestring;
        } else if (cJSON_IsObject(urlObj)) {
            cJSON* rawObj = cJSON_GetObjectItemCaseSensitive(urlObj, "raw");
            if (cJSON_IsString(rawObj) && rawObj->valuestring) {
                req.url = rawObj->valuestring;
            }
        }

        cJSON* hdrArr = cJSON_GetObjectItemCaseSensitive(reqObj, "header");
        if (hdrArr && cJSON_IsArray(hdrArr)) {
            cJSON* hdr = nullptr;
            cJSON_ArrayForEach(hdr, hdrArr) {
                if (req.headers.size() >= CollectionImporter::kMaxHeaders) break;
                if (!cJSON_IsObject(hdr)) continue;
                cJSON* disabled = cJSON_GetObjectItemCaseSensitive(hdr, "disabled");
                if (cJSON_IsBool(disabled) && cJSON_IsTrue(disabled)) continue;
                cJSON* k = cJSON_GetObjectItemCaseSensitive(hdr, "key");
                cJSON* v = cJSON_GetObjectItemCaseSensitive(hdr, "value");
                if (cJSON_IsString(k) && k->valuestring && k->valuestring[0] != '\0') {
                    req.headers.push_back({
                        k->valuestring,
                        (cJSON_IsString(v) && v->valuestring) ? v->valuestring : ""
                    });
                }
            }
        }

        cJSON* bodyObj = cJSON_GetObjectItemCaseSensitive(reqObj, "body");
        if (bodyObj && cJSON_IsObject(bodyObj)) {
            cJSON* modeObj = cJSON_GetObjectItemCaseSensitive(bodyObj, "mode");
            std::string mode = (cJSON_IsString(modeObj) && modeObj->valuestring)
                                   ? modeObj->valuestring
                                   : "raw";
            if (mode == "raw") {
                cJSON* rawBody = cJSON_GetObjectItemCaseSensitive(bodyObj, "raw");
                if (cJSON_IsString(rawBody) && rawBody->valuestring) {
                    req.body = rawBody->valuestring;
                }
            } else if (mode == "urlencoded") {
                cJSON* formArr = cJSON_GetObjectItemCaseSensitive(bodyObj, "urlencoded");
                if (formArr && cJSON_IsArray(formArr)) {
                    std::string formStr;
                    cJSON* field = nullptr;
                    cJSON_ArrayForEach(field, formArr) {
                        if (!cJSON_IsObject(field)) continue;
                        cJSON* k = cJSON_GetObjectItemCaseSensitive(field, "key");
                        cJSON* v = cJSON_GetObjectItemCaseSensitive(field, "value");
                        if (!cJSON_IsString(k) || !k->valuestring) continue;
                        if (!formStr.empty()) formStr += "&";
                        formStr += k->valuestring;
                        formStr += "=";
                        if (cJSON_IsString(v) && v->valuestring) formStr += v->valuestring;
                    }
                    req.body = formStr;
                    if (!hasHeaderCaseInsensitive(req.headers, "Content-Type") &&
                        req.headers.size() < CollectionImporter::kMaxHeaders) {
                        req.headers.push_back({"Content-Type", "application/x-www-form-urlencoded"});
                    }
                }
            }
        }

        saveImportedEndpoint(fullName, req, result);
    }
}

void importOpenApi(cJSON* root,
                   const std::string& colPrefix,
                   CollectionImportResult& result) {
    // 1. Determinar base URL
    std::string baseUrl;
    cJSON* servers = cJSON_GetObjectItemCaseSensitive(root, "servers");
    if (servers && cJSON_IsArray(servers) && cJSON_GetArraySize(servers) > 0) {
        cJSON* srv0 = cJSON_GetArrayItem(servers, 0);
        cJSON* srvUrl = srv0 ? cJSON_GetObjectItemCaseSensitive(srv0, "url") : nullptr;
        if (cJSON_IsString(srvUrl) && srvUrl->valuestring) {
            baseUrl = srvUrl->valuestring;
        }
    }
    if (baseUrl.empty()) {
        // Fallback Swagger 2.0
        cJSON* host = cJSON_GetObjectItemCaseSensitive(root, "host");
        cJSON* basePath = cJSON_GetObjectItemCaseSensitive(root, "basePath");
        if (cJSON_IsString(host) && host->valuestring) {
            baseUrl = std::string("http://") + host->valuestring;
            if (cJSON_IsString(basePath) && basePath->valuestring) {
                baseUrl += basePath->valuestring;
            }
        } else {
            baseUrl = "http://localhost";
        }
    }
    while (baseUrl.size() > 1 && baseUrl.back() == '/') {
        baseUrl.pop_back();
    }

    // 2. Iterar paths x verbos HTTP
    cJSON* paths = cJSON_GetObjectItemCaseSensitive(root, "paths");
    if (!paths || !cJSON_IsObject(paths)) {
        result.errorMessage = "OpenAPI sin objeto 'paths'";
        return;
    }

    cJSON* pathItem = nullptr;
    cJSON_ArrayForEach(pathItem, paths) {
        if (!pathItem->string || !cJSON_IsObject(pathItem)) continue;
        std::string pathStr = pathItem->string;

        cJSON* op = nullptr;
        cJSON_ArrayForEach(op, pathItem) {
            if (!op->string || !cJSON_IsObject(op)) continue;
            std::string methodLower = toLowerAscii(op->string);
            if (!isHttpMethodKey(methodLower)) continue;

            if (result.imported >= CollectionImporter::kMaxEndpoints) {
                result.skipped++;
                continue;
            }

            http::HttpRequest req;
            req.method = http::stringToHttpMethod(methodLower);

            std::string queryStr;
            cJSON* params = cJSON_GetObjectItemCaseSensitive(op, "parameters");
            if (params && cJSON_IsArray(params)) {
                cJSON* p = nullptr;
                cJSON_ArrayForEach(p, params) {
                    if (!cJSON_IsObject(p)) continue;
                    cJSON* inObj = cJSON_GetObjectItemCaseSensitive(p, "in");
                    cJSON* nameObj = cJSON_GetObjectItemCaseSensitive(p, "name");
                    if (cJSON_IsString(inObj) && inObj->valuestring &&
                        strcmp(inObj->valuestring, "query") == 0 &&
                        cJSON_IsString(nameObj) && nameObj->valuestring) {
                        queryStr += queryStr.empty() ? "?" : "&";
                        queryStr += nameObj->valuestring;
                        queryStr += "=";
                    }
                }
            }

            std::string url = baseUrl;
            if (!pathStr.empty() && pathStr[0] != '/') url += "/";
            url += pathStr + queryStr;
            req.url = url;

            cJSON* reqBody = cJSON_GetObjectItemCaseSensitive(op, "requestBody");
            if (reqBody && cJSON_IsObject(reqBody)) {
                req.body = "{}";
                req.headers.push_back({"Content-Type", "application/json"});
            }

            std::string epName;
            cJSON* summary = cJSON_GetObjectItemCaseSensitive(op, "summary");
            cJSON* opId = cJSON_GetObjectItemCaseSensitive(op, "operationId");
            if (cJSON_IsString(summary) && summary->valuestring && summary->valuestring[0] != '\0') {
                epName = summary->valuestring;
            } else if (cJSON_IsString(opId) && opId->valuestring && opId->valuestring[0] != '\0') {
                epName = opId->valuestring;
            } else {
                epName = std::string(http::httpMethodToString(req.method)) + "_" + pathStr;
            }

            std::string fullName = colPrefix.empty() ? epName : (colPrefix + "_" + epName);
            saveImportedEndpoint(fullName, req, result);
        }
    }
}

} // namespace

CollectionFormat CollectionImporter::sniffFormat(const std::string& content) {
    if (content.empty()) return CollectionFormat::Unknown;

    size_t first = content.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return CollectionFormat::Unknown;

    // Detectar YAML no soportado
    if (content[first] != '{') {
        std::string head = content.substr(first, 128);
        if (head.find("openapi:") != std::string::npos ||
            head.find("swagger:") != std::string::npos) {
            return CollectionFormat::YamlUnsupported;
        }
        return CollectionFormat::Unknown;
    }

    if (content.find("\"openapi\"") != std::string::npos ||
        content.find("\"swagger\"") != std::string::npos) {
        return CollectionFormat::OpenApi3;
    }
    if (content.find("\"item\"") != std::string::npos &&
        content.find("\"request\"") != std::string::npos) {
        return CollectionFormat::PostmanV2;
    }
    return CollectionFormat::Unknown;
}

CollectionImportResult CollectionImporter::import(const std::string& content,
                                                  const std::string& collectionName) {
    CollectionImportResult result;
    if (content.empty()) {
        result.errorMessage = "Archivo vacio";
        return result;
    }
    if (content.size() > kMaxFileBytes) {
        result.errorMessage = "Limite excedido (max 256 KB)";
        return result;
    }

    result.format = sniffFormat(content);
    if (result.format == CollectionFormat::YamlUnsupported) {
        result.errorMessage = "YAML no soportado; exporta como JSON";
        return result;
    }
    if (result.format == CollectionFormat::Unknown) {
        result.errorMessage = "Formato no reconocido (Postman v2 / OpenAPI JSON)";
        return result;
    }

    cJSON* root = cJSON_Parse(content.c_str());
    if (!root || !cJSON_IsObject(root)) {
        if (root) cJSON_Delete(root);
        result.errorMessage = "JSON invalido";
        return result;
    }

    std::string prefix = collectionName;
    cJSON* infoObj = cJSON_GetObjectItemCaseSensitive(root, "info");
    if (prefix.empty() && infoObj && cJSON_IsObject(infoObj)) {
        cJSON* t = cJSON_GetObjectItemCaseSensitive(infoObj, "title");
        cJSON* n = cJSON_GetObjectItemCaseSensitive(infoObj, "name");
        if (cJSON_IsString(t) && t->valuestring) prefix = t->valuestring;
        else if (cJSON_IsString(n) && n->valuestring) prefix = n->valuestring;
    }
    if (prefix.empty()) {
        prefix = (result.format == CollectionFormat::OpenApi3) ? "api" : "col";
    }
    result.collectionName = prefix;

    if (result.format == CollectionFormat::PostmanV2) {
        cJSON* items = cJSON_GetObjectItemCaseSensitive(root, "item");
        walkPostmanItems(items, prefix, 0, result);
    } else if (result.format == CollectionFormat::OpenApi3) {
        importOpenApi(root, prefix, result);
    }

    cJSON_Delete(root);

    if (result.imported > 0) {
        result.ok = true;
    } else if (result.errorMessage.empty()) {
        result.errorMessage = "No se encontraron endpoints validos";
    }
    return result;
}

} // namespace network
} // namespace cbdos
