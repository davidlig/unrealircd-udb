/* Internal publication context must not open ordinary nickname admission. */
#include "../../src/udb.c"
#include "runner.h"

static void admission_nickname_reads_stay_closed(void **state)
{
    (void)state;
    UdbStorageProfile *profile = (UdbStorageProfile *)1;
    Client client = {0};
    udb_ready = 0;
    udb_nick_publication_client = &client;
    /* The admission path must not inspect even an active publication read. */
    udb_nick_publication_read = (UdbStorageRead *)1;
    assert_int_equal(udb_native_nick_load("bob", &profile), UDB_STORAGE_ERROR);
    assert_null(profile);
    udb_nick_publication_client = NULL;
    udb_nick_publication_read = NULL;
}

extern int udb_test_autodetect_type;
extern int udb_test_autodetect_calls;
extern int udb_test_auth_result;
extern int udb_test_auth_calls;
extern int udb_test_fake_lag_calls;
extern long udb_test_fake_lag_msec;

static void native_password_type_filters_daemon_detection(void **state)
{
    (void)state;
    const char *crypt = "crypt:x";
    const char *argon2 = "argon2id:x";
    const char *unprefixed = "unprefixed";
    const char *hash = NULL;
    const struct {
        int detected;
        int expected;
        const char *stored;
        size_t offset;
    } passwords[] = {
        {AUTHTYPE_INVALID, AUTHTYPE_INVALID, crypt, 6},
        {AUTHTYPE_PLAINTEXT, AUTHTYPE_INVALID, crypt, 6},
        {AUTHTYPE_TLS_CLIENTCERT, AUTHTYPE_INVALID, crypt, 6},
        {AUTHTYPE_TLS_CLIENTCERTFP, AUTHTYPE_INVALID, crypt, 6},
        {AUTHTYPE_SPKIFP, AUTHTYPE_INVALID, crypt, 6},
        {AUTHTYPE_UNIXCRYPT, AUTHTYPE_INVALID, crypt, 6},
        {AUTHTYPE_ARGON2, AUTHTYPE_INVALID, crypt, 6},
        {7, AUTHTYPE_INVALID, crypt, 6},
        {AUTHTYPE_BCRYPT, AUTHTYPE_BCRYPT, crypt, 6},
        {AUTHTYPE_BCRYPT, AUTHTYPE_INVALID, argon2, 9},
        {AUTHTYPE_UNIXCRYPT, AUTHTYPE_INVALID, argon2, 9},
        {AUTHTYPE_PLAINTEXT, AUTHTYPE_INVALID, argon2, 9},
        {7, AUTHTYPE_INVALID, argon2, 9},
        {AUTHTYPE_ARGON2, AUTHTYPE_ARGON2, argon2, 9},
    };

    udb_test_autodetect_calls = 0;
    for (size_t i = 0; i < sizeof(passwords) / sizeof(passwords[0]); i++)
    {
        const char *payload = passwords[i].stored + passwords[i].offset;
        udb_test_autodetect_type = passwords[i].detected;
        expect_uint_value(Auth_AutoDetectHashType, hash, (uintptr_t)payload);
        assert_int_equal(udb_password_type(passwords[i].stored, &hash), passwords[i].expected);
        assert_ptr_equal(hash, payload);
        assert_int_equal(udb_test_autodetect_calls, i + 1);
    }

    int calls = udb_test_autodetect_calls;
    assert_int_equal(udb_password_type(unprefixed, &hash), AUTHTYPE_INVALID);
    assert_ptr_equal(hash, unprefixed);
    assert_int_equal(udb_test_autodetect_calls, calls);

    assert_true(udb_password_hash_valid(crypt));
    assert_true(udb_password_hash_valid("argon2id:$argon2id$v=19$x"));
    assert_false(udb_password_hash_valid("argon2id:x"));
    assert_false(udb_password_hash_valid("argon2id:$2y$04$abc"));
    assert_false(udb_password_hash_valid("argon2id:$argon2i$v=19$x"));
    assert_false(udb_password_hash_valid("crypt:"));
    assert_false(udb_password_hash_valid("argon2id:"));
    assert_false(udb_password_hash_valid(""));
    assert_false(udb_password_hash_valid(unprefixed));
    assert_int_equal(udb_test_autodetect_calls, calls);
}

static void native_password_checks_add_fake_lag(void **state)
{
    (void)state;
    static const char stored[] = "crypt:$2y$04$/6WBzDUJhGF5RJFyDEsqdum6DaAPV0xpyG48yeE9jgWDnmQzKur8S";
    static UdbStorageProfile profile = {
        .key = {.block = 'N'}, .entity = "bob", .count = UDB_STORAGE_PROFILE_FIELDS,
    };
    UdbStorageField *field = &profile.fields[1];
    LocalClient local = {0};
    Client client = {.local = &local, .ip = "127.0.0.1"};
    UdbConfig config = {.flood_attempts = 3, .flood_period = 60};
    udb_cfg = &config;
    timeofday = 1;
    udb_test_autodetect_type = AUTHTYPE_BCRYPT;

    field->present = 1;
    field->kind = UDB_STORAGE_VALUE_STRING;
    field->length = sizeof(stored) - 1;
    memcpy(field->string, stored, sizeof(stored));
    assert_ptr_equal(udb_nick_field(&profile, NKEY_PASS), field);

    expect_uint_value(Auth_AutoDetectHashType, hash, (uintptr_t)(field->string + 6));
    assert_false(udb_check_password("wrongpass", &profile, &client));
    assert_int_equal(udb_test_fake_lag_calls, 1);
    assert_int_equal(udb_test_fake_lag_msec, 3000);
    assert_int_equal(udb_test_auth_calls, 1);

    udb_test_auth_result = 1;
    expect_uint_value(Auth_AutoDetectHashType, hash, (uintptr_t)(field->string + 6));
    assert_true(udb_check_password("password", &profile, &client));
    assert_int_equal(udb_test_fake_lag_calls, 2);
    assert_int_equal(udb_test_fake_lag_msec, 3000);
    assert_null(udb_password_failure_find(&profile, &client, 0, NULL));

    assert_false(udb_check_password(NULL, &profile, &client));
    assert_int_equal(udb_test_fake_lag_calls, 2);
    assert_false(udb_check_password("wrongpass", NULL, &client));
    assert_int_equal(udb_test_fake_lag_calls, 2);

    udb_test_autodetect_type = AUTHTYPE_INVALID;
    expect_uint_value(Auth_AutoDetectHashType, hash, (uintptr_t)(field->string + 6));
    assert_false(udb_check_password("wrongpass", &profile, &client));
    assert_int_equal(udb_test_fake_lag_calls, 3);
    assert_int_equal(udb_test_fake_lag_msec, 3000);

    field->present = 0;
    assert_false(udb_check_password("wrongpass", &profile, &client));
    assert_int_equal(udb_test_fake_lag_calls, 4);
    assert_int_equal(udb_test_fake_lag_msec, 3000);
    assert_false(udb_check_password("wrongpass", &profile, NULL));
    assert_int_equal(udb_test_fake_lag_calls, 4);

    field->present = 1;
    field->length = 0;
    field->string[0] = '\0';
    assert_false(udb_check_password("wrongpass", &profile, &client));
    assert_int_equal(udb_test_fake_lag_calls, 5);
    assert_int_equal(udb_test_fake_lag_msec, 3000);

    field->length = sizeof(stored) - 1;
    memcpy(field->string, stored, sizeof(stored));
    udb_test_autodetect_type = AUTHTYPE_BCRYPT;
    assert_true(udb_password_flooded(&profile, &client));
    for (int i = 0; i < 2; i++)
    {
        assert_false(udb_check_password("password", &profile, &client));
        assert_int_equal(udb_test_fake_lag_calls, 6 + i);
        assert_int_equal(udb_test_fake_lag_msec, 3000);
    }
    assert_int_equal(udb_test_auth_calls, 2);
    assert_int_equal(udb_password_failure_find(&profile, &client, 0, NULL)->attempts, config.flood_attempts);
    memset(udb_password_failures, 0, sizeof(udb_password_failures));
    udb_cfg = NULL;
}

static const UdbTestCase cases[] = {
    UDB_CASE(admission_nickname_reads_stay_closed),
    UDB_CASE(native_password_type_filters_daemon_detection),
    UDB_CASE(native_password_checks_add_fake_lag),
};
int main(int argc, char **argv)
{
    return udb_test_main(argc, argv, "native_nick", cases, sizeof(cases) / sizeof(cases[0]));
}
