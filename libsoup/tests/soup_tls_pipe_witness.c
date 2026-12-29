#include <libsoup/soup.h>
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
struct server_state {GIOStream *tls; int result,handled,finished;GMainLoop *loop;};
static void handle(SoupServer *server,SoupServerMessage *msg,const char *path,GHashTable *query,gpointer data) {
 (void)server;(void)query;struct server_state *s=data;
 const char *method=soup_server_message_get_method(msg),*host=soup_message_headers_get_one(soup_server_message_get_request_headers(msg),"Host");
 if(!method||strcmp(method,"GET")||strcmp(path,"/fixture")||!host||strcmp(host,"fixture.invalid")){s->result=31;soup_server_message_set_status(msg,SOUP_STATUS_BAD_REQUEST,NULL);return;}
 s->handled++;
 soup_server_message_set_status(msg,SOUP_STATUS_OK,NULL);
 soup_server_message_set_response(msg,"text/plain",SOUP_MEMORY_STATIC,"dunit-native-https",18);
}
static void finished(SoupServer *server,SoupServerMessage *msg,gpointer data){(void)server;(void)msg;struct server_state *s=data;s->finished++;g_main_loop_quit(s->loop);}
static gboolean deadline(gpointer data){struct server_state *s=data;if(!s->finished)s->result=32;g_main_loop_quit(s->loop);return G_SOURCE_REMOVE;}
static void *serve(void *v) {
 struct server_state *s=v;GError *err=NULL;
 if(!g_tls_connection_handshake(G_TLS_CONNECTION(s->tls),NULL,&err)){fprintf(stderr,"server TLS: %s\n",err?err->message:"unknown");s->result=21;return NULL;}
 if(g_tls_connection_get_protocol_version(G_TLS_CONNECTION(s->tls))!=G_TLS_PROTOCOL_VERSION_TLS_1_3){s->result=22;return NULL;}
 GMainContext *context=g_main_context_new();g_main_context_push_thread_default(context);s->loop=g_main_loop_new(context,FALSE);
 SoupServer *server=soup_server_new(NULL,NULL);if(!server){s->result=33;return NULL;}
 soup_server_add_handler(server,"/fixture",handle,s,NULL);g_signal_connect(server,"request-finished",G_CALLBACK(finished),s);
 // The public accepted-stream API requires endpoint metadata even for a
 // private stream fixture. These loopback values do not create sockets.
 GInetAddress *ip=g_inet_address_new_loopback(G_SOCKET_FAMILY_IPV4);
 GSocketAddress *local=g_inet_socket_address_new(ip,443),*remote=g_inet_socket_address_new(ip,12345);g_object_unref(ip);
 if(!soup_server_accept_iostream(server,s->tls,local,remote,&err)){s->result=34;return NULL;}
 g_object_unref(local);g_object_unref(remote);
 GSource *timer=g_timeout_source_new_seconds(30);g_source_set_callback(timer,deadline,s,NULL);g_source_attach(timer,context);
 /* accept_iostream may finish synchronously before the loop starts. */
 if(!s->finished)g_main_loop_run(s->loop);g_source_destroy(timer);g_source_unref(timer);
 if(s->handled!=1||s->finished!=1||s->result!=0){if(!s->result)s->result=35;}else puts("LIBSOUP_SERVER_HTTP_OVER_TLS_PASS");
 soup_server_disconnect(server);g_object_unref(server);g_main_loop_unref(s->loop);g_main_context_pop_thread_default(context);g_main_context_unref(context);return NULL;
}
int main(void) {
 g_io_openssl_load(NULL);if(!g_tls_backend_supports_tls(g_tls_backend_get_default()))return 1;
 int fd=open("/tmp/dunit-soup-owned-ca.pem",O_WRONLY|O_CREAT|O_TRUNC,0600);
 if(fd<0||write(fd,ca_pem,sizeof(ca_pem)-1)!=(ssize_t)(sizeof(ca_pem)-1)||close(fd))return 2;
 GError *err=NULL;GTlsDatabase *db=g_tls_file_database_new("/tmp/dunit-soup-owned-ca.pem",&err);if(!db||err)return 3;
 gchar *pem=g_strconcat(server_pem,server_key,NULL);
 GTlsCertificate *cert=g_tls_certificate_new_from_pem(pem,-1,&err);g_free(pem);if(!cert||err)return 4;
 int cs[2],sc[2];if(pipe(cs)||pipe(sc))return 5;
 GIOStream *c_base=stream(sc[0],cs[1]),*s_base=stream(cs[0],sc[1]);
 GSocketConnectable *host=G_SOCKET_CONNECTABLE(g_network_address_new("fixture.invalid",443));
 GIOStream *c=g_tls_client_connection_new(c_base,host,&err);if(!c||err)return 6;
 GIOStream *s=g_tls_server_connection_new(s_base,cert,&err);if(!s||err)return 7;
 g_tls_connection_set_database(G_TLS_CONNECTION(c),db);
 // Normal default certificate and hostname validation remains intact.
 struct server_state state={s,0,0,0,NULL};pthread_t t;if(pthread_create(&t,NULL,serve,&state))return 8;
 if(!g_tls_connection_handshake(G_TLS_CONNECTION(c),NULL,&err)){fprintf(stderr,"client TLS: %s\n",err?err->message:"unknown");return 9;}
 if(g_tls_connection_get_peer_certificate_errors(G_TLS_CONNECTION(c)) || g_tls_connection_get_protocol_version(G_TLS_CONNECTION(c))!=G_TLS_PROTOCOL_VERSION_TLS_1_3)return 10;
 const char req[]="GET /fixture HTTP/1.1\r\nHost: fixture.invalid\r\nConnection: close\r\n\r\n";
 gsize wrote=0;if(!g_output_stream_write_all(g_io_stream_get_output_stream(c),req,sizeof req-1,&wrote,NULL,&err)||wrote!=sizeof req-1)return 11;
 char b[2048]={0};gsize len=0; GInputStream *in=g_io_stream_get_input_stream(c);char *body=NULL;
 while(len<sizeof b-1){gssize got=g_input_stream_read(in,b+len,sizeof b-1-len,NULL,&err);if(got<=0){if(err)fprintf(stderr,"client read: %s\n",err->message);break;}len+=(gsize)got;b[len]=0;body=strstr(b,"\r\n\r\n");if(body&&len>=(gsize)(body+4-b)+18)break;}
 if(!body||strncmp(b,"HTTP/1.1 200",12)||len!=(gsize)(body+4-b)+18||memcmp(body+4,"dunit-native-https",18))return 12;
 if(pthread_join(t,NULL)||state.result)return 13;
 puts("LIBSOUP_HTTPS_EXACT_BODY_PASS");
 puts("tls=1.3 ca=1 hostname=1 http=200 bytes=18");
 g_io_stream_close(c,NULL,NULL);g_io_stream_close(s,NULL,NULL);
 g_object_unref(c);g_object_unref(s);g_object_unref(c_base);g_object_unref(s_base);g_object_unref(host);g_object_unref(cert);g_object_unref(db);
 unlink("/tmp/dunit-soup-owned-ca.pem");return 0;
}
