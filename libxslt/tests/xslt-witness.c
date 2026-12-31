#include <stdio.h>
#include <string.h>
#include <libxml/parser.h>
#include <libxslt/xslt.h>
#include <libxslt/xsltutils.h>
#include <libxslt/transform.h>
#include <libxslt/security.h>
#include <libexslt/exslt.h>

static int run_fixture(const char *doc, const char *style, const char *expect, xsltSecurityPrefsPtr sec) {
    xmlDocPtr xml = NULL, xsl = NULL, result = NULL;
    xsltStylesheetPtr sheet = NULL;
    xsltTransformContextPtr ctx = NULL;
    xmlChar *text = NULL;
    int len = 0, ok = 0;
    xml = xmlReadMemory(doc, (int)strlen(doc), "fixture.xml", NULL, XML_PARSE_NONET);
    xsl = xmlReadMemory(style, (int)strlen(style), "fixture.xsl", NULL, XML_PARSE_NONET);
    if (!xml || !xsl) goto done;
    sheet = xsltParseStylesheetDoc(xsl);
    if (!sheet) goto done;
    xsl = NULL;
    ctx = xsltNewTransformContext(sheet, xml);
    if (!ctx || xsltSetCtxtSecurityPrefs(sec, ctx) != 0) goto done;
    result = xsltApplyStylesheetUser(sheet, xml, NULL, NULL, NULL, ctx);
    if (!result || xsltSaveResultToString(&text, &len, result, sheet) != 0 || !text) goto done;
    ok = len == (int)strlen(expect) && memcmp(text, expect, (size_t)len) == 0;
done:
    if (text) xmlFree(text);
    if (result) xmlFreeDoc(result);
    if (ctx) xsltFreeTransformContext(ctx);
    if (sheet) xsltFreeStylesheet(sheet);
    if (xsl) xmlFreeDoc(xsl);
    if (xml) xmlFreeDoc(xml);
    return ok;
}

int main(void) {
    xsltSecurityPrefsPtr sec = xsltNewSecurityPrefs();
    if (!sec) return 1;
    const xsltSecurityOption denied[] = {
        XSLT_SECPREF_READ_FILE, XSLT_SECPREF_WRITE_FILE, XSLT_SECPREF_CREATE_DIRECTORY,
        XSLT_SECPREF_READ_NETWORK, XSLT_SECPREF_WRITE_NETWORK
    };
    for (unsigned i=0; i<sizeof(denied)/sizeof(denied[0]); ++i)
        if (xsltSetSecurityPrefs(sec, denied[i], xsltSecurityForbid) != 0) return 2;
    xsltSetDefaultSecurityPrefs(sec);
    exsltRegisterAll();
    const char *xml = "<rows><row n='20'>caf\xc3\xa9</row><row n='3'>blue</row><row n='7'>red</row></rows>";
    const char *xsl = "<xsl:stylesheet version='1.0' xmlns:xsl='http://www.w3.org/1999/XSL/Transform'>"
        "<xsl:output method='text' encoding='UTF-8'/><xsl:template match='/'>"
        "<xsl:for-each select='rows/row'><xsl:sort select='@n' data-type='number'/>"
        "<xsl:value-of select='@n'/><xsl:text>:</xsl:text><xsl:value-of select='.'/><xsl:text>;</xsl:text>"
        "</xsl:for-each><xsl:value-of select='sum(rows/row/@n)'/></xsl:template></xsl:stylesheet>";
    if (!run_fixture(xml, xsl, "3:blue;7:red;20:caf\xc3\xa9;30", sec)) return 3;
    puts("XSLT_NATIVE_SORT_UTF8_PASS");
    const char *exslt = "<xsl:stylesheet version='1.0' xmlns:xsl='http://www.w3.org/1999/XSL/Transform' xmlns:exsl='http://exslt.org/common'>"
        "<xsl:output method='text'/><xsl:template match='/'>"
        "<xsl:variable name='v'><a>hello</a><a>world</a></xsl:variable>"
        "<xsl:value-of select='count(exsl:node-set($v)/a)'/><xsl:text>:</xsl:text>"
        "<xsl:value-of select='exsl:node-set($v)/a[2]'/></xsl:template></xsl:stylesheet>";
    if (!run_fixture("<root/>", exslt, "2:world", sec)) return 4;
    puts("EXSLT_NATIVE_NODESET_PASS");
    xsltSetDefaultSecurityPrefs(NULL);
    xsltFreeSecurityPrefs(sec);
    xsltCleanupGlobals();
    xmlCleanupParser();
    return 0;
}
