#include <glib.h>
#include <glib-unix.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>

static gboolean timeout_cb(gpointer p) {
    guint *count=p;
    ++*count;
    return G_SOURCE_REMOVE;
}
int main(void)
{
    GString *s=g_string_new("Dunit");
    g_string_append_printf(s,"-%d",40);
    if(strcmp(s->str,"Dunit-40")) return 1;
    g_string_free(s,TRUE);
    GArray *arr=g_array_new(FALSE,FALSE,sizeof(int));
    int a=3,b=5,c=7;
    g_array_append_val(arr,a);g_array_append_val(arr,b);g_array_append_val(arr,c);
    if(arr->len!=3 || g_array_index(arr,int,1)!=5) return 2;
    g_array_free(arr,TRUE);
    GHashTable *h=g_hash_table_new_full(g_str_hash,g_str_equal,g_free,g_free);
    g_hash_table_insert(h,g_strdup("key"),g_strdup("value"));
    if(strcmp(g_hash_table_lookup(h,"key"),"value")) return 3;
    g_hash_table_destroy(h);
    GError *error=NULL;
    GRegex *regex=g_regex_new("^Dunit-[0-9]+$",0,0,&error);
    if(!regex || error || !g_regex_match(regex,"Dunit-40",0,NULL) ||
       g_regex_match(regex,"Other",0,NULL)) return 4;
    g_regex_unref(regex);
    if(!g_utf8_validate("A\303\251",-1,NULL) || g_utf8_strlen("A\303\251",-1)!=2) return 5;
    int fds[2];
    if(pipe(fds)!=0) return 9;
    GPollFD ready={fds[0],G_IO_IN,0};
    if(g_poll(&ready,1,1)!=0 || write(fds[1],"x",1)!=1 ||
       g_poll(&ready,1,100)!=1 || !(ready.revents&G_IO_IN)) return 10;
    char byte=0;
    if(read(fds[0],&byte,1)!=1 || byte!='x') return 11;
    close(fds[0]); close(fds[1]);
    GMainContext *context=g_main_context_new();
    GSource *source=g_timeout_source_new(10);
    guint count=0;
    g_source_set_callback(source,timeout_cb,&count,NULL);
    g_source_attach(source,context);g_source_unref(source);
    gint64 before=g_get_monotonic_time();
    while(!count) g_main_context_iteration(context,TRUE);
    if(count!=1 || g_get_monotonic_time()-before<9000) return 6;
    g_main_context_unref(context);
    int fd=open("/app/glib_core_witness",O_RDONLY);
    if(fd<0) return 7;
    char *path=g_unix_fd_query_path(fd,&error);
    close(fd);
    if(path || !error || error->domain!=G_FILE_ERROR || error->code!=G_FILE_ERROR_NOSYS) return 8;
    g_error_free(error);
    puts("[GLIB-CORE] string array hash regex UTF-8 pipe readiness main-context timer and explicit fd path unsupported OK");
    return 0;
}
