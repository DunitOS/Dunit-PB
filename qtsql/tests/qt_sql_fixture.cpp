#include <QtCore/QCoreApplication>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>
#include <QtSql/QSqlQueryModel>
Q_IMPORT_PLUGIN(QSQLiteDriverPlugin)
static bool check(bool result,const char *label,const QSqlError &error={})
{
    if(!result)qCritical("[QT-SQL] FAIL %s: %s",label,qPrintable(error.text()));
    return result;
}
int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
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
