#include <QtCore/QCoreApplication>
#include <QtCore/QDebug>
#include <QtXml/QDomDocument>
#include <QtXml/QDomElement>
#include <QtCore/QtPlugin>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <QtSql/QSqlQueryModel>
#include <QtCore/QThread>
#include <dunit/main-stack.h>
#include <sys/auxv.h>
#include <cstdio>
#include <pthread.h>
#include <cstdint>
DUNIT_REQUEST_MAIN_STACK_BYTES(DUNIT_MAIN_STACK_MAX);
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
        std::printf("[QT-DATA-STRICT] main stack size=%lu guard=%lu auxv pthread attributes verified phase=%s\n",(unsigned long)size,(unsigned long)guard,phase);
        std::fflush(stdout);
    }
    return ok;
}

namespace xml_fixture {
static bool check(bool ok,const char *label)
{
    if(!ok)qCritical("[QT-XML] FAIL %s",label);
    return ok;
}
int run()
{
    QDomDocument doc;
    const QByteArray input("<ledger><entry id=\"1\">Alpha &amp; β</entry><entry id=\"2\"><value>17</value></entry></ledger>");
    if(!check(bool(doc.setContent(input)),"parse"))return 2;
    auto root=doc.documentElement();
    auto entries=root.elementsByTagName(QStringLiteral("entry"));
    if(!check(root.tagName()==QStringLiteral("ledger")&&entries.size()==2,"root and entries"))return 3;
    auto first=entries.at(0).toElement(), second=entries.at(1).toElement();
    if(!check(first.attribute(QStringLiteral("id"))==QStringLiteral("1")&&first.text()==QString::fromUtf8("Alpha & β"),"first exact"))return 4;
    if(!check(second.attribute(QStringLiteral("id"))==QStringLiteral("2")&&second.firstChildElement(QStringLiteral("value")).text()==QStringLiteral("17"),"second exact"))return 5;
    second.firstChildElement(QStringLiteral("value")).firstChild().setNodeValue(QStringLiteral("23"));
    auto third=doc.createElement(QStringLiteral("entry"));
    third.setAttribute(QStringLiteral("id"),QStringLiteral("3"));
    third.appendChild(doc.createTextNode(QStringLiteral("A < B")));
    root.appendChild(third);
    const QByteArray expected("<ledger><entry id=\"1\">Alpha &amp; β</entry><entry id=\"2\"><value>23</value></entry><entry id=\"3\">A &lt; B</entry></ledger>");
    const QByteArray serialized=doc.toByteArray(-1);
    if(!check(serialized==expected,"exact serialized bytes")){qCritical("%s",serialized.constData());return 6;}
    QDomDocument roundtrip;
    if(!check(bool(roundtrip.setContent(serialized))&&roundtrip.documentElement().elementsByTagName(QStringLiteral("entry")).size()==3&&roundtrip.documentElement().lastChildElement().text()==QStringLiteral("A < B"),"roundtrip"))return 7;
    qInfo("[QT-XML] PASS generated DOM parse, UTF8, exact mutation and serialization, roundtrip");
    return 0;
}
}

namespace sql_fixture {
static bool check(bool result,const char *label,const QSqlError &error={})
{
    if(!result)qCritical("[QT-SQL] FAIL %s: %s",label,qPrintable(error.text()));
    return result;
}
int run()
{
    if(!check(QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE")),"driver"))return 2;
    const auto connection=QStringLiteral("native-memory");
    {
        auto db=QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),connection);
        db.setDatabaseName(QStringLiteral(":memory:"));
        if(!check(db.open(),"open memory",db.lastError()))return 3;
        QSqlQuery q(db);
        if(!check(q.exec(QStringLiteral("SELECT sqlite_version()")) && q.next() && q.value(0).toString()==QStringLiteral("3.55.0"),"version",q.lastError()))return 4;
        if(!check(q.exec(QStringLiteral("CREATE TABLE witnessed(id INTEGER PRIMARY KEY, label TEXT, payload BLOB)")),"create",q.lastError()))return 5;
        if(!check(db.transaction(),"begin",db.lastError()))return 6;
        if(!check(q.prepare(QStringLiteral("INSERT INTO witnessed VALUES(?, ?, ?)")),"prepare",q.lastError()))return 7;
        QByteArray payload=QByteArray::fromHex("00414200ff809a");
        q.addBindValue(1);q.addBindValue(QString::fromUtf8("native-β"));q.addBindValue(payload);
        if(!check(q.exec(),"bind-and-insert",q.lastError()))return 8;
        q.bindValue(0,2);q.bindValue(1,QStringLiteral("second"));q.bindValue(2,QByteArray("two"));
        if(!check(q.exec()&&db.commit(),"commit",db.lastError()))return 9;
        if(!check(db.transaction()&&q.exec(QStringLiteral("INSERT INTO witnessed VALUES(3,'rollback',X'00')"))&&db.rollback(),"rollback",db.lastError()))return 10;
        if(!check(q.exec(QStringLiteral("SELECT id,label,payload FROM witnessed ORDER BY id"))&&q.next(),"select",q.lastError()))return 11;
        if(!check(q.value(0).toInt()==1&&q.value(1).toString()==QString::fromUtf8("native-β")&&q.value(2).toByteArray()==payload,"exact first row"))return 12;
        if(!check(q.next()&&q.value(0).toInt()==2&&q.value(1).toString()==QStringLiteral("second")&&q.value(2).toByteArray()==QByteArray("two")&&!q.next(),"exact second and EOF"))return 13;
        if(!check(q.exec(QStringLiteral("PRAGMA integrity_check"))&&q.next()&&q.value(0).toString()==QStringLiteral("ok"),"integrity",q.lastError()))return 14;
        q.finish();
        {
            QSqlQueryModel model;model.setQuery(QStringLiteral("SELECT id, label FROM witnessed ORDER BY id"),db);
            if(!check(!model.lastError().isValid()&&model.rowCount()==2&&model.columnCount()==2&&model.data(model.index(1,1)).toString()==QStringLiteral("second"),"QtSql model",model.lastError()))return 15;
        }
        db.close();if(!check(!db.isOpen(),"close"))return 16;
    }
    QSqlDatabase::removeDatabase(connection);
    if(!check(!QSqlDatabase::contains(connection),"remove connection"))return 17;
    qInfo("[QT-SQL] PASS QSQLITE 3.55.0 memory, prepared binds, commit, rollback, exact UTF8/blob, integrity, model, close");
    return 0;
}
}

int main(int argc,char **argv) {
    const pthread_t initial=pthread_self();
    if(!check_stack("before"))return 1;
    QCoreApplication app(argc,argv);
    if(!QThread::isMainThread()||!pthread_equal(initial,pthread_self()))return 2;
    if(int e=xml_fixture::run())return e;
    if(int e=sql_fixture::run())return e;
    if(!QThread::isMainThread()||!pthread_equal(initial,pthread_self())||!check_stack("after"))return 3;
    qInfo("[QT-DATA-STRICT] both module fixtures passed on the ordinary initial main thread");
    return 0;
}
