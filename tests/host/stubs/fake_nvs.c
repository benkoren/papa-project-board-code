#include "nvs.h"
#include <string.h>

#define MAX_ENTRIES 32
#define MAX_KEY_LEN 16
#define MAX_VAL_LEN 128

typedef struct {
    int used;
    char key[MAX_KEY_LEN];
    uint8_t data[MAX_VAL_LEN];
    size_t len;
} nvs_entry_t;

static nvs_entry_t g_entries[MAX_ENTRIES];
static int g_write_count = 0;
static int g_commit_count = 0;

void fake_nvs_reset(void) {
    memset(g_entries, 0, sizeof(g_entries));
    g_write_count = 0;
    g_commit_count = 0;
}

int fake_nvs_get_write_count(void) { return g_write_count; }
int fake_nvs_get_commit_count(void) { return g_commit_count; }

static nvs_entry_t *find_entry(const char *key) {
    for (int i = 0; i < MAX_ENTRIES; i++) {
        if (g_entries[i].used && strcmp(g_entries[i].key, key) == 0) {
            return &g_entries[i];
        }
    }
    return NULL;
}

static nvs_entry_t *find_or_create(const char *key) {
    nvs_entry_t *e = find_entry(key);
    if (e) return e;
    for (int i = 0; i < MAX_ENTRIES; i++) {
        if (!g_entries[i].used) {
            g_entries[i].used = 1;
            strncpy(g_entries[i].key, key, MAX_KEY_LEN - 1);
            g_entries[i].key[MAX_KEY_LEN - 1] = '\0';
            return &g_entries[i];
        }
    }
    return NULL;
}

esp_err_t nvs_open(const char *ns, nvs_open_mode_t mode, nvs_handle_t *out_handle) {
    (void)ns;
    (void)mode;
    *out_handle = 1;
    return ESP_OK;
}

void nvs_close(nvs_handle_t handle) { (void)handle; }

esp_err_t nvs_commit(nvs_handle_t handle) {
    (void)handle;
    g_commit_count++;
    return ESP_OK;
}

esp_err_t nvs_set_i32(nvs_handle_t handle, const char *key, int32_t value) {
    (void)handle;
    nvs_entry_t *e = find_or_create(key);
    if (!e) return ESP_ERR_NO_MEM;
    memcpy(e->data, &value, sizeof(value));
    e->len = sizeof(value);
    g_write_count++;
    return ESP_OK;
}

esp_err_t nvs_get_i32(nvs_handle_t handle, const char *key, int32_t *out_value) {
    (void)handle;
    nvs_entry_t *e = find_entry(key);
    if (!e || e->len != sizeof(int32_t)) return ESP_ERR_NVS_NOT_FOUND;
    memcpy(out_value, e->data, sizeof(int32_t));
    return ESP_OK;
}

esp_err_t nvs_set_u8(nvs_handle_t handle, const char *key, uint8_t value) {
    (void)handle;
    nvs_entry_t *e = find_or_create(key);
    if (!e) return ESP_ERR_NO_MEM;
    e->data[0] = value;
    e->len = 1;
    g_write_count++;
    return ESP_OK;
}

esp_err_t nvs_get_u8(nvs_handle_t handle, const char *key, uint8_t *out_value) {
    (void)handle;
    nvs_entry_t *e = find_entry(key);
    if (!e || e->len != 1) return ESP_ERR_NVS_NOT_FOUND;
    *out_value = e->data[0];
    return ESP_OK;
}

esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *value, size_t length) {
    (void)handle;
    if (length > MAX_VAL_LEN) return ESP_ERR_INVALID_SIZE;
    nvs_entry_t *e = find_or_create(key);
    if (!e) return ESP_ERR_NO_MEM;
    memcpy(e->data, value, length);
    e->len = length;
    g_write_count++;
    return ESP_OK;
}

esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *out_value, size_t *length) {
    (void)handle;
    nvs_entry_t *e = find_entry(key);
    if (!e) return ESP_ERR_NVS_NOT_FOUND;
    if (*length < e->len) return ESP_ERR_INVALID_SIZE;
    memcpy(out_value, e->data, e->len);
    *length = e->len;
    return ESP_OK;
}

esp_err_t nvs_set_str(nvs_handle_t handle, const char *key, const char *value) {
    (void)handle;
    size_t len = strlen(value) + 1;
    if (len > MAX_VAL_LEN) return ESP_ERR_INVALID_SIZE;
    nvs_entry_t *e = find_or_create(key);
    if (!e) return ESP_ERR_NO_MEM;
    memcpy(e->data, value, len);
    e->len = len;
    g_write_count++;
    return ESP_OK;
}

esp_err_t nvs_get_str(nvs_handle_t handle, const char *key, char *out_value, size_t *length) {
    (void)handle;
    nvs_entry_t *e = find_entry(key);
    if (!e) return ESP_ERR_NVS_NOT_FOUND;
    if (!out_value) {
        *length = e->len;
        return ESP_OK;
    }
    if (*length < e->len) return ESP_ERR_INVALID_SIZE;
    memcpy(out_value, e->data, e->len);
    *length = e->len;
    return ESP_OK;
}
