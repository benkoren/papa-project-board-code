#include "core/config.h"
#include "core/util.h"
#include "nvs.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_ms_to_duration(void) {
    char buf[32];

    assert(ms_to_duration(0, buf, sizeof(buf)) == ESP_OK);
    assert(strcmp(buf, "0s") == 0);

    assert(ms_to_duration(5000, buf, sizeof(buf)) == ESP_OK);
    assert(strcmp(buf, "5s") == 0);

    assert(ms_to_duration(65000, buf, sizeof(buf)) == ESP_OK);
    assert(strcmp(buf, "1m 5s") == 0);

    assert(ms_to_duration(3661000, buf, sizeof(buf)) == ESP_OK);
    assert(strcmp(buf, "1h 1m 1s") == 0);

    assert(ms_to_duration(86400000ULL * 2 + 3600000ULL * 3, buf, sizeof(buf)) == ESP_OK);
    assert(strcmp(buf, "2d 3h") == 0);

    assert(ms_to_duration(86400000ULL * 7, buf, sizeof(buf)) == ESP_OK);
    assert(strcmp(buf, "1w") == 0);

    // Exact boundary test (previously could overrun by 1 byte on suffix)
    char tight[4];
    assert(ms_to_duration(5000, tight, sizeof(tight)) == ESP_OK);
    assert(strcmp(tight, "5s") == 0);

    char too_small[2];
    assert(ms_to_duration(5000, too_small, sizeof(too_small)) == ESP_ERR_INVALID_SIZE);

    assert(ms_to_duration(5000, NULL, sizeof(buf)) == ESP_ERR_INVALID_ARG);
    assert(ms_to_duration(5000, buf, 0) == ESP_ERR_INVALID_ARG);

    printf("PASS: test_ms_to_duration\n");
}

static void test_config_nvs_and_wear(void) {
    fake_nvs_reset();

    config_var_t int_var = {
        .name = "test_int",
        .type = CONFIG_TYPE_INT,
        .storage = CONFIG_STORAGE_PERSISTENT,
        .default_value.int_val = 42,
    };
    assert(config_register(&int_var) == ESP_OK);

    // Registering a persistent default must NOT write to NVS
    assert(fake_nvs_get_write_count() == 0);

    int32_t out_int = 0;
    assert(config_get_int("test_int", &out_int) == ESP_OK);
    assert(out_int == 42);

    // Setting the same value must skip NVS write
    assert(config_set_int("test_int", 42) == ESP_OK);
    assert(fake_nvs_get_write_count() == 0);

    // Setting a new value writes once and commits once
    assert(config_set_int("test_int", 99) == ESP_OK);
    assert(fake_nvs_get_write_count() == 1);
    assert(fake_nvs_get_commit_count() == 1);
    assert(config_get_int("test_int", &out_int) == ESP_OK);
    assert(out_int == 99);

    // Setting 99 again skips NVS write
    assert(config_set_int("test_int", 99) == ESP_OK);
    assert(fake_nvs_get_write_count() == 1);

    // Persistent string enforces max_length
    config_var_t str_var = {
        .name = "test_str",
        .type = CONFIG_TYPE_STRING,
        .storage = CONFIG_STORAGE_PERSISTENT,
        .max_length = 8,
        .default_value.string_val = "hi",
    };
    assert(config_register(&str_var) == ESP_OK);
    assert(config_set_string("test_str", "0123456789") == ESP_ERR_INVALID_SIZE);
    assert(config_set_string("test_str", "ok12345") == ESP_OK);

    char sbuf[16];
    assert(config_get_string("test_str", sbuf, sizeof(sbuf)) == ESP_OK);
    assert(strcmp(sbuf, "ok12345") == 0);

    // Setting same string skips NVS write
    int writes_before = fake_nvs_get_write_count();
    assert(config_set_string("test_str", "ok12345") == ESP_OK);
    assert(fake_nvs_get_write_count() == writes_before);

    printf("PASS: test_config_nvs_and_wear\n");
}

int main(void) {
    test_ms_to_duration();
    test_config_nvs_and_wear();
    printf("All host unit tests passed.\n");
    return 0;
}
