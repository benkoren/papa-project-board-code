#ifdef NDEBUG
#undef NDEBUG
#endif

#include "core/config.h"
#include "core/util.h"
#include "nvs.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

// Use a dedicated registry so tests control every configuration variable.
const config_var_t configurator_definitions[] = {{0}};

static void expect_duration(uint64_t ms, const char *expected) {
    char buf[32];
    assert(ms_to_duration(ms, buf, sizeof(buf)) == buf);
    if (strcmp(buf, expected) != 0) {
        fprintf(stderr, "Duration mismatch: got '%s', expected '%s'\n", buf, expected);
    }
    assert(strcmp(buf, expected) == 0);
}

static void test_ms_to_duration(void) {
    char buf[32];

    expect_duration(0, "0s");
    expect_duration(5000, "0m5s");
    expect_duration(60000, "1m");
    expect_duration(65000, "1m5s");
    expect_duration(3661000, "1h1m");
    expect_duration(86400000ULL * 2, "2d0h");
    expect_duration(86400000ULL * 2 + 3600000ULL * 3, "2d3h");

    // Exact fit, including the terminating NUL.
    char exact[3];
    assert(ms_to_duration(0, exact, sizeof(exact)) == exact);
    assert(strcmp(exact, "0s") == 0);

    char guarded[5] = {'x', 'x', 'x', 'x', 'G'};
    assert(ms_to_duration(5000, guarded, sizeof(guarded)) == guarded);
    assert(strcmp(guarded, "0m5s") == 0);

    char tight[5] = {'x', 'x', 'x', 'x', 'G'};
    assert(ms_to_duration(5000, tight, 4) == NULL);
    assert(tight[4] == 'G');

    char too_small[2];
    assert(ms_to_duration(5000, too_small, sizeof(too_small)) == NULL);
    assert(ms_to_duration(5000, NULL, sizeof(buf)) == NULL);
    assert(ms_to_duration(5000, buf, 0) == NULL);

    printf("PASS: test_ms_to_duration\n");
}

static void test_config_nvs_and_wear(void) {
    fake_nvs_reset();
    config_init();

    static const config_var_t int_var = {
        .name = "test_int",
        .type = CONFIG_TYPE_INT32,
        .storage = CONFIG_STORAGE_PERSISTENT,
        .default_int = 42,
        .min_value = 0,
        .max_value = 100,
    };
    config_register(&int_var);
    assert(config_get_metadata("test_int") == &int_var);

    // Reading a persistent default must not write to NVS.
    assert(config_get_int("test_int") == 42);
    assert(fake_nvs_get_write_count() == 0);

    // Setting a new value writes once and commits once.
    assert(config_set_int("test_int", 99));
    assert(fake_nvs_get_write_count() == 1);
    assert(fake_nvs_get_commit_count() == 1);
    assert(config_get_int("test_int") == 99);

    // Setting the same value skips the NVS write.
    assert(config_set_int("test_int", 99));
    assert(fake_nvs_get_write_count() == 1);
    assert(fake_nvs_get_commit_count() == 1);

    // Values outside the configured range are clamped.
    assert(config_set_int("test_int", 150));
    assert(config_get_int("test_int") == 100);

    config_reset("test_int");
    assert(config_get_int("test_int") == 42);

    static const config_var_t str_var = {
        .name = "test_str",
        .type = CONFIG_TYPE_STRING,
        .storage = CONFIG_STORAGE_PERSISTENT,
        .max_length = 8,
        .default_str = "hi",
    };
    int writes_before = fake_nvs_get_write_count();
    config_register(&str_var);
    char sbuf[16];
    assert(config_get_str("test_str", sbuf, sizeof(sbuf)));
    assert(strcmp(sbuf, "hi") == 0);
    assert(fake_nvs_get_write_count() == writes_before);

    // Persistent strings are truncated to fit max_length, including the NUL.
    assert(config_set_str("test_str", "0123456789"));
    assert(config_get_str("test_str", sbuf, sizeof(sbuf)));
    assert(strcmp(sbuf, "0123456") == 0);

    assert(config_set_str("test_str", "ok12345"));
    assert(config_get_str("test_str", sbuf, sizeof(sbuf)));
    assert(strcmp(sbuf, "ok12345") == 0);

    writes_before = fake_nvs_get_write_count();
    int commits_before = fake_nvs_get_commit_count();
    assert(config_set_str("test_str", "ok12345"));
    assert(fake_nvs_get_write_count() == writes_before);
    assert(fake_nvs_get_commit_count() == commits_before);

    assert(!config_set_str("test_str", NULL));
    assert(!config_set_int("missing", 1));

    printf("PASS: test_config_nvs_and_wear\n");
}

int main(void) {
    test_ms_to_duration();
    test_config_nvs_and_wear();
    printf("All host unit tests passed.\n");
    return 0;
}
