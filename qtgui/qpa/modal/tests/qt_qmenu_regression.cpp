#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QWindow>
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QMenu>
#include <QtWidgets/QStyleFactory>
#include <QtGui/QAction>
#include <unistd.h>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)

class Root final:public QWidget
{
public:
    Root():menu_(this)
    {
        resize(480,320);setWindowTitle(QStringLiteral("Qt related witness"));
        setAutoFillBackground(true);QPalette palette;palette.setColor(QPalette::Window,QColor(225,82,44));
        setPalette(palette);
        auto *button=new QPushButton(QStringLiteral("Open actual Qt menu"),this);
        button->setGeometry(24,32,220,48);
        first_=new QAction(QStringLiteral("First action"),&menu_);
        second_=new QAction(QStringLiteral("Second action"),&menu_);
        menu_.addAction(first_);menu_.addAction(second_);
        menu_.setStyleSheet(QStringLiteral("QMenu { background-color: #198fbc; color: white; border: 0px; } QMenu::item { padding: 14px 28px; } QMenu::item:selected { background-color: #2f4560; }"));
        button->setMenu(&menu_);
        QObject::connect(&menu_,&QMenu::aboutToShow,this,[this]{
            ++opened_;triggeredThis_=false;
            qInfo("[QT-RELATED] opened count=%d parent=%llu",opened_,id(windowHandle()));
        });
        QObject::connect(&menu_,&QMenu::aboutToHide,this,[this]{
            ++hidden_;qInfo("[QT-RELATED] hidden count=%d action=%d",hidden_,int(triggeredThis_));
        });
        QObject::connect(first_,&QAction::triggered,this,[this]{
            ++triggered_;triggeredThis_=true;qInfo("[QT-RELATED] first action count=%d",triggered_);
            QPalette p=paletteFor(QColor(132,232,114));setPalette(p);
        });
        QObject::connect(second_,&QAction::triggered,this,[]{
            qCritical("[QT-RELATED] FAIL wrong action");QCoreApplication::exit(5);
        });
        QTimer *timer=new QTimer(this);
        QObject::connect(timer,&QTimer::timeout,this,[this]{
            if (isVisible() && windowHandle() && windowHandle()->winId() && windowHandle()->geometry().topLeft()!=QPoint()) {
                const auto r=windowHandle()->geometry();
                if (r!=lastParent_) {lastParent_=r;qInfo("[QT-RELATED] root id=%llu %d %d %d %d",id(windowHandle()),r.x(),r.y(),r.width(),r.height());}
            }
            if (menu_.isVisible() && menu_.windowHandle() && menu_.windowHandle()->winId()) {
                const auto r=menu_.windowHandle()->geometry();
                if (r!=lastPopup_ || loggedOpen_!=opened_) {
                    lastPopup_=r;loggedOpen_=opened_;
                    const auto a=menu_.actionGeometry(first_);
                    qInfo("[QT-RELATED] popup id=%llu %d %d %d %d first=%d,%d",id(menu_.windowHandle()),r.x(),r.y(),r.width(),r.height(),a.center().x(),a.center().y());
                }
            }
        });
        timer->start(100);
    }
protected:
    void closeEvent(QCloseEvent *e) override
    {
        if (opened_!=2 || hidden_!=2 || triggered_!=1) {
            qCritical("[QT-RELATED] FAIL root close state=%d/%d/%d",opened_,hidden_,triggered_);
            QCoreApplication::exit(6);
        } else qInfo("[QT-RELATED] OK scoped native menu action/dismiss and parent survival");
        QWidget::closeEvent(e);
    }
private:
    static unsigned long long id(QWindow *w){return w?static_cast<unsigned long long>(w->winId()):0;}
    static QPalette paletteFor(QColor color){QPalette p;p.setColor(QPalette::Window,color);return p;}
    QMenu menu_;
    QAction *first_=nullptr,*second_=nullptr;
    QRect lastParent_,lastPopup_;
    int opened_=0,hidden_=0,triggered_=0,loggedOpen_=0;bool triggeredThis_=false;
};
int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    if(app.platformName()!=QStringLiteral("dunit"))return 2;
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    qInfo("[QT-RELATED] native QtWidgets pid=%ld",long(getpid()));
    Root root;root.show();
    QTimer::singleShot(120000,&app,[]{qCritical("[QT-RELATED] FAIL timeout");QCoreApplication::exit(7);});
    return app.exec();
}
