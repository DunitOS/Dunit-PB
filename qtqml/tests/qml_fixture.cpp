#include <QtCore/QCoreApplication>
#include <QtCore/QDebug>
#include <QtCore/QVariant>
#include <QtQml/QJSEngine>
#include <QtQml/QJSValue>
#include <QtQml/QQmlEngine>
#include <QtQml/QQmlComponent>
#include <QtQml/qqml.h>
#include <memory>
#include <pthread.h>
#include <cstdint>
static void *fail(const char *msg) {
    qCritical("[QT-QJS] FAIL %s",msg);
    return reinterpret_cast<void*>(uintptr_t(1));
}
static void *run(void *) {
    pthread_attr_t attr;
    if(pthread_getattr_np(pthread_self(),&attr)) return fail("getattr");
    void *base=nullptr; size_t size=0,guard=0;
    const int rc=pthread_attr_getstack(&attr,&base,&size);
    const int grc=pthread_attr_getguardsize(&attr,&guard);
    pthread_attr_destroy(&attr);
    if(rc || grc || !base || size<1024*1024 || guard<4096) return fail("thread stack/guard");
    qInfo("[QT-QJS] native thread stack %llu guard %llu",static_cast<unsigned long long>(size),static_cast<unsigned long long>(guard));
    qmlRegisterType<QObject>("DunitFixture",1,0,"Fixture");
    QQmlEngine qml;
    QQmlComponent component(&qml);
    component.setData(QByteArray("import DunitFixture 1.0\nFixture { property int input: 7; property int result: input * input + 3; property string label: \"Dunit\" }"),QUrl(QStringLiteral("qrc:/DunitFixture.qml")));
    if(!component.isReady()) {
        for(const auto &error:component.errors())qCritical()<<error.toString();
        return fail("QQmlComponent isReady");
    }
    const std::unique_ptr<QObject> object(component.create());
    if(!object || object->property("result").toInt()!=52 || object->property("label").toString()!=QStringLiteral("Dunit")) return fail("QML properties");
    if(!object->setProperty("input",9) || object->property("result").toInt()!=84) return fail("QML binding update");
    qInfo("[QT-QJS] genuine QQmlComponent custom registered type and reactive property exact");
    QJSEngine engine;
    auto val=engine.evaluate(QStringLiteral("(() => { const rows = [1,2,3,4,5,6]; return rows.filter(x => x % 2 === 0).map(x => x*x).reduce((a,b) => a+b,0); })()"));
    if(val.isError() || val.toInt()!=56) return fail("arithmetic array closures");
    val=engine.evaluate(QStringLiteral("({name: 'Dunit', count: 7, nested:{ok:true}, items:[3,5,8]})"));
    if(val.isError() || !val.isObject() || val.property(QStringLiteral("name")).toString()!=QStringLiteral("Dunit") ||
       val.property(QStringLiteral("count")).toInt()!=7 || !val.property(QStringLiteral("nested")).property(QStringLiteral("ok")).toBool() ||
       val.property(QStringLiteral("items")).property(2).toInt()!=8) return fail("object/array property");
    val=engine.evaluate(QStringLiteral("function square(n) { return n*n; }; square"));
    if(val.isError() || !val.isCallable() || val.call(QJSValueList{QJSValue(11)}).toInt()!=121) return fail("callable");
    val=engine.evaluate(QStringLiteral("JSON.stringify({name:'Dunit',nums:[2,4,8]})"));
    if(val.isError() || val.toString()!=QStringLiteral("{\"name\":\"Dunit\",\"nums\":[2,4,8]}")) return fail("JSON");
    val=engine.evaluate(QStringLiteral("/^[A-Za-z]+[0-9]+$/.test('Dunit42')"));
    if(val.isError() || !val.toBool()) return fail("regexp");
    val=engine.evaluate(QStringLiteral("throw new Error('ordinary expected error')"));
    if(!val.isError() || !val.toString().contains(QStringLiteral("ordinary expected error"))) return fail("error object");
    for(int i=0;i<32;++i) {
        val=engine.evaluate(QStringLiteral("Array.from({length:128}, (_,i)=>({i, square:i*i})).reduce((sum,o)=>sum+o.square,0)"));
        if(val.isError() || val.toInt()!=690880) return fail("bounded allocations");
        engine.collectGarbage();
    }
    qInfo("[QT-QJS] PASS arithmetic objects functions JSON regexp errors garbage collection");
    return nullptr;
}
int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    pthread_attr_t attr; pthread_t worker;
    if(pthread_attr_init(&attr)) return 1;
    if(pthread_attr_setstacksize(&attr,1024*1024)||pthread_attr_setguardsize(&attr,4096)) {
        pthread_attr_destroy(&attr); return 2;
    }
    int rc=pthread_create(&worker,&attr,run,nullptr);
    pthread_attr_destroy(&attr);
    if(rc) { qCritical("[QT-QJS] FAIL create thread rc=%d",rc); return 3; }
    void *result=nullptr;
    if(pthread_join(worker,&result)||result) return 4;
    qInfo("[QT-QJS] worker joined cleanly");
    return 0;
}
