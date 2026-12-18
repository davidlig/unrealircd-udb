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

static const UdbTestCase cases[] = {
    UDB_CASE(admission_nickname_reads_stay_closed),
    UDB_CASE(native_password_type_filters_daemon_detection),
};
int main(int argc, char **argv)
{
    return udb_test_main(argc, argv, "native_nick", cases, sizeof(cases) / sizeof(cases[0]));
}
