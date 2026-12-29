#include <gio/gio.h>
#include <stdio.h>
#include <string.h>
#include "fixture_pem.h"
extern void g_io_openssl_load(GIOModule *module);
int main(void) {
  g_io_openssl_load(NULL);
  GTlsBackend *backend=g_tls_backend_get_default();
  if(!backend||!g_tls_backend_supports_tls(backend)||strcmp(G_OBJECT_TYPE_NAME(backend),"GTlsBackendOpenssl"))return 1;
  puts("GIO_OPENSSL_NATIVE_BACKEND_PASS");
  GError *err=NULL;
  GTlsCertificate *ca=g_tls_certificate_new_from_pem(ca_pem,-1,&err);
  if(!ca||err)return 2;
  GTlsCertificate *cert=g_tls_certificate_new_from_pem(server_pem,-1,&err);
  if(!cert||err)return 3;
  GPtrArray *dns=g_tls_certificate_get_dns_names(cert);
  if(!dns||dns->len!=1)return 4;
  gsize n=0; const char *name=g_bytes_get_data(g_ptr_array_index(dns,0),&n);
  if(n!=15||memcmp(name,"fixture.invalid",15))return 5;
  g_ptr_array_unref(dns);
  puts("GIO_OPENSSL_NATIVE_CERT_PARSE_PASS");
  GSocketConnectable *yes=G_SOCKET_CONNECTABLE(g_network_address_new("fixture.invalid",443));
  GSocketConnectable *no=G_SOCKET_CONNECTABLE(g_network_address_new("different.invalid",443));
  GTlsCertificateFlags correct=g_tls_certificate_verify(cert,yes,ca);
  GTlsCertificateFlags wrong=g_tls_certificate_verify(cert,no,ca);
  printf("GIO_VERIFY_FLAGS correct=%u wrong=%u\n",(unsigned)correct,(unsigned)wrong);
  g_object_unref(yes);g_object_unref(no);g_object_unref(cert);g_object_unref(ca);
  if(correct || !(wrong & G_TLS_CERTIFICATE_BAD_IDENTITY))return 6;
  puts("GIO_OPENSSL_NATIVE_CERT_VERIFY_PASS");
  return 0;
}
