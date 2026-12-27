#include <QtCore/QCoreApplication>
#include <QtCore/QDebug>
#include <QtCore/QElapsedTimer>
#include <QtCore/QFuture>
#include <QtCore/QList>
#include <QtCore/QPromise>
#include <QtCore/QSet>
#include <QtCore/QThread>
#include <QtCore/QThreadPool>
struct Item { int index; int value; Qt::HANDLE worker; };
static bool check(bool result,const char *label)
{
    if(!result)qCritical("[QT-POOL] FAIL %s",label);
    return result;
}
int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    QThreadPool pool;pool.setMaxThreadCount(2);
    const auto main=QThread::currentThreadId();
    QList<QFuture<Item>> futures;
    for(int n=1;n<=64;n++){
        QPromise<Item> promise;
        promise.start();
        futures.append(promise.future());
        pool.start([p=std::move(promise),n]() mutable {
            QThread::msleep(5);
            if(!p.addResult(Item{n,n*n+3,QThread::currentThreadId()}))
                qCritical("[QT-POOL] FAIL promise result");
            p.finish();
        });
    }
    QElapsedTimer clock;clock.start();
    while(clock.elapsed()<15000){
        bool finished=true;
        for(const auto &f:futures)finished&=f.isFinished();
        if(finished)break;
        QThread::msleep(2);
    }
    QSet<Qt::HANDLE> workers;int sum=0;
    for(int i=0;i<64;i++){
        auto &f=futures[i];
        if(!check(f.isFinished()&&!f.isCanceled()&&f.resultCount()==1,"future completed"))return 2;
        const auto result=f.result();
        if(!check(result.index==i+1&&result.value==(i+1)*(i+1)+3,"ordered exact future result"))return 3;
        if(!check(result.worker!=main,"worker != main"))return 4;
        workers.insert(result.worker);sum+=result.value;
    }
    if(!check(sum==89632,"independent total"))return 5;
    if(!check(workers.size()==2,"two distinct real workers"))return 6;
    if(!check(pool.waitForDone(10000)&&pool.activeThreadCount()==0,"clean pool join"))return 7;
    qInfo("[QT-POOL] PASS 64 real QThreadPool tasks, two distinct workers, QPromise/QFuture ordered results sum=89632, pool joined");
    return 0;
}
