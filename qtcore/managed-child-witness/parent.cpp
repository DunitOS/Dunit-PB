// Ordinary native managed-child bridge witness. No Qt QProcess API changes.
#include <QtCore/QDebug>
#include <QtCore/QTimer>
#include <QtCore/QSocketNotifier>
#include <QtCore/QThread>
#include <QtCore/QtPlugin>
#include <QtGui/QWindow>
#include <QtGui/QCloseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QWidget>
#include <QtWidgets/QStyleFactory>
#include <dunit/syscall.h>
#include <spawn.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>
#include <unistd.h>
#include <cerrno>
#include <cstdint>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
namespace {
// Values/layout of the existing Dunit Rust abi/wait-set crate, fixture-local
// typed record; syscall IDs come from the generated installed native header.
constexpr uint32_t processKind=4, exitedEvent=32, ctlAdd=1, cloexec=1;
constexpr uint64_t tag=0x516d;
struct WaitEvent {uint64_t token;uint32_t events,reserved;uint64_t data;};
static_assert(sizeof(WaitEvent)==24 && alignof(WaitEvent)==8);
constexpr size_t expectedOut=70001,expectedErr=66003;
constexpr char input[]="native-input\n";
unsigned char byteAt(size_t index,unsigned seed){return static_cast<unsigned char>('A'+(index+seed)%26);}
void closeFd(int &fd){if(fd>=0){close(fd);fd=-1;}}
bool nonblock(int fd){int old=fcntl(fd,F_GETFL);return old>=0&&fcntl(fd,F_SETFL,old|O_NONBLOCK)==0;}
class Parent final:public QWidget {
public:
    Parent(){resize(480,220);setWindowTitle(QStringLiteral("Native managed child bridge"));
        status_=new QLabel(QStringLiteral("Ready: fixed native child"),this);status_->setGeometry(24,18,430,48);
        auto *button=new QPushButton(QStringLiteral("Run fixed child"),this);button->setGeometry(24,90,240,45);
        connect(button,&QPushButton::clicked,this,[this,button]{button->setEnabled(false);begin();});
        auto *timer=new QTimer(this);connect(timer,&QTimer::timeout,this,[this,timer]{if(windowHandle()&&windowHandle()->geometry().topLeft()!=QPoint()){auto r=windowHandle()->geometry();qInfo("[PROC-BRIDGE] root %d %d %d %d",r.x(),r.y(),r.width(),r.height());timer->stop();}});timer->start(100);
        QTimer::singleShot(90000,this,[this]{if(!complete_)fail("timeout");});
    }
    ~Parent() override {cleanup();}
protected:
    void closeEvent(QCloseEvent *e) override{if(!complete_){fail("close before completion");e->ignore();return;}qInfo("[PROC-BRIDGE] clean window close");QWidget::closeEvent(e);}
private:
    void cleanup(){
        for(auto *n:{outNotifier_,errNotifier_,deathNotifier_})if(n)n->setEnabled(false);
        for(int *pair:{stdin_,stdout_,stderr_}){closeFd(pair[0]);closeFd(pair[1]);}
        closeFd(death_);
        if(pid_>0&&!reaped_){int status=0;pid_t r=waitpid(pid_,&status,WNOHANG);if(r==0){::kill(pid_,SIGKILL);for(int i=0;i<100&&r==0;++i){QThread::msleep(10);r=waitpid(pid_,&status,WNOHANG);}}if(r==pid_)reaped_=true;else qCritical("[PROC-BRIDGE] FAIL cleanup child reap not confirmed");}
    }
    void fail(const char *why){if(failed_)return;failed_=true;qCritical("[PROC-BRIDGE] FAIL %s errno=%d",why,errno);cleanup();QCoreApplication::exit(5);}
    void begin(){
        if(pipe2(stdin_,O_CLOEXEC)||pipe2(stdout_,O_CLOEXEC)||pipe2(stderr_,O_CLOEXEC)){fail("private pipes");return;}
        for(int *pair:{stdin_,stdout_,stderr_})if(pair[0]<=2||pair[1]<=2){fail("private descriptor collision");return;}
        if(!nonblock(stdin_[1])||!nonblock(stdout_[0])||!nonblock(stderr_[0])){fail("parent nonblocking flags");return;}
        posix_spawn_file_actions_t fa{};int rc=posix_spawn_file_actions_init(&fa);if(rc){errno=rc;fail("spawn action init");return;}
        auto addClose=[&](int fd){if(!rc)rc=posix_spawn_file_actions_addclose(&fa,fd);};
        auto addDup=[&](int src,int dst){if(!rc)rc=posix_spawn_file_actions_adddup2(&fa,src,dst);};
        addClose(stdin_[1]);addClose(stdout_[0]);addClose(stderr_[0]);addDup(stdin_[0],0);addDup(stdout_[1],1);addDup(stderr_[1],2);addClose(stdin_[0]);addClose(stdout_[1]);addClose(stderr_[1]);
        char path[]="/app/qprocess_child", literal[]="literal-child", env[]="DUNIT_QPROCESS_FIXTURE=ready";
        char *argv[]={path,literal,nullptr};char *envp[]={env,nullptr};
        if(!rc)rc=posix_spawn(&pid_,path,&fa,nullptr,argv,envp);
        int destroy=posix_spawn_file_actions_destroy(&fa);
        if(rc||destroy||pid_<=0||pid_==getpid()){errno=rc?rc:destroy;fail("literal child spawn");return;}
        qInfo("[PROC-BRIDGE] actual child pid=%d",pid_);
        closeFd(stdin_[0]);closeFd(stdout_[1]);closeFd(stderr_[1]);
        long fd=syscall(SYS_WAIT_SET_CREATE,cloexec);if(fd<0||fd>INT32_MAX){fail("native death wait descriptor");return;}death_=int(fd);
        if(syscall(SYS_WAIT_SET_CTL,death_,ctlAdd,processKind,static_cast<uint64_t>(pid_),exitedEvent,tag)!=0){fail("own child process registration");return;}
        int st=0;pid_t initial=waitpid(pid_,&st,WNOHANG);if(initial!=0){if(initial==pid_)reaped_=true;fail("unexpected child exit before stdin");return;}
        outNotifier_=new QSocketNotifier(stdout_[0],QSocketNotifier::Read,this);errNotifier_=new QSocketNotifier(stderr_[0],QSocketNotifier::Read,this);deathNotifier_=new QSocketNotifier(death_,QSocketNotifier::Read,this);
        connect(outNotifier_,&QSocketNotifier::activated,this,[this]{++outActivations_;drain(stdout_[0],outNotifier_,outBytes_,expectedOut,3,outEof_);maybeComplete();});
        connect(errNotifier_,&QSocketNotifier::activated,this,[this]{++errActivations_;drain(stderr_[0],errNotifier_,errBytes_,expectedErr,11,errEof_);maybeComplete();});
        connect(deathNotifier_,&QSocketNotifier::activated,this,[this]{onDeath();});
        // Child waits for EOF before writing. Fixed 13-byte input is atomic
        // within our private empty pipe; refuse any short/error result.
        ssize_t n=write(stdin_[1],input,sizeof(input)-1);if(n!=ssize_t(sizeof(input)-1)){fail("exact stdin bytes");return;}closeFd(stdin_[1]);
        qInfo("[PROC-BRIDGE] stdin exact bytes=%lld EOF sent",static_cast<long long>(n));
    }
    void drain(int &fd,QSocketNotifier *notifier,size_t &count,size_t limit,unsigned seed,bool &eof){
        if(failed_||fd<0)return;
        char block[4096];for(int chunks=0;chunks<4;++chunks){
            ssize_t n=read(fd,block,sizeof(block));
            if(n<0&&errno==EINTR)continue;
            if(n<0&&errno==EAGAIN)return;
            if(n<0){fail("ordinary pipe read");return;}
            if(!n){notifier->setEnabled(false);closeFd(fd);eof=true;qInfo("[PROC-BRIDGE] actual EOF bytes=%lld",static_cast<long long>(count));return;}
            if(size_t(n)>limit-count){fail("output bound");return;}
            for(ssize_t i=0;i<n;++i)if(static_cast<unsigned char>(block[i])!=byteAt(count+size_t(i),seed)){fail("output byte oracle");return;}
            count+=size_t(n);
        }
    }
    void onDeath(){
        if(failed_||reaped_)return;
        WaitEvent ev{};long n=syscall(SYS_WAIT_SET_POLL,death_,&ev,1,0,0,0);
        if(n==0)return; // ready hint alone is not a process result.
        if(n!=1||ev.token!=tag||ev.events!=exitedEvent||ev.reserved||ev.data!=23){fail("actual native EXITED record");return;}
        int st=0;pid_t result=waitpid(pid_,&st,WNOHANG);if(result==pid_)reaped_=true;
        if(!reaped_||!WIFEXITED(st)||WEXITSTATUS(st)!=23){fail("exact owned reap");return;}
        deathNotifier_->setEnabled(false);closeFd(death_);
        qInfo("[PROC-BRIDGE] actual Qt death notifier and exact owned reap pid=%d code=%d",result,WEXITSTATUS(st));
        drain(stdout_[0],outNotifier_,outBytes_,expectedOut,3,outEof_);drain(stderr_[0],errNotifier_,errBytes_,expectedErr,11,errEof_);maybeComplete();
    }
    void maybeComplete(){
        if(failed_||complete_||!reaped_||!outEof_||!errEof_)return;
        if(outBytes_!=expectedOut||errBytes_!=expectedErr||outActivations_==0||errActivations_==0){fail("exact outputs or Qt notifier evidence");return;}
        complete_=true;status_->setText(QStringLiteral("Both streams exact; child 23 reaped"));
        qInfo("[PROC-BRIDGE] PASS stdout=%lld stderr=%lld read-notifiers=%d,%d child=23",static_cast<long long>(outBytes_),static_cast<long long>(errBytes_),outActivations_,errActivations_);
    }
    int stdin_[2]={-1,-1},stdout_[2]={-1,-1},stderr_[2]={-1,-1},death_=-1;pid_t pid_=-1;
    QSocketNotifier *outNotifier_=nullptr,*errNotifier_=nullptr,*deathNotifier_=nullptr;QLabel *status_=nullptr;
    size_t outBytes_=0,errBytes_=0;int outActivations_=0,errActivations_=0;bool outEof_=false,errEof_=false,reaped_=false,complete_=false,failed_=false;
};
}
int main(int argc,char **argv){QApplication app(argc,argv);app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));if(app.platformName()!=QStringLiteral("dunit"))return 2;Parent parent;parent.show();return app.exec();}
