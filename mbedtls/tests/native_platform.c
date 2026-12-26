/* Native positive-path qualification, not an entropy or TLS security audit. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <psa/crypto.h>
#include <mbedtls/platform_util.h>
#include <mbedtls/ssl.h>
#include <mbedtls/version.h>
#include <mbedtls/x509_crt.h>

#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "[MBEDTLS-NATIVE] FAIL line=%d\n", __LINE__); goto out; } } while (0)

int main(void)
{
    static const unsigned char expected_sha256[32] = {
        0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,
        0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad
    };
    unsigned char hash[32] = {0}, r1[32] = {0}, r2[32] = {0};
    size_t hash_len = 0;
    struct timespec ts;
    struct tm utc;
    uint32_t flags = UINT32_MAX;
    mbedtls_x509_crt ca, leaf;
    mbedtls_ssl_config conf;
    mbedtls_ssl_context ssl;
    int rc = 1;
    mbedtls_x509_crt_init(&ca);
    mbedtls_x509_crt_init(&leaf);
    mbedtls_ssl_config_init(&conf);
    mbedtls_ssl_init(&ssl);
    CHECK(mbedtls_version_get_number() == 0x04010200);
    puts("[MBEDTLS-NATIVE] upstream version 4.1.2");
    CHECK(psa_crypto_init() == PSA_SUCCESS);
    CHECK(psa_hash_compute(PSA_ALG_SHA_256, (const unsigned char *)"abc", 3, hash, sizeof(hash), &hash_len) == PSA_SUCCESS);
    CHECK(hash_len == sizeof(hash) && memcmp(hash, expected_sha256, sizeof(hash)) == 0);
    puts("[MBEDTLS-NATIVE] PSA SHA256 known-answer PASS");
    CHECK(psa_generate_random(r1, sizeof(r1)) == PSA_SUCCESS);
    CHECK(psa_generate_random(r2, sizeof(r2)) == PSA_SUCCESS);
    CHECK(memcmp(r1, r2, sizeof(r1)) != 0);
    puts("[MBEDTLS-NATIVE] PSA RNG initialized and two deliveries succeeded");
    CHECK(clock_gettime(CLOCK_REALTIME, &ts) == 0);
    CHECK(gmtime_r(&ts.tv_sec, &utc) != NULL);
    printf("[MBEDTLS-NATIVE] realtime=%lld UTC=%04d-%02d-%02d\n", (long long)ts.tv_sec, utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday);
    CHECK(mbedtls_x509_crt_parse_file(&ca, "/data/mbed-local-ca.pem") == 0);
    CHECK(mbedtls_x509_crt_parse_file(&leaf, "/data/mbed-local-leaf.pem") == 0);
    const int verified = mbedtls_x509_crt_verify(&leaf, &ca, NULL, "localhost", &flags, NULL, NULL);
    printf("[MBEDTLS-NATIVE] X509 verification result=%d flags=0x%08lx\n", verified, (unsigned long)flags);
    CHECK(verified == 0 && flags == 0);
    CHECK(mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) == 0);
    mbedtls_ssl_conf_authmode(&conf, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&conf, &ca, NULL);
    CHECK(mbedtls_ssl_setup(&ssl, &conf) == 0);
    CHECK(mbedtls_ssl_set_hostname(&ssl, "localhost") == 0);
    puts("[MBEDTLS-NATIVE] verified local X509 chain, hostname, dates; verification-required TLS context PASS");
    rc = 0;
out:
    mbedtls_platform_zeroize(r1, sizeof(r1));
    mbedtls_platform_zeroize(r2, sizeof(r2));
    mbedtls_ssl_free(&ssl);
    mbedtls_ssl_config_free(&conf);
    mbedtls_x509_crt_free(&leaf);
    mbedtls_x509_crt_free(&ca);
    return rc;
}
