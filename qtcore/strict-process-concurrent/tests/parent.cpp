#include <QtCore/QCoreApplication>
#include <QtCore/QProcess>
#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtCore/QProcessEnvironment>
namespace {
class Test final : public QObject {
public:
    Test(){
        QTimer::singleShot(0,this,[this]{streams();});
        QTimer::singleShot(60000,this,[this]{fail("timeout");});
    }
private:
    QProcess *process=nullptr;
    QByteArray out,err;
    int startCount=0,outSignals=0,errSignals=0,written=0,finishCount=0;
    bool failed=false;
    void fail(const char *why){
        if(failed)return;failed=true;
        qCritical("[QPROCESS-NATIVE] FAIL %s",why);
        QCoreApplication::exit(5);
    }
    static bool exact(const QByteArray &v,int n,int seed) {
        if(v.size()!=n)return false;
        for(int i=0;i<n;++i)if(v[i]!=char('A'+(i+seed)%26))return false;
        return true;
    }
    QProcess *newProcess(){
        auto *p=new QProcess(this);QProcessEnvironment env;
        env.insert(QStringLiteral("DUNIT_QPROCESS_FIXTURE"),QStringLiteral("ready"));
        p->setProcessEnvironment(env);return p;
    }
    void streams(){
        process=newProcess();
        connect(process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError){fail("ordinary stream error");});
        connect(process,&QProcess::started,this,[this]{
            ++startCount;
            if(process->processId()<=0||process->state()!=QProcess::Running||
               process->write("native-input\n",13)!=13){fail("started or input");return;}
            process->closeWriteChannel();
        });
        connect(process,&QProcess::bytesWritten,this,[this](qint64 n){written+=int(n);});
        connect(process,&QProcess::readyReadStandardOutput,this,[this]{++outSignals;out+=process->readAllStandardOutput();});
        connect(process,&QProcess::readyReadStandardError,this,[this]{++errSignals;err+=process->readAllStandardError();});
        connect(process,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](int code,QProcess::ExitStatus status){
            ++finishCount;
            out+=process->readAllStandardOutput();err+=process->readAllStandardError();
            if(startCount!=1||finishCount!=1||written!=13||outSignals<1||errSignals<1||
               code!=23||status!=QProcess::NormalExit||process->state()!=QProcess::NotRunning||
               process->processId()!=0||!exact(out,70001,3)||!exact(err,66003,11)){fail("stream outputs or status");return;}
            qInfo("[QPROCESS-NATIVE] stream PASS stdout=%lld stderr=%lld signals=%d,%d written=%d exit=%d",
                  (long long)out.size(),(long long)err.size(),outSignals,errSignals,written,code);
            process->deleteLater();QTimer::singleShot(0,this,[this]{immediate();});
        });
        process->start(QStringLiteral("/app/qprocess_child"),{QStringLiteral("literal-child")});
    }
    void immediate(){
        process=newProcess();startCount=0;finishCount=0;
        connect(process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError){fail("immediate error");});
        connect(process,&QProcess::started,this,[this]{++startCount;process->closeWriteChannel();});
        connect(process,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](int code,QProcess::ExitStatus st){
            ++finishCount;
            const int expected=finishCount==1?7:finishCount==2?0:255;
            const QByteArray expectedOut=finishCount==1?"immediate-out":"wide-out";
            const QByteArray expectedErr=finishCount==1?"immediate-err":"wide-err";
            if(startCount!=finishCount||finishCount>3||code!=expected||st!=QProcess::NormalExit||
               process->state()!=QProcess::NotRunning||process->processId()!=0||
               process->readAllStandardOutput()!=expectedOut||process->readAllStandardError()!=expectedErr){
                fail("immediate/restart output/status");return;
            }
            if(finishCount==1){
                qInfo("[QPROCESS-NATIVE] immediate PASS output exact exit=7");
                process->start(QStringLiteral("/app/qprocess_child"),{QStringLiteral("wide-positive")});
            } else if(finishCount==2){
                qInfo("[QPROCESS-NATIVE] restart positive PASS wide exit=256 POSIX exit=0");
                process->start(QStringLiteral("/app/qprocess_child"),{QStringLiteral("wide-negative")});
            } else {
                qInfo("[QPROCESS-NATIVE] restart negative PASS wide exit=-1 POSIX exit=255");
                process->deleteLater();QTimer::singleShot(0,this,[this]{missing();});
            }
        });
        process->start(QStringLiteral("/app/qprocess_child"),{QStringLiteral("immediate-child")});
    }
    void missing(){
        process=newProcess();
        connect(process,&QProcess::started,this,[this]{fail("missing executable started");});
        connect(process,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](int,QProcess::ExitStatus){fail("missing executable finished");});
        connect(process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
            if(e!=QProcess::FailedToStart||process->state()!=QProcess::NotRunning||process->processId()!=0){fail("missing executable state");return;}
            qInfo("[QPROCESS-NATIVE] missing PASS actual FailedToStart");
            process->deleteLater();QTimer::singleShot(0,this,[this]{blocking();});
        });
        process->start(QStringLiteral("/app/qprocess_known_absent"));
    }
    void blocking(){
        process=newProcess();
        process->start(QStringLiteral("/app/qprocess_child"),{QStringLiteral("literal-child")});
        if(!process->waitForStarted(2000)||process->waitForFinished(40)||
           process->error()!=QProcess::Timedout||process->state()!=QProcess::Running||
           process->write("native-input\n",13)!=13){fail("blocking timeout or startup");return;}
        process->closeWriteChannel();
        if(!process->waitForFinished(20000)||process->exitCode()!=23||
           process->exitStatus()!=QProcess::NormalExit||
           !exact(process->readAllStandardOutput(),70001,3)||
           !exact(process->readAllStandardError(),66003,11)){
            fail("blocking drain/status");return;
        }
        qInfo("[QPROCESS-NATIVE] blocking PASS actual timeout and complete outputs");
        process->deleteLater();QTimer::singleShot(0,this,[this]{unsupported();});
    }
    void unsupported(){
        process=newProcess();process->setProgram(QStringLiteral("/app/qprocess_child"));
        process->setArguments({QStringLiteral("immediate-child")});
        qint64 pid=-2;
        if(process->startDetached(&pid)||pid!=-1||process->error()!=QProcess::FailedToStart){fail("detached refusal");return;}
        qInfo("[QPROCESS-NATIVE] detached unsupported PASS");
        process->deleteLater();
        qInfo("[QPROCESS-NATIVE] PASS managed local QProcess");
        QCoreApplication::exit(0);
    }
};
}
int main(int argc,char **argv){QCoreApplication app(argc,argv);Test test;return app.exec();}
