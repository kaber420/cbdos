#include "RestProberService.hpp"
#include "cbdos/network.hpp"
#include "cbdos/storage.hpp"
#include "cJSON.h"

#include <algorithm>
#include <cstdio>

namespace cbdos {
namespace network {

namespace {

std::string sanitizeFilename(const std::string& name) {
    std::string clean;
    clean.reserve(name.size());
    for (char c : name) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_' || c == '-') {
            clean += c;
        } else if (c == ' ' || c == '/' || c == '\\' || c == '.') {
            if (clean.empty() || clean.back() != '_') {
                clean += '_';
            }
        }
    }
    while (!clean.empty() && clean.back() == '_') clean.pop_back();
    if (clean.empty()) clean = "req_item";
    if (clean.size() > 48) clean.resize(48);
    return clean;
}

void parseRequestFromJson(cJSON* root, http::HttpRequest& outReq) {
    if (!root || !cJSON_IsObject(root)) return;

    cJSON* method = cJSON_GetObjectItemCaseSensitive(root, "method");
    if (cJSON_IsString(method) && method->valuestring) {
        outReq.method = http::stringToHttpMethod(method->valuestring);
    }

    cJSON* url = cJSON_GetObjectItemCaseSensitive(root, "url");
    if (cJSON_IsString(url) && url->valuestring) {
        outReq.url = url->valuestring;
    }

    cJSON* body = cJSON_GetObjectItemCaseSensitive(root, "body");
    if (cJSON_IsString(body) && body->valuestring) {
        outReq.body = body->valuestring;
    }

    cJSON* timeout = cJSON_GetObjectItemCaseSensitive(root, "timeoutMs");
    if (cJSON_IsNumber(timeout) && timeout->valueint > 0) {
        outReq.timeoutMs = static_cast<uint32_t>(timeout->valueint);
    }

    cJSON* insecure = cJSON_GetObjectItemCaseSensitive(root, "insecure");
    if (cJSON_IsBool(insecure)) {
        outReq.insecure = cJSON_IsTrue(insecure);
    }

    outReq.headers.clear();
    cJSON* headers = cJSON_GetObjectItemCaseSensitive(root, "headers");
    if (cJSON_IsArray(headers)) {
        cJSON* item = nullptr;
        cJSON_ArrayForEach(item, headers) {
            if (!cJSON_IsObject(item)) continue;
            cJSON* k = cJSON_GetObjectItemCaseSensitive(item, "key");
            cJSON* v = cJSON_GetObjectItemCaseSensitive(item, "value");
            if (cJSON_IsString(k) && k->valuestring && k->valuestring[0] != '\0') {
                outReq.headers.push_back({
                    k->valuestring,
                    (cJSON_IsString(v) && v->valuestring) ? v->valuestring : ""
                });
            }
        }
    }
}

bool isValidIpv4(const std::string& ip) {
    return !ip.empty() && ip != "0.0.0.0";
}

std::string deriveSubnetPrefix(const std::string& ip) {
    size_t lastDot = ip.rfind('.');
    if (lastDot == std::string::npos || lastDot == 0) {
        return "";
    }
    return ip.substr(0, lastDot + 1);
}

} // namespace

RestProberService& RestProberService::getInstance() {
    static RestProberService instance;
    return instance;
}

RestProberService::RestProberService() {
    m_mutex = cbdos::rtos::createMutex();
}

RestProberService::~RestProberService() {
    if (m_mutex) {
        cbdos::rtos::deleteMutex(m_mutex);
        m_mutex = nullptr;
    }
}

std::string RestProberService::getStorageDirectory() {
    std::string dir = "/sdcard/requests";
    if (!cbdos::storage::isSdMounted()) {
        dir = "/littlefs/requests";
    }
    cbdos::storage::makeDir(dir.c_str());
    return dir;
}

std::string RestProberService::getEnvVarsPath() {
    return getStorageDirectory() + "/env_vars.json";
}

std::string RestProberService::getDetectedGatewayIp() const {
    auto eth = cbdos::network::getEthernetInfo();
    if (eth.linkUp && isValidIpv4(eth.gateway)) {
        return eth.gateway;
    }
    std::string ip = cbdos::network::getIpAddress();
    if (isValidIpv4(ip)) {
        std::string prefix = deriveSubnetPrefix(ip);
        if (!prefix.empty()) {
            return prefix + "1";
        }
    }
    return "192.168.1.1";
}

std::string RestProberService::getDetectedSubnetPrefix() const {
    std::string gw = getDetectedGatewayIp();
    std::string prefix = deriveSubnetPrefix(gw);
    return prefix.empty() ? "192.168.1." : prefix;
}

bool RestProberService::formatJsonPretty(const std::string& raw,
                                         std::string& outPretty,
                                         std::string& outError) {
    outPretty.clear();
    outError.clear();
    if (raw.empty()) {
        outError = "JSON vacio";
        return false;
    }

    cJSON* root = cJSON_Parse(raw.c_str());
    if (!root) {
        const char* errPtr = cJSON_GetErrorPtr();
        outError = errPtr ? std::string("Error JSON cerca de: ") + std::string(errPtr).substr(0, 24)
                          : "Sintaxis JSON invalida";
        return false;
    }

    char* printed = cJSON_Print(root);
    cJSON_Delete(root);
    if (!printed) {
        outError = "Sin memoria para formatear JSON";
        return false;
    }

    outPretty = printed;
    cJSON_free(printed);
    return true;
}

std::string RestProberService::encodeBase64(const std::string& input) {
    static constexpr char kTable[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    std::string out;
    out.reserve(((input.size() + 2) / 3) * 4);

    int val = 0;
    int valb = -6;
    for (unsigned char c : input) {
        val = (val << 8) + c;
        valb += 8;
        while (valb >= 0) {
            out.push_back(kTable[(val >> valb) & 0x3F]);
            valb -= 6;
        }
    }
    if (valb > -6) {
        out.push_back(kTable[((val << 8) >> (valb + 8)) & 0x3F]);
    }
    while (out.size() % 4) {
        out.push_back('=');
    }
    return out;
}

std::vector<EnvVar> RestProberService::listEnvVars() {
    std::vector<EnvVar> vars;
    std::string path = getEnvVarsPath();
    std::string content = cbdos::storage::readFile(path.c_str());
    if (content.empty()) return vars;

    cJSON* root = cJSON_Parse(content.c_str());
    if (!root || !cJSON_IsObject(root)) {
        if (root) cJSON_Delete(root);
        return vars;
    }

    cJSON* item = nullptr;
    cJSON_ArrayForEach(item, root) {
        if (item->string && cJSON_IsString(item) && item->valuestring) {
            vars.push_back({item->string, item->valuestring});
        }
    }
    cJSON_Delete(root);
    return vars;
}

bool RestProberService::saveEnvVars(const std::vector<EnvVar>& vars) {
    cJSON* root = cJSON_CreateObject();
    if (!root) return false;

    for (const auto& v : vars) {
        if (!v.key.empty()) {
            cJSON_AddStringToObject(root, v.key.c_str(), v.value.c_str());
        }
    }

    char* printed = cJSON_Print(root);
    cJSON_Delete(root);
    if (!printed) return false;

    std::string path = getEnvVarsPath();
    bool ok = cbdos::storage::writeFile(path.c_str(), printed);
    cJSON_free(printed);
    return ok;
}

bool RestProberService::setEnvVar(const std::string& key, const std::string& value) {
    if (key.empty()) return false;
    auto vars = listEnvVars();
    bool found = false;
    for (auto& v : vars) {
        if (v.key == key) {
            v.value = value;
            found = true;
            break;
        }
    }
    if (!found) {
        vars.push_back({key, value});
    }
    return saveEnvVars(vars);
}

bool RestProberService::deleteEnvVar(const std::string& key) {
    auto vars = listEnvVars();
    auto it = std::remove_if(vars.begin(), vars.end(),
                             [&key](const EnvVar& v) { return v.key == key; });
    if (it == vars.end()) return false;
    vars.erase(it, vars.end());
    return saveEnvVars(vars);
}

std::string RestProberService::resolveVariables(const std::string& input, int* unresolvedCount) {
    if (unresolvedCount) *unresolvedCount = 0;
    if (input.find("{{") == std::string::npos) return input;

    auto vars = listEnvVars();
    auto lookup = [&](const std::string& key, std::string& outVal) -> bool {
        for (const auto& v : vars) {
            if (v.key == key) {
                outVal = v.value;
                return true;
            }
        }
        if (key == "gateway") {
            outVal = getDetectedGatewayIp();
            return true;
        }
        if (key == "iot_ip") {
            outVal = getDetectedSubnetPrefix() + "100";
            return true;
        }
        return false;
    };

    std::string out;
    out.reserve(input.size() + 32);
    size_t pos = 0;
    while (pos < input.size()) {
        size_t open = input.find("{{", pos);
        if (open == std::string::npos) {
            out.append(input, pos, std::string::npos);
            break;
        }
        out.append(input, pos, open - pos);
        size_t close = input.find("}}", open + 2);
        if (close == std::string::npos) {
            out.append(input, open, std::string::npos);
            break;
        }

        std::string key = input.substr(open + 2, close - (open + 2));
        // Trim whitespace inside {{ key }}
        size_t first = key.find_first_not_of(" \t");
        size_t last = key.find_last_not_of(" \t");
        if (first != std::string::npos && last != std::string::npos) {
            key = key.substr(first, last - first + 1);
        }

        std::string val;
        if (!key.empty() && lookup(key, val)) {
            out.append(val);
        } else {
            out.append(input, open, (close + 2) - open);
            if (unresolvedCount) (*unresolvedCount)++;
        }
        pos = close + 2;
    }
    return out;
}

bool RestProberService::sendRequestAsync(const http::HttpRequest& request,
                                         std::function<void(const http::HttpResponse&)> onComplete) {
    bool expected = false;
    if (!m_busy.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        return false; // Ya hay una petición en curso
    }

    // Verificar si hay red activa antes de lanzar la tarea.
    // No invocamos onComplete de forma síncrona para evitar doble manejo en UI.
    if (!cbdos::network::isConnected()) {
        http::HttpResponse res;
        res.statusCode = 0;
        res.success = false;
        res.errorMessage = "Sin conexion de red (Wi-Fi/Ethernet inactivo)";

        if (m_mutex) cbdos::rtos::lockMutex(m_mutex);
        m_activeRequest = request;
        m_lastResponse = res;
        m_onComplete = nullptr;
        m_busy.store(false, std::memory_order_release);
        if (m_mutex) cbdos::rtos::unlockMutex(m_mutex);
        return false;
    }

    if (m_mutex) {
        cbdos::rtos::lockMutex(m_mutex);
        m_activeRequest = request;
        m_onComplete = onComplete;
        cbdos::rtos::unlockMutex(m_mutex);
    } else {
        m_activeRequest = request;
        m_onComplete = onComplete;
    }

    // Despachar a tarea en Core 0
    cbdos::rtos::TaskHandle task = cbdos::rtos::createTask(
        taskWorker, "rest_prober_task", 12288, this, 3, 0);

    if (!task && m_busy.load(std::memory_order_acquire)) {
        http::HttpResponse res;
        res.statusCode = 0;
        res.success = false;
        res.errorMessage = "No se pudo crear tarea de red";
        if (m_mutex) cbdos::rtos::lockMutex(m_mutex);
        m_lastResponse = res;
        m_onComplete = nullptr;
        m_busy.store(false, std::memory_order_release);
        if (m_mutex) cbdos::rtos::unlockMutex(m_mutex);
        return false;
    }

    return true;
}

void RestProberService::taskWorker(void* param) {
    auto* self = static_cast<RestProberService*>(param);
    if (self) {
        self->runWorker();
    }
    cbdos::rtos::deleteTask(nullptr);
}

void RestProberService::runWorker() {
    http::HttpRequest originalReq;
    std::function<void(const http::HttpResponse&)> cbCopy;

    if (m_mutex) cbdos::rtos::lockMutex(m_mutex);
    originalReq = m_activeRequest;
    cbCopy = m_onComplete;
    if (m_mutex) cbdos::rtos::unlockMutex(m_mutex);

    // Resolver variables {{clave}} antes de enviar por HAL
    http::HttpRequest resolvedReq = originalReq;
    resolvedReq.url = resolveVariables(resolvedReq.url);
    resolvedReq.body = resolveVariables(resolvedReq.body);
    for (auto& hdr : resolvedReq.headers) {
        hdr.key = resolveVariables(hdr.key);
        hdr.value = resolveVariables(hdr.value);
    }

    // Ejecución a través del contrato HAL cbdos::http
    http::HttpResponse response = cbdos::http::execute(resolvedReq);

    HistoryEntry entry;
    entry.request = originalReq;
    entry.statusCode = response.statusCode;
    entry.rttMs = response.rttMs;
    entry.success = response.success;
    entry.errorMessage = response.errorMessage;

    if (m_mutex) cbdos::rtos::lockMutex(m_mutex);
    m_lastResponse = response;
    m_history.insert(m_history.begin(), entry);
    if (m_history.size() > kMaxHistoryEntries) {
        m_history.resize(kMaxHistoryEntries);
    }
    m_busy.store(false, std::memory_order_release);
    if (m_mutex) cbdos::rtos::unlockMutex(m_mutex);

    if (cbCopy) {
        cbCopy(response);
    }
}

http::HttpResponse RestProberService::getLastResponse() const {
    http::HttpResponse res;
    if (m_mutex) cbdos::rtos::lockMutex(m_mutex);
    res = m_lastResponse;
    if (m_mutex) cbdos::rtos::unlockMutex(m_mutex);
    return res;
}

http::HttpRequest RestProberService::getLastRequest() const {
    http::HttpRequest req;
    if (m_mutex) cbdos::rtos::lockMutex(m_mutex);
    req = m_activeRequest;
    if (m_mutex) cbdos::rtos::unlockMutex(m_mutex);
    return req;
}

std::vector<HistoryEntry> RestProberService::getHistory() const {
    std::vector<HistoryEntry> copy;
    if (m_mutex) cbdos::rtos::lockMutex(m_mutex);
    copy = m_history;
    if (m_mutex) cbdos::rtos::unlockMutex(m_mutex);
    return copy;
}

void RestProberService::clearHistory() {
    if (m_mutex) cbdos::rtos::lockMutex(m_mutex);
    m_history.clear();
    if (m_mutex) cbdos::rtos::unlockMutex(m_mutex);
}

bool RestProberService::saveRequest(const std::string& name, const http::HttpRequest& req) {
    std::string dir = getStorageDirectory();
    std::string safeName = sanitizeFilename(name);
    std::string path = dir + "/" + safeName + ".json";

    cJSON* root = cJSON_CreateObject();
    if (!root) return false;

    cJSON_AddStringToObject(root, "name", name.c_str());
    cJSON_AddStringToObject(root, "method", http::httpMethodToString(req.method));
    cJSON_AddStringToObject(root, "url", req.url.c_str());
    cJSON_AddStringToObject(root, "body", req.body.c_str());
    cJSON_AddNumberToObject(root, "timeoutMs", static_cast<double>(req.timeoutMs));
    cJSON_AddBoolToObject(root, "insecure", req.insecure);

    cJSON* headersArr = cJSON_AddArrayToObject(root, "headers");
    if (headersArr) {
        for (const auto& hdr : req.headers) {
            if (hdr.key.empty()) continue;
            cJSON* obj = cJSON_CreateObject();
            if (!obj) continue;
            cJSON_AddStringToObject(obj, "key", hdr.key.c_str());
            cJSON_AddStringToObject(obj, "value", hdr.value.c_str());
            cJSON_AddItemToArray(headersArr, obj);
        }
    }

    char* printed = cJSON_Print(root);
    cJSON_Delete(root);
    if (!printed) return false;

    bool ok = cbdos::storage::writeFile(path.c_str(), printed);
    cJSON_free(printed);
    return ok;
}

bool RestProberService::loadRequest(const std::string& filename, http::HttpRequest& outReq) {
    std::string dir = getStorageDirectory();
    std::string path = dir + "/" + filename;
    std::string content = cbdos::storage::readFile(path.c_str());
    if (content.empty()) return false;

    cJSON* root = cJSON_Parse(content.c_str());
    if (!root) return false;

    parseRequestFromJson(root, outReq);
    cJSON_Delete(root);
    return true;
}

std::vector<SavedRequestInfo> RestProberService::listSavedRequests() {
    std::vector<SavedRequestInfo> list;
    std::string dir = getStorageDirectory();
    std::vector<cbdos::storage::FileEntry> entries = cbdos::storage::listDir(dir.c_str());

    for (const auto& entry : entries) {
        if (entry.isDirectory) continue;
        if (entry.name == "env_vars.json") continue;
        if (entry.name.size() <= 5 ||
            entry.name.substr(entry.name.size() - 5) != ".json") {
            continue;
        }

        std::string content = cbdos::storage::readFile((dir + "/" + entry.name).c_str());
        if (content.empty()) continue;

        cJSON* root = cJSON_Parse(content.c_str());
        if (!root || !cJSON_IsObject(root)) {
            if (root) cJSON_Delete(root);
            continue;
        }

        SavedRequestInfo info;
        info.filename = entry.name;
        info.name = entry.name.substr(0, entry.name.size() - 5);

        cJSON* nameObj = cJSON_GetObjectItemCaseSensitive(root, "name");
        if (cJSON_IsString(nameObj) && nameObj->valuestring && nameObj->valuestring[0] != '\0') {
            info.name = nameObj->valuestring;
        }
        parseRequestFromJson(root, info.request);
        cJSON_Delete(root);

        list.push_back(std::move(info));
    }

    std::sort(list.begin(), list.end(),
              [](const SavedRequestInfo& a, const SavedRequestInfo& b) {
                  return a.name < b.name;
              });
    return list;
}

bool RestProberService::deleteRequest(const std::string& filename) {
    std::string dir = getStorageDirectory();
    std::string path = dir + "/" + filename;
    return cbdos::storage::deleteFile(path.c_str());
}

std::vector<SavedRequestInfo> RestProberService::getBuiltinPresets() const {
    std::vector<SavedRequestInfo> presets;
    std::string gw = getDetectedGatewayIp();

    {
        SavedRequestInfo p;
        p.name = "Mi IP Publica";
        p.request.method = http::HttpMethod::Get;
        p.request.url = "http://api.ipify.org?format=json";
        presets.push_back(p);
    }
    {
        SavedRequestInfo p;
        p.name = "Test HTTP (httpbin)";
        p.request.method = http::HttpMethod::Get;
        p.request.url = "http://httpbin.org/get";
        presets.push_back(p);
    }
    {
        SavedRequestInfo p;
        p.name = "Panel Router Local";
        p.request.method = http::HttpMethod::Get;
        p.request.url = "http://" + gw + "/";
        presets.push_back(p);
    }
    {
        SavedRequestInfo p;
        p.name = "Shelly Status";
        p.request.method = http::HttpMethod::Get;
        p.request.url = "http://{{iot_ip}}/status";
        presets.push_back(p);
    }
    {
        SavedRequestInfo p;
        p.name = "Shelly Relay Toggle";
        p.request.method = http::HttpMethod::Post;
        p.request.url = "http://{{iot_ip}}/relay/0?turn=toggle";
        presets.push_back(p);
    }
    {
        SavedRequestInfo p;
        p.name = "Tasmota Status";
        p.request.method = http::HttpMethod::Get;
        p.request.url = "http://{{iot_ip}}/cm?cmnd=Status";
        presets.push_back(p);
    }
    {
        SavedRequestInfo p;
        p.name = "WLED JSON State";
        p.request.method = http::HttpMethod::Get;
        p.request.url = "http://{{iot_ip}}/json/state";
        presets.push_back(p);
    }
    {
        SavedRequestInfo p;
        p.name = "Roku ECP Info";
        p.request.method = http::HttpMethod::Get;
        p.request.url = "http://{{iot_ip}}:8060/query/device-info";
        presets.push_back(p);
    }

    return presets;
}

} // namespace network
} // namespace cbdos
