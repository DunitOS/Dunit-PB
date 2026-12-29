#include <gio/gio.h>
#include <gio/gunixinputstream.h>
#include <gio/gunixoutputstream.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include "fixture_pem.h"
extern void g_io_openssl_load(GIOModule *module);
static GIOStream *stream(int rd,int wr) {
 GInputStream *in=g_unix_input_stream_new(rd,TRUE);GOutputStream *out=g_unix_output_stream_new(wr,TRUE);
 GIOStream *s=g_simple_io_stream_new(in,out);g_object_unref(in);g_object_unref(out);return s;
}
struct server_state {GIOStream *tls; int result;};
static void *serve(void *v) {
 struct server_state *s=v;GError *err=NULL;gsize got=0,wrote=0;char b[6]={0};
 if(!g_tls_connection_handshake(G_TLS_CONNECTION(s->tls),NULL,&err)){fprintf(stderr,"server TLS: %s\n",err?err->message:"unknown");s->result=21;return NULL;}
 if(g_tls_connection_get_protocol_version(G_TLS_CONNECTION(s->tls))!=G_TLS_PROTOCOL_VERSION_TLS_1_3){s->result=22;return NULL;}
 if(!g_input_stream_read_all(g_io_stream_get_input_stream(s->tls),b,5,&got,NULL,&err)||got!=5||memcmp(b,"hello",5)){s->result=23;return NULL;}
 if(!g_output_stream_write_all(g_io_stream_get_output_stream(s->tls),"world",5,&wrote,NULL,&err)||wrote!=5){s->result=24;return NULL;}
 s->result=0;return NULL;
}
int main(void) {
 g_io_openssl_load(NULL);if(!g_tls_backend_supports_tls(g_tls_backend_get_default()))return 1;
 int fd=open("/tmp/dunit-gio-owned-ca.pem",O_WRONLY|O_CREAT|O_TRUNC,0600);
 if(fd<0||write(fd,ca_pem,sizeof(ca_pem)-1)!=(ssize_t)(sizeof(ca_pem)-1)||close(fd))return 2;
 GError *err=NULL;GTlsDatabase *db=g_tls_file_database_new("/tmp/dunit-gio-owned-ca.pem",&err);
 if(!db||err){fprintf(stderr,"database: %s\n",err?err->message:"unknown");return 3;}
 gchar *pem=g_strconcat(server_pem,server_key,NULL);
 GTlsCertificate *cert=g_tls_certificate_new_from_pem(pem,-1,&err);g_free(pem);
 if(!cert||err)return 4;
 int cs[2],sc[2];if(pipe(cs)||pipe(sc))return 5;
 GIOStream *c_base=stream(sc[0],cs[1]),*s_base=stream(cs[0],sc[1]);
 GSocketConnectable *host=G_SOCKET_CONNECTABLE(g_network_address_new("fixture.invalid",443));
 GIOStream *c=g_tls_client_connection_new(c_base,host,&err);if(!c||err)return 6;
 GIOStream *s=g_tls_server_connection_new(s_base,cert,&err);if(!s||err)return 7;
 g_tls_connection_set_database(G_TLS_CONNECTION(c),db);
 // Default validation flags remain intact; no accept-certificate override.
 struct server_state state={s,99};pthread_t t;if(pthread_create(&t,NULL,serve,&state))return 8;
 if(!g_tls_connection_handshake(G_TLS_CONNECTION(c),NULL,&err)){fprintf(stderr,"client TLS: %s\n",err?err->message:"unknown");return 9;}
 if(g_tls_connection_get_peer_certificate_errors(G_TLS_CONNECTION(c)) || g_tls_connection_get_protocol_version(G_TLS_CONNECTION(c))!=G_TLS_PROTOCOL_VERSION_TLS_1_3)return 10;
 gsize wrote=0,got=0;char b[6]={0};
 if(!g_output_stream_write_all(g_io_stream_get_output_stream(c),"hello",5,&wrote,NULL,&err)||wrote!=5)return 11;
 if(!g_input_stream_read_all(g_io_stream_get_input_stream(c),b,5,&got,NULL,&err)||got!=5||memcmp(b,"world",5))return 12;
 if(pthread_join(t,NULL)||state.result)return 13;
 puts("GIO_OPENSSL_TLS13_PIPE_PASS");
 puts("ca=1 hostname=1 data=hello/world");
 g_io_stream_close(c,NULL,NULL);g_io_stream_close(s,NULL,NULL);
 g_object_unref(c);g_object_unref(s);g_object_unref(c_base);g_object_unref(s_base);g_object_unref(host);g_object_unref(cert);g_object_unref(db);
 unlink("/tmp/dunit-gio-owned-ca.pem");return 0;
}
