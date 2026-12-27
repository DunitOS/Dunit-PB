#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QWindow>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QStyleFactory>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QLabel>
#include <unistd.h>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)

struct Shared { int opened=0,accepted=0,bClick=0; bool aClosed=false; };
static unsigned long long nativeId(QWindow *w){return w?static_cast<unsigned long long>(w->winId()):0;}
class Host final:public QWidget
{
public:
    Host(char name,Shared &state):name_(name),state_(state)
    {
        resize(480,320);setWindowTitle(QString(QLatin1Char(name)));
        setAutoFillBackground(true);setBackground(name=='A'?QColor(225,82,44):QColor(25,143,188));
        if(name=='A') {
            auto *windowModal=new QPushButton(QStringLiteral("Open window modal"),this);
            auto *appModal=new QPushButton(QStringLiteral("Open app modal"),this);
            windowModal->setGeometry(24,32,220,48);appModal->setGeometry(24,92,220,48);
            connect(windowModal,&QPushButton::clicked,this,[this]{showDialog(Qt::WindowModal);});
            connect(appModal,&QPushButton::clicked,this,[this]{showDialog(Qt::ApplicationModal);});
        } else {
            auto *button=new QPushButton(QStringLiteral("B: test ordinary input"),this);
            button->setGeometry(24,32,220,48);
            connect(button,&QPushButton::clicked,this,[this]{
                ++state_.bClick;
                qInfo("[QT-MODAL] B ordinary click=%d",state_.bClick);
                setBackground(state_.bClick%2?QColor(132,232,114):QColor(25,143,188));
            });
        }
        auto *timer=new QTimer(this);
        connect(timer,&QTimer::timeout,this,[this]{
            if (isVisible() && windowHandle() && nativeId(windowHandle())) {
                const auto r=windowHandle()->geometry();
                if (r.topLeft()!=QPoint() && r!=last_) {
                    last_=r;qInfo("[QT-MODAL] root %c id=%llu %d %d %d %d",name_,nativeId(windowHandle()),r.x(),r.y(),r.width(),r.height());
                }
            }
        });
        timer->start(100);
    }
protected:
    void closeEvent(QCloseEvent *e) override
    {
        if (name_=='A')state_.aClosed=true;
        else {
            if(!state_.aClosed||state_.opened!=2||state_.accepted!=2||state_.bClick!=2) {
                qCritical("[QT-MODAL] FAIL state %d/%d/%d",state_.opened,state_.accepted,state_.bClick);
                QCoreApplication::exit(6);
            } else qInfo("[QT-MODAL] OK modal scope, cancellation and parent recovery");
        }
        QWidget::closeEvent(e);
    }
private:
    void setBackground(QColor color){QPalette p;p.setColor(QPalette::Window,color);setPalette(p);}
    void showDialog(Qt::WindowModality modality)
    {
        QDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("Actual native Qt modal"));
        dialog.setWindowModality(modality);dialog.resize(300,160);
        auto *layout=new QVBoxLayout(&dialog);
        layout->addWidget(new QLabel(QStringLiteral("Modal scope witness"),&dialog));
        auto *box=new QDialogButtonBox(QDialogButtonBox::Cancel,&dialog);
        layout->addWidget(box);
        connect(box,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        const int run=++state_.opened;
        qInfo("[QT-MODAL] opening run=%d mode=%d parent=%llu",run,int(modality),nativeId(windowHandle()));
        QTimer timer;
        connect(&timer,&QTimer::timeout,&dialog,[&,run]{
            if(dialog.isVisible() && dialog.windowHandle() && nativeId(dialog.windowHandle())) {
                const auto r=dialog.windowHandle()->geometry();
                if(r.topLeft()==QPoint())return;
                const auto c=box->button(QDialogButtonBox::Cancel)->mapTo(&dialog,box->button(QDialogButtonBox::Cancel)->rect().center());
                qInfo("[QT-MODAL] dialog run=%d id=%llu %d %d %d %d cancel=%d,%d",run,nativeId(dialog.windowHandle()),r.x(),r.y(),r.width(),r.height(),c.x(),c.y());
                timer.stop();
            }
        });
        timer.start(100);
        const int result=dialog.exec();
        if(result!=QDialog::Rejected){qCritical("[QT-MODAL] FAIL non-cancel result");QCoreApplication::exit(5);return;}
        ++state_.accepted;
        qInfo("[QT-MODAL] canceled run=%d Bclicks=%d",run,state_.bClick);
    }
    char name_;
    Shared &state_;
    QRect last_;
};
int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    if(app.platformName()!=QStringLiteral("dunit"))return 2;
    qInfo("[QT-MODAL] native QtWidgets pid=%ld",long(getpid()));
    Shared state;Host a('A',state),b('B',state);a.show();b.show();
    QTimer::singleShot(120000,&app,[]{qCritical("[QT-MODAL] FAIL timeout");QCoreApplication::exit(7);});
    return app.exec();
}
