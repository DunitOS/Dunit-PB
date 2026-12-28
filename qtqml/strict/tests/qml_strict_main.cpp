#include <QtCore/QCoreApplication>
#include <QtCore/QThread>
#include <dunit/main-stack.h>
#include <sys/auxv.h>
#include <cstdio>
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
static bool check_stack(const char *phase)
{
    const auto version=getauxval(DUNIT_AT_STACK_VERSION);
    const auto base=getauxval(DUNIT_AT_STACK_BASE);
    const auto size=getauxval(DUNIT_AT_STACK_SIZE);
    const auto guard=getauxval(DUNIT_AT_STACK_GUARD);
    volatile unsigned char local = 0;
    const uintptr_t at = reinterpret_cast<uintptr_t>(&local);
    if (version!=DUNIT_MAIN_STACK_VERSION || !base || size!=DUNIT_MAIN_STACK_MAX || guard!=DUNIT_MAIN_STACK_PAGE || base%4096 || size%4096 || base+size<base || at<base || at>=base+size)
        return false;
    pthread_attr_t attr; void *address=nullptr; size_t length=0, guard_size=0;
    if (pthread_getattr_np(pthread_self(), &attr)!=0)
        return false;
    bool ok=(!pthread_attr_getstack(&attr,&address,&length) && !pthread_attr_getguardsize(&attr,&guard_size) && reinterpret_cast<uintptr_t>(address)==base && length==size && guard_size==guard);
    if (pthread_attr_destroy(&attr)!=0) return false;
    if (ok) {
        std::printf("[QT-QML-STRICT] main stack size=%lu guard=%lu auxv pthread attributes verified phase=%s\n",(unsigned long)size,(unsigned long)guard,phase);
        std::fflush(stdout);
    }
    return ok;
}
static void *run_on_initial_thread() {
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
    const int first = object->property("result").toInt();
    if(!object->setProperty("input",9) || object->property("result").toInt()!=84) return fail("QML binding update");
    qInfo("[QT-QJS] genuine QQmlComponent custom registered type and reactive property exact");
    qInfo("[QT-QML-STRICT] reactive binding %d -> %d",first,object->property("result").toInt());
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
DUNIT_REQUEST_MAIN_STACK_BYTES(DUNIT_MAIN_STACK_MAX);
int main(int argc,char **argv)
{
    const pthread_t initial = pthread_self();
    if (!check_stack("before")) { std::puts("[QT-QML-STRICT] FAIL before"); return 40; }
    QCoreApplication app(argc,argv);
    if (!pthread_equal(initial,pthread_self()) || !QThread::isMainThread()) {
        std::puts("[QT-QML-STRICT] FAIL initial thread"); return 41;
    }
    qInfo("[QT-QML-STRICT] initial pthread unchanged; QThread::isMainThread=true");
    if (run_on_initial_thread()) return 42;
    if (!pthread_equal(initial,pthread_self()) || !QThread::isMainThread() || !check_stack("after")) {
        std::puts("[QT-QML-STRICT] FAIL after"); return 43;
    }
    return 0;
}
