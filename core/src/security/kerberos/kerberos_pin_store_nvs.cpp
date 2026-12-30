#include "ctap2.h"
#include <string.h>

#ifdef ARDUINO
#include <Preferences.h>
static const char *NS = "kerbpin";

static int ps_load(pin_store *, uint8_t h[16], uint8_t *r) {
    Preferences p; p.begin(NS, true);
    bool set   = p.getBool("set", false);
    size_t got = p.getBytes("h", h, 16);
    uint8_t rr = p.getUChar("r", 8);
    p.end();
    if (!set || got != 16) return 0;
    *r = rr;
    return 1;
}
static int ps_save(pin_store *, const uint8_t h[16], uint8_t r) {
    Preferences p; p.begin(NS, false);
    p.putBytes("h", h, 16); p.putUChar("r", r); p.putBool("set", true);
    p.end();
    return 0;
}
static int ps_save_retries(pin_store *, uint8_t r) {
    Preferences p; p.begin(NS, false); p.putUChar("r", r); p.end();
    return 0;
}
static void ps_wipe(pin_store *) {
    Preferences p; p.begin(NS, false); p.clear(); p.end();
}

static pin_store S = { ps_load, ps_save, ps_save_retries, ps_wipe };
pin_store *pin_store_nvs(void) { return &S; }
#else
#include <nvs_flash.h>
#include <nvs.h>

static const char *NS = "kerbpin";

static int ps_load(pin_store *, uint8_t h[16], uint8_t *r) {
    nvs_handle_t nh;
    if (nvs_open(NS, NVS_READONLY, &nh) != ESP_OK) return 0;
    uint8_t set = 0;
    uint8_t rr = 8;
    size_t len = 16;
    esp_err_t eSet = nvs_get_u8(nh, "set", &set);
    esp_err_t eH = nvs_get_blob(nh, "h", h, &len);
    nvs_get_u8(nh, "r", &rr);
    nvs_close(nh);
    if (eSet != ESP_OK || !set || eH != ESP_OK || len != 16) return 0;
    *r = rr;
    return 1;
}
static int ps_save(pin_store *, const uint8_t h[16], uint8_t r) {
    nvs_handle_t nh;
    if (nvs_open(NS, NVS_READWRITE, &nh) != ESP_OK) return -1;
    esp_err_t err = nvs_set_blob(nh, "h", h, 16);
    if (err == ESP_OK) err = nvs_set_u8(nh, "r", r);
    if (err == ESP_OK) err = nvs_set_u8(nh, "set", 1);
    if (err == ESP_OK) err = nvs_commit(nh);
    nvs_close(nh);
    return err == ESP_OK ? 0 : -1;
}
static int ps_save_retries(pin_store *, uint8_t r) {
    nvs_handle_t nh;
    if (nvs_open(NS, NVS_READWRITE, &nh) != ESP_OK) return -1;
    esp_err_t err = nvs_set_u8(nh, "r", r);
    if (err == ESP_OK) err = nvs_commit(nh);
    nvs_close(nh);
    return err == ESP_OK ? 0 : -1;
}
static void ps_wipe(pin_store *) {
    nvs_handle_t nh;
    if (nvs_open(NS, NVS_READWRITE, &nh) != ESP_OK) return;
    nvs_erase_all(nh);
    nvs_commit(nh);
    nvs_close(nh);
}

static pin_store S = { ps_load, ps_save, ps_save_retries, ps_wipe };
pin_store *pin_store_nvs(void) { return &S; }
#endif
