/* Ordinary generated valid UTF-8 samples only; no external inputs. */
#include <utf8proc.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "[UTF8PROC-NATIVE] FAIL line=%d\n", __LINE__); return 1; } } while (0)

static const utf8proc_uint8_t *u8(const char *s) { return (const utf8proc_uint8_t *)s; }
static int owns_equal(utf8proc_uint8_t *actual, const char *want)
{
    const int ok = actual && strcmp((const char *)actual, want) == 0;
    utf8proc_free(actual);
    return ok;
}

int main(void)
{
    CHECK(strcmp(utf8proc_version(), "2.12.0") == 0);
    CHECK(strcmp(utf8proc_unicode_version(), "18.0.0") == 0);
    printf("[UTF8PROC-NATIVE] version=%s unicode=%s\n", utf8proc_version(), utf8proc_unicode_version());

    /* Generated canonical Latin and Hangul equivalence, exact UTF-8 bytes. */
    CHECK(owns_equal(utf8proc_NFC(u8("Cafe\u0301")), "Caf\u00e9"));
    CHECK(owns_equal(utf8proc_NFD(u8("\u00c5ngstr\u00f6m")), "A\u030angstro\u0308m"));
    CHECK(owns_equal(utf8proc_NFC(u8("\u1112\u1161\u11ab")), "\ud55c"));
    puts("[UTF8PROC-NATIVE] NFC Latin/Hangul and NFD Latin exact PASS");
    CHECK(owns_equal(utf8proc_NFKC(u8("\uff21\uff22\uff23\uff11\uff12\uff13")), "ABC123"));
    puts("[UTF8PROC-NATIVE] NFKC fullwidth compatibility exact PASS");

    /* Full casefold with ordinary German and Turkish Unicode samples. */
    const char fold_input[] = "Stra\u00dfe \u0130";
    const char fold_expected[] = "strasse i\u0307";
    utf8proc_uint8_t *fold = NULL;
    const utf8proc_ssize_t fold_bytes = utf8proc_map(u8(fold_input), strlen(fold_input), &fold,
        UTF8PROC_STABLE | UTF8PROC_COMPOSE | UTF8PROC_CASEFOLD);
    CHECK(fold_bytes == (utf8proc_ssize_t)strlen(fold_expected));
    CHECK(owns_equal(fold, fold_expected));
    puts("[UTF8PROC-NATIVE] casefold exact PASS; native allocation/free");

    /* Valid combining grapheme, emoji ZWJ cluster, flag pair, ASCII. */
    const char sample[] = "A\u0301\U0001F469\u200d\U0001F4BB\U0001F1EB\U0001F1EEZ";
    static const utf8proc_int32_t expected[] = {0x41,0x0301,0x1f469,0x200d,0x1f4bb,0x1f1eb,0x1f1ee,0x5a};
    static const int boundaries[] = {0,1,0,0,1,0,1};
    size_t pos = 0, count = 0, clusters = 1;
    const size_t len = strlen(sample);
    utf8proc_int32_t previous = 0, state = 0;
    while (pos < len) {
        utf8proc_int32_t cp = 0;
        const utf8proc_ssize_t n = utf8proc_iterate(u8(sample) + pos, len - pos, &cp);
        CHECK(n > 0 && (size_t)n <= len - pos && count < sizeof expected / sizeof expected[0]);
        CHECK(cp == expected[count]);
        if (count) {
            const int boundary = !!utf8proc_grapheme_break_stateful(previous, cp, &state);
            CHECK(boundary == boundaries[count - 1]);
            clusters += boundary;
        }
        previous = cp;
        pos += (size_t)n;
        ++count;
    }
    CHECK(count == 8 && clusters == 4 && pos == len);
    utf8proc_uint8_t encoded[4] = {0};
    CHECK(utf8proc_encode_char(0x1f4bb, encoded) == 4 && memcmp(encoded, u8("\U0001F4BB"), 4) == 0);
    puts("[UTF8PROC-NATIVE] 8 codepoints decoded, encoding exact, 4 stateful graphemes PASS");

    /* Width is a Unicode codepoint metric, not terminal cluster shaping. */
    CHECK(utf8proc_charwidth('A') == 1);
    CHECK(utf8proc_charwidth(0x0301) == 0);
    CHECK(utf8proc_charwidth(0x754c) == 2);
    CHECK(utf8proc_charwidth(0x1f4bb) == 2);
    puts("[UTF8PROC-NATIVE] codepoint widths 1/0/2/2 exact PASS");
    puts("[UTF8PROC-NATIVE] ordinary generated Unicode witness PASS");
    return 0;
}
