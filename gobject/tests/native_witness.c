#include <glib-object.h>
#include <stdio.h>

typedef struct { GObject parent; gint value; } DunitProbe;
typedef struct { GObjectClass parent_class; } DunitProbeClass;
G_DEFINE_TYPE(DunitProbe,dunit_probe,G_TYPE_OBJECT)
enum { PROP_ZERO, PROP_VALUE };
static guint probe_signal;
static guint calls;

static void set_prop(GObject *obj,guint id,const GValue *value,GParamSpec *pspec) {
    if(id==PROP_VALUE) ((DunitProbe*)obj)->value=g_value_get_int(value);
    else G_OBJECT_WARN_INVALID_PROPERTY_ID(obj,id,pspec);
}
static void get_prop(GObject *obj,guint id,GValue *value,GParamSpec *pspec) {
    if(id==PROP_VALUE) g_value_set_int(value,((DunitProbe*)obj)->value);
    else G_OBJECT_WARN_INVALID_PROPERTY_ID(obj,id,pspec);
}
static void dunit_probe_class_init(DunitProbeClass *class) {
    GObjectClass *object=G_OBJECT_CLASS(class);
    object->set_property=set_prop;
    object->get_property=get_prop;
    g_object_class_install_property(object,PROP_VALUE,
        g_param_spec_int("value","Value","Ordinary test value",0,100,0,G_PARAM_READWRITE));
    probe_signal=g_signal_new("calculate",G_TYPE_FROM_CLASS(class),G_SIGNAL_RUN_LAST,
        0,NULL,NULL,g_cclosure_marshal_generic,G_TYPE_INT,2,G_TYPE_INT,G_TYPE_DOUBLE);
}
static void dunit_probe_init(DunitProbe *self) { self->value=0; }
static gint on_calculate(DunitProbe *self,gint a,gdouble b,gpointer data) {
    const gint *bias=data;
    ++calls;
    return self->value+a+(gint)(b*2)+*bias;
}
int main(void) {
    DunitProbe *probe=g_object_new(dunit_probe_get_type(),"value",12,NULL);
    if(!probe || !probe_signal) return 1;
    gint readback=0;
    g_object_get(probe,"value",&readback,NULL);
    if(readback!=12) return 2;
    gint bias=3;gint result=0;
    gulong h=g_signal_connect(probe,"calculate",G_CALLBACK(on_calculate),&bias);
    if(!h) return 3;
    g_signal_emit(probe,probe_signal,0,7,(gdouble)5,&result);
    if(result!=32 || calls!=1) return 4;
    GValue argv[3]={G_VALUE_INIT,G_VALUE_INIT,G_VALUE_INIT};
    GValue ret=G_VALUE_INIT;
    g_value_init(&argv[0],dunit_probe_get_type());g_value_set_object(&argv[0],probe);
    g_value_init(&argv[1],G_TYPE_INT);g_value_set_int(&argv[1],2);
    g_value_init(&argv[2],G_TYPE_DOUBLE);g_value_set_double(&argv[2],1.5);
    g_value_init(&ret,G_TYPE_INT);
    g_signal_emitv(argv,probe_signal,0,&ret);
    if(g_value_get_int(&ret)!=20 || calls!=2) return 5;
    for(unsigned i=0;i<3;i++)g_value_unset(&argv[i]);
    g_value_unset(&ret);
    g_signal_handler_disconnect(probe,h);
    gpointer weak=probe;
    g_object_add_weak_pointer(G_OBJECT(probe),&weak);
    g_object_unref(probe);
    if(weak) return 6;
    puts("[GOBJECT] property, generic fixed C callback int/double, emitv and weak lifetime OK");
    return 0;
}
