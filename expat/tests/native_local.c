/* Experimental trusted-local-input witness. No external/untrusted input. */
#define _GNU_SOURCE
#include <expat.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

struct observed {
    unsigned depth, starts, ends, entries, attributes, active;
    int failed;
    char text[2][64];
    size_t lengths[2];
};

static const char *lookup(const XML_Char **attrs, const char *key, unsigned *count)
{
    const char *value = NULL;
    for (unsigned i = 0; attrs[i]; i += 2) {
        if (strcmp(attrs[i], key) == 0) value = attrs[i + 1];
        if (count) ++*count;
    }
    return value;
}

static int is(const char *actual, const char *expected)
{
    return actual && strcmp(actual, expected) == 0;
}

static void start(void *opaque, const XML_Char *name, const XML_Char **attrs)
{
    struct observed *s = opaque;
    unsigned nattrs = 0;
    if (s->depth == 0) {
        if (!is(name, "catalog") || !is(lookup(attrs, "name", &nattrs), "Dunit") || nattrs != 1)
            s->failed = 1;
    } else if (s->depth == 1 && s->entries < 2) {
        const char *want_id = s->entries == 0 ? "1" : "2";
        if (!is(name, "entry") || !is(lookup(attrs, "id", &nattrs), want_id) || nattrs != 2 ||
            !is(lookup(attrs, "kind", NULL), "sample")) s->failed = 1;
        s->active = ++s->entries;
    } else s->failed = 1;
    s->attributes += nattrs;
    ++s->depth;
    ++s->starts;
}

static void end(void *opaque, const XML_Char *name)
{
    struct observed *s = opaque;
    if (s->depth == 2 && is(name, "entry")) s->active = 0;
    else if (s->depth != 1 || !is(name, "catalog")) s->failed = 1;
    if (!s->depth) { s->failed = 1; return; }
    --s->depth;
    ++s->ends;
}

static void characters(void *opaque, const XML_Char *bytes, int len)
{
    struct observed *s = opaque;
    if (len < 0) { s->failed = 1; return; }
    if (!s->active) {
        for (int i = 0; i < len; ++i)
            if (bytes[i] != ' ' && bytes[i] != '\n' && bytes[i] != '\r' && bytes[i] != '\t') s->failed = 1;
        return;
    }
    const unsigned i = s->active - 1;
    if (i >= 2 || (size_t)len >= sizeof s->text[i] - s->lengths[i]) { s->failed = 1; return; }
    memcpy(s->text[i] + s->lengths[i], bytes, (size_t)len);
    s->lengths[i] += (size_t)len;
    s->text[i][s->lengths[i]] = 0;
}

static void erase(uint8_t *bytes, size_t count)
{
    volatile uint8_t *p = bytes;
    while (count--) *p++ = 0;
}

static int parse(const char *local, size_t length, size_t chunk)
{
    uint8_t seed[16] = {0};
    // Never invoke Expat with a fabricated salt or if native entropy fails.
    if (getentropy(seed, sizeof seed) != 0) { erase(seed, sizeof seed); return 0; }
    XML_Parser parser = XML_ParserCreate(NULL);
    const int salted = parser && XML_SetHashSalt16Bytes(parser, seed) == XML_TRUE;
    erase(seed, sizeof seed);
    if (!salted) { if (parser) XML_ParserFree(parser); return 0; }
    struct observed got = {0};
    XML_SetUserData(parser, &got);
    XML_SetElementHandler(parser, start, end);
    XML_SetCharacterDataHandler(parser, characters);
    size_t offset = 0, calls = 0;
    while (offset < length) {
        size_t count = length - offset;
        if (count > chunk) count = chunk;
        const int last = offset + count == length;
        if (XML_Parse(parser, local + offset, (int)count, last) != XML_STATUS_OK) {
            XML_ParserFree(parser);
            return 0;
        }
        offset += count; ++calls;
    }
    XML_ParserFree(parser);
    if (got.failed || got.depth || got.active || got.starts != 3 || got.ends != 3 ||
        got.entries != 2 || got.attributes != 5 || strcmp(got.text[0], "café & 日本語") ||
        strcmp(got.text[1], "hello")) return 0;
    printf("[EXPAT-NATIVE] chunk=%zu calls=%zu tags=3 entries=2 attrs=5 UTF-8 PASS\n", chunk, calls);
    return 1;
}

int main(void)
{
    const XML_Expat_Version version = XML_ExpatVersionInfo();
    if (version.major != 2 || version.minor != 11 || version.micro != 0) return 1;
    const char known[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                         "<catalog name=\"Dunit\"><entry id=\"1\" kind=\"sample\">café &amp; 日本語</entry>"
                         "<entry id=\"2\" kind=\"sample\">hello</entry></catalog>\n";
    char document[256];
    FILE *f = fopen("/data/expat-local.xml", "rb");
    if (!f) return 1;
    const size_t n = fread(document, 1, sizeof document, f);
    const int clean = !ferror(f) && feof(f);
    if (fclose(f) != 0 || !clean || n != sizeof known - 1 || memcmp(document, known, n) != 0) return 1;
    // The fixture only admits the exact generated local XML above, never any
    // substituted file; no general XML security claim is made by this witness.
    if (!parse(document, n, n) || !parse(document, n, 7) || !parse(document, n, 1)) return 1;
    puts("[EXPAT-NATIVE] 2.11.0 trusted local XML; genuine caller seed, 3 ordinary parsing cases PASS");
    return 0;
}
