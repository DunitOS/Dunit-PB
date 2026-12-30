/* A bounded known-answer test using the public GNU libtasn1 API. */
#include <libtasn1.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int fail(const char *what) {
    printf("TASN1_FAIL %s\n", what);
    return 1;
}

int main(void) {
    static const unsigned char value[] = {0x64, 0x00, 0xff};
    static const unsigned char expected[] = {0x04, 0x03, 0x64, 0x00, 0xff};
    unsigned char tl[ASN1_MAX_TL_SIZE], der[sizeof expected];
    const unsigned char *decoded = NULL;
    unsigned int tl_len = sizeof tl, n = 0;
    const char *version = asn1_check_version(NULL);
    if (!version || strcmp(version, "4.21.0") != 0 ||
        strcmp(version, ASN1_VERSION) != 0)
        return fail("library/header version");
    if (asn1_encode_simple_der(ASN1_ETYPE_OCTET_STRING, value, sizeof value,
                               tl, &tl_len) != ASN1_SUCCESS ||
        tl_len != sizeof der - sizeof value)
        return fail("encode TL");
    memcpy(der, tl, tl_len);
    memcpy(der + tl_len, value, sizeof value);
    if (memcmp(der, expected, sizeof der))
        return fail("known DER");
    if (asn1_decode_simple_der(ASN1_ETYPE_OCTET_STRING, der, sizeof der,
                               &decoded, &n) != ASN1_SUCCESS ||
        n != sizeof value || memcmp(decoded, value, n))
        return fail("decode value");
    if (asn1_decode_simple_der(ASN1_ETYPE_OCTET_STRING, der, sizeof der - 1,
                               &decoded, &n) != ASN1_DER_ERROR)
        return fail("truncated DER not rejected");
    /* A single write keeps the marker intact on per-write serial consoles. */
    char line[96];
    int len = snprintf(line, sizeof line,
                       "TASN1_PASS version=%s der=04036400ff truncated=rejected\n", version);
    if (len < 0 || (size_t)len >= sizeof line ||
        write(STDOUT_FILENO, line, (size_t)len) != (ssize_t)len)
        return fail("serial marker");
    return 0;
}
