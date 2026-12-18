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

static void crypt_bcrypt_hashes_use_bundled_bcrypt(void **state)
{
    (void)state;
    const struct {
        const char *stored;
        int type;
        size_t offset;
    } passwords[] = {
        {"crypt:$2a$04$/6WBzDUJhGF5RJFyDEsqdum6DaAPV0xpyG48yeE9jgWDnmQzKur8S", AUTHTYPE_BCRYPT, 6},
        {"crypt:$2b$04$/6WBzDUJhGF5RJFyDEsqdum6DaAPV0xpyG48yeE9jgWDnmQzKur8S", AUTHTYPE_BCRYPT, 6},
        {"crypt:$2y$04$/6WBzDUJhGF5RJFyDEsqdum6DaAPV0xpyG48yeE9jgWDnmQzKur8S", AUTHTYPE_BCRYPT, 6},
        {"crypt:$6$salt$abc", AUTHTYPE_UNIXCRYPT, 6},
        {"crypt:abJnggxhB/yWI", AUTHTYPE_UNIXCRYPT, 6},
        {"argon2id:$argon2id$v=19$x", AUTHTYPE_ARGON2, 9},
        {"sha256:5e884898da28047151d0e56f8dc6292773603d0d6aabbdd62a11ef721d1542d8", UDB_AUTHTYPE_SHA256, 7},
        {"unprefixed", AUTHTYPE_INVALID, 0},
    };

    for (size_t i = 0; i < sizeof(passwords) / sizeof(passwords[0]); i++)
    {
        const char *hash = NULL;
        assert_int_equal(udb_password_type(passwords[i].stored, &hash), passwords[i].type);
        assert_ptr_equal(hash, passwords[i].stored + passwords[i].offset);
    }
}

static const UdbTestCase cases[] = {
    UDB_CASE(admission_nickname_reads_stay_closed),
    UDB_CASE(crypt_bcrypt_hashes_use_bundled_bcrypt),
};
int main(int argc, char **argv)
{
    return udb_test_main(argc, argv, "native_nick", cases, sizeof(cases) / sizeof(cases[0]));
}
