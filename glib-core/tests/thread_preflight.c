/* Normal GLib worker/queue and condition variable as used by Pango's FC backend. */
#include <glib.h>
#include <stdio.h>
typedef struct {GMutex mutex;GCond cond;gboolean ready;GAsyncQueue *jobs,*results;} Work;
static gpointer worker(gpointer data) {
    Work *w=data;
    g_mutex_lock(&w->mutex);w->ready=TRUE;g_cond_signal(&w->cond);g_mutex_unlock(&w->mutex);
    int input=GPOINTER_TO_INT(g_async_queue_pop(w->jobs));
    g_async_queue_push(w->results,GINT_TO_POINTER(input+7));
    return GINT_TO_POINTER(input*2);
}
int main(void) {
    Work w={0};g_mutex_init(&w.mutex);g_cond_init(&w.cond);
    w.jobs=g_async_queue_new();w.results=g_async_queue_new();
    g_mutex_lock(&w.mutex);GThread *thread=g_thread_new("pango-preflight",worker,&w);
    if(!thread)return 1;
    while(!w.ready)g_cond_wait(&w.cond,&w.mutex);
    g_mutex_unlock(&w.mutex);
    g_async_queue_push(w.jobs,GINT_TO_POINTER(21));
    if(GPOINTER_TO_INT(g_async_queue_pop(w.results))!=28)return 2;
    if(GPOINTER_TO_INT(g_thread_join(thread))!=42)return 3;
    g_async_queue_unref(w.jobs);g_async_queue_unref(w.results);g_cond_clear(&w.cond);g_mutex_clear(&w.mutex);
    puts("[PANGO-PREFLIGHT] genuine GThread GCond GMutex async queues 21->28 join42 OK");return 0;
}
