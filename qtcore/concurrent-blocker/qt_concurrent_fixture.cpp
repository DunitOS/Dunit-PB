#include <QtCore/QCoreApplication>
#include <QtCore/QDebug>
#include <QtCore/QElapsedTimer>
#include <QtCore/QFuture>
#include <QtCore/QList>
#include <QtCore/QSet>
#include <QtCore/QThread>
#include <QtCore/QThreadPool>
#include <QtConcurrent/QtConcurrentMap>
#include <QtConcurrent/QtConcurrentRun>
struct Item { int value; Qt::HANDLE worker; };
static bool check(bool result,const char *label)
{
    if(!result)qCritical("[QT-CONCURRENT] FAIL %s",label);
    return result;
}
template<class T> static bool wait(QFuture<T> &future)
{
    QElapsedTimer clock;clock.start();
    while(!future.isFinished()&&clock.elapsed()<12000)QThread::msleep(2);
    return future.isFinished()&&!future.isCanceled();
}
int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    QThreadPool pool;pool.setMaxThreadCount(2);
    const auto main=QThread::currentThreadId();
    QList<int> input;for(int i=1;i<=64;++i)input.append(i);
    auto mapped=QtConcurrent::mapped(&pool,input,[](int n)->Item{
        QThread::msleep(5);
        return {n*n+3,QThread::currentThreadId()};
    });
    if(!check(wait(mapped),"mapped completion"))return 2;
    const auto result=mapped.results();
    if(!check(result.size()==64,"mapped result count"))return 3;
    QSet<Qt::HANDLE> workers;
    for(int i=0;i<64;i++){
        if(!check(result.at(i).value==(i+1)*(i+1)+3,"mapped result order/value"))return 4;
        if(!check(result.at(i).worker!=main,"worker != main"))return 5;
        workers.insert(result.at(i).worker);
    }
    if(!check(workers.size()==2,"two distinct workers"))return 6;
    auto reduced=QtConcurrent::mappedReduced<QList<int>>(&pool,input,[](int n){return n*7-2;},
        [](QList<int> &values,int value){values.append(value);},QtConcurrent::OrderedReduce|QtConcurrent::SequentialReduce);
    if(!check(wait(reduced),"ordered reduce completion"))return 7;
    const auto values=reduced.result();
    if(!check(values.size()==64,"ordered reduce count"))return 8;
    int sum=0;
    for(int i=0;i<64;i++){
        if(!check(values.at(i)==(i+1)*7-2,"ordered reduce result"))return 9;
        sum+=values.at(i);
    }
    if(!check(sum==14432,"independent reduce total"))return 10;
    auto future=QtConcurrent::run(&pool,[]{return 120+31;});
    if(!check(wait(future)&&future.result()==151,"run exact"))return 11;
    if(!check(pool.waitForDone(10000)&&pool.activeThreadCount()==0,"clean pool join"))return 12;
    qInfo("[QT-CONCURRENT] PASS actual two native workers, 64 mapped and ordered-reduced values sum=14432, run=151, pool joined");
    return 0;
}
