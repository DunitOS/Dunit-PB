#include <openssl/ssl.h>
#include <openssl/pem.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/x509v3.h>
#include <stdio.h>
#include <string.h>
#include "fixture_pem.h"
static X509 *cert(const char *s) { BIO *b=BIO_new_mem_buf(s,-1); if(!b)return NULL; X509 *x=PEM_read_bio_X509(b,NULL,NULL,NULL); BIO_free(b); return x; }
static EVP_PKEY *key(const char *s) { BIO *b=BIO_new_mem_buf(s,-1); if(!b)return NULL; EVP_PKEY *k=PEM_read_bio_PrivateKey(b,NULL,NULL,NULL); BIO_free(b); return k; }
static int drive(SSL *client, SSL *server) {
  int cd=0,sd=0;
  for(int n=0;n<100;n++) {
    if(!cd) {int r=SSL_do_handshake(client); if(r==1) cd=1; else {int e=SSL_get_error(client,r); if(e!=SSL_ERROR_WANT_READ && e!=SSL_ERROR_WANT_WRITE)return -1;}}
    if(!sd) {int r=SSL_do_handshake(server); if(r==1) sd=1; else {int e=SSL_get_error(server,r); if(e!=SSL_ERROR_WANT_READ && e!=SSL_ERROR_WANT_WRITE)return -2;}}
    if(cd&&sd)return 1;
  }
  return 0;
}
static int tls(const char *host,int trust) {
  SSL_CTX *cc=SSL_CTX_new(TLS_client_method()), *sc=SSL_CTX_new(TLS_server_method());
  if(!cc||!sc)return 11;
  if(!SSL_CTX_set_min_proto_version(cc,TLS1_3_VERSION)||!SSL_CTX_set_max_proto_version(cc,TLS1_3_VERSION)||!SSL_CTX_set_min_proto_version(sc,TLS1_3_VERSION)||!SSL_CTX_set_max_proto_version(sc,TLS1_3_VERSION))return 12;
  X509 *ca=cert(ca_pem), *leaf=cert(server_pem); EVP_PKEY *priv=key(server_key);
  if(!ca||!leaf||!priv||!SSL_CTX_use_certificate(sc,leaf)||!SSL_CTX_use_PrivateKey(sc,priv)||!SSL_CTX_check_private_key(sc))return 13;
  if(trust && !X509_STORE_add_cert(SSL_CTX_get_cert_store(cc),ca))return 14;
  SSL_CTX_set_verify(cc,SSL_VERIFY_PEER,NULL);
  SSL *c=SSL_new(cc), *s=SSL_new(sc); if(!c||!s)return 15;
  if(!SSL_set1_host(c,host)||!SSL_set_tlsext_host_name(c,host))return 16;
  X509_VERIFY_PARAM_set_time(SSL_get0_param(c),(time_t)FIXTURE_VERIFY_TIME);
  BIO *cb=NULL,*sb=NULL; if(!BIO_new_bio_pair(&cb,0,&sb,0))return 17;
  SSL_set_bio(c,cb,cb); SSL_set_bio(s,sb,sb); SSL_set_connect_state(c); SSL_set_accept_state(s);
  int r=drive(c,s), result=0;
  if(trust && !strcmp(host,"fixture.invalid")) {
    if(r!=1||SSL_get_verify_result(c)!=X509_V_OK||SSL_version(c)!=TLS1_3_VERSION) result=18;
    else {char out[8]={0};size_t sent=0,read=0; if(!SSL_write_ex(c,"hello",5,&sent)||sent!=5||!SSL_read_ex(s,out,sizeof(out),&read)||read!=5||memcmp(out,"hello",5)) result=19;}
  } else {
    long v=SSL_get_verify_result(c);
    if(r!=-1 || (trust?v!=X509_V_ERR_HOSTNAME_MISMATCH:v==X509_V_OK))result=20;
  }
  SSL_free(c);SSL_free(s);SSL_CTX_free(cc);SSL_CTX_free(sc);EVP_PKEY_free(priv);X509_free(ca);X509_free(leaf);
  return result;
}
int main(void) {
 static const unsigned char known[32]={0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
 unsigned char digest[32],rnd[32]; unsigned int len=0;
 if(!EVP_Digest("abc",3,digest,&len,EVP_sha256(),NULL)||len!=32||memcmp(digest,known,32))return 1;
 puts("OPENSSL_SHA256_NATIVE_PASS");
 int rand_ok=RAND_bytes(rnd,sizeof(rnd));
 if(rand_ok!=1) {puts("OPENSSL_NATIVE_NO_TRUSTED_ENTROPY"); return 0;}
 int r=tls("fixture.invalid",1);if(r)return r;
 r=tls("different.invalid",1);if(r)return r;
 r=tls("fixture.invalid",0);if(r)return r;
 puts("OPENSSL_TLS13_NATIVE_PASS");
 puts("trust=1 hostname=1 no_ca_refused=1");
 return 0;
}
