#include <libsoup/soup.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  if(soup_get_major_version()!=3||soup_get_minor_version()!=8||soup_get_micro_version()!=2)return 1;
  SoupMessage *msg=soup_message_new("GET","https://fixture.invalid/path?query=1");
  if(!msg)return 2;
  GUri *uri=soup_message_get_uri(msg);
  if(!uri||strcmp(g_uri_get_scheme(uri),"https")||strcmp(g_uri_get_host(uri),"fixture.invalid")||strcmp(g_uri_get_path(uri),"/path")||strcmp(g_uri_get_query(uri),"query=1"))return 3;
  SoupMessageHeaders *h=soup_message_get_request_headers(msg);
  soup_message_headers_append(h,"Accept","text/html");
  soup_message_headers_append(h,"Accept-Language","en-US");
  if(strcmp(soup_message_headers_get_one(h,"Accept"),"text/html")||strcmp(soup_message_headers_get_one(h,"Accept-Language"),"en-US"))return 4;
  SoupCookie *c=soup_cookie_parse("session=local; Path=/; Secure; HttpOnly",uri);
  if(!c||strcmp(soup_cookie_get_name(c),"session")||strcmp(soup_cookie_get_value(c),"local")||!soup_cookie_get_secure(c)||!soup_cookie_get_http_only(c))return 5;
  soup_cookie_free(c);g_object_unref(msg);
  puts("LIBSOUP_NATIVE_API_PASS");
  puts("uri=1 headers=1 cookies=1");
  if(!g_tls_backend_supports_tls(g_tls_backend_get_default()))puts("LIBSOUP_TLS_NOT_QUALIFIED");
  else puts("LIBSOUP_TLS_BACKEND_PRESENT_UNTESTED");
  return 0;
}
