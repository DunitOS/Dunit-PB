#include <gio/gio.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    static const char payload[]="Dunit native GIO fixture 42\n";
    GError *err=NULL;
    GFile *f=g_file_new_for_path("/testdata/gio.txt");
    GFileInfo *info=g_file_query_info(f,G_FILE_ATTRIBUTE_STANDARD_SIZE "," G_FILE_ATTRIBUTE_STANDARD_TYPE,
                                    G_FILE_QUERY_INFO_NONE,NULL,&err);
    if(!info || err || g_file_info_get_size(info)!=(goffset)(sizeof payload-1) ||
       g_file_info_get_file_type(info)!=G_FILE_TYPE_REGULAR) return 1;
    g_object_unref(info);
    GFileInputStream *fs=g_file_read(f,NULL,&err);
    if(!fs || err) return 2;
    char data[sizeof payload]={0};gsize got=0;
    if(!g_input_stream_read_all(G_INPUT_STREAM(fs),data,sizeof payload-1,&got,NULL,&err) ||
       err || got!=sizeof payload-1 || memcmp(data,payload,got)) return 3;
    if(g_input_stream_read(G_INPUT_STREAM(fs),data,1,NULL,&err)!=0 || err) return 4;
    if(!g_input_stream_close(G_INPUT_STREAM(fs),NULL,&err)||err) return 5;
    g_object_unref(fs);g_object_unref(f);
    GOutputStream *memory=g_memory_output_stream_new_resizable();
    gsize written=0;
    if(!g_output_stream_write_all(memory,payload,sizeof payload-1,&written,NULL,&err)||
       err || written!=sizeof payload-1) return 6;
    if(!g_output_stream_close(memory,NULL,&err)||err) return 7;
    GBytes *bytes=g_memory_output_stream_steal_as_bytes(G_MEMORY_OUTPUT_STREAM(memory));
    g_object_unref(memory);
    if(!bytes || g_bytes_get_size(bytes)!=sizeof payload-1 ||
       memcmp(g_bytes_get_data(bytes,NULL),payload,sizeof payload-1)) return 8;
    GInputStream *ins=g_memory_input_stream_new_from_bytes(bytes);
    g_bytes_unref(bytes);
    got=0;
    if(!g_input_stream_read_all(ins,data,sizeof payload-1,&got,NULL,&err)||
       err||got!=sizeof payload-1||memcmp(data,payload,got)) return 9;
    if(!g_input_stream_close(ins,NULL,&err)||err) return 10;
    g_object_unref(ins);
    puts("[GIO] actual regular file type,size,read,EOF and exact memory stream roundtrip OK");
    return 0;
}
