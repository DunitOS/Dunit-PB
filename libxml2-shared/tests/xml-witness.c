#include <stdio.h>
#include <string.h>
#include <libxml/parser.h>
#include <libxml/tree.h>
#include <libxml/xpath.h>
#include <libxml/xpathInternals.h>
#include <libxml/HTMLparser.h>
#include <libxml/HTMLtree.h>

/* Count actual successful parser stages in writable application state. */
volatile unsigned completed_stages = 1;
int main(void) {
  const char doc[]="<?xml version='1.0' encoding='ISO-8859-1'?><root xmlns:t='urn:dunit'><t:item>caf\xe9</t:item><t:item value='17'>two</t:item></root>";
  xmlDocPtr xml=xmlReadMemory(doc,(int)sizeof(doc)-1,"native.xml",NULL,XML_PARSE_NONET);
  if(!xml)return 1;
  xmlXPathContextPtr ctx=xmlXPathNewContext(xml);
  if(!ctx||xmlXPathRegisterNs(ctx,BAD_CAST "t",BAD_CAST "urn:dunit")!=0)return 2;
  xmlXPathObjectPtr nodes=xmlXPathEvalExpression(BAD_CAST "/root/t:item",ctx);
  if(!nodes||!nodes->nodesetval||nodes->nodesetval->nodeNr!=2)return 3;
  xmlChar *text=xmlNodeGetContent(nodes->nodesetval->nodeTab[0]);
  if(!text||strcmp((char*)text,"caf\xc3\xa9")!=0)return 4;
  xmlFree(text);xmlXPathFreeObject(nodes);xmlXPathFreeContext(ctx);xmlFreeDoc(xml);
  ++completed_stages; puts("XML_NATIVE_XPATH_ENCODING_PASS");
  const char *html="<!DOCTYPE html><html><head><title>Dunit</title></head><body><p>Hello &amp; world</p></body></html>";
  htmlDocPtr h=htmlReadMemory(html,(int)strlen(html),"native.html",NULL,HTML_PARSE_NONET);
  if(!h)return 5;
  xmlXPathContextPtr hc=xmlXPathNewContext(h);xmlXPathObjectPtr title=xmlXPathEvalExpression(BAD_CAST "string(/html/head/title)",hc);
  if(!title||!title->stringval||strcmp((char*)title->stringval,"Dunit")!=0)return 6;
  xmlXPathFreeObject(title);xmlXPathFreeContext(hc);xmlFreeDoc(h);
  ++completed_stages; puts("XML_NATIVE_HTML_PASS");
  const char *one="<root><name>Du",*two="nit</name></root>";
  xmlParserCtxtPtr p=xmlCreatePushParserCtxt(NULL,NULL,NULL,0,"push.xml");
  if(!p||xmlParseChunk(p,one,(int)strlen(one),0)||xmlParseChunk(p,two,(int)strlen(two),1)||!p->wellFormed)return 7;
  xmlDocPtr pd=p->myDoc;p->myDoc=NULL;
  xmlNodePtr root=xmlDocGetRootElement(pd);xmlChar *pt=xmlNodeGetContent(root);
  if(!pt||strcmp((char*)pt,"Dunit")!=0)return 8;
  xmlFree(pt);xmlFreeDoc(pd);xmlFreeParserCtxt(p);
  ++completed_stages; puts("XML_NATIVE_PUSH_PASS");
  return completed_stages==4 ? 0 : 9;
}
