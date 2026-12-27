#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtCore/QtPlugin>
#include <QtGui/QWindow>
#include <QtGui/QWheelEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QContextMenuEvent>
#include <QtGui/QShortcut>
#include <QtWidgets/QApplication>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QStyleFactory>
Q_IMPORT_PLUGIN(QDunitIntegrationPlugin)
namespace {
class InputList final : public QListWidget
{
public:
    InputList() {
        setWindowTitle(QStringLiteral("Qt Widgets physical input"));resize(480,360);
        setVerticalScrollMode(QAbstractItemView::ScrollPerItem);
        setSelectionMode(QAbstractItemView::ExtendedSelection);
        for(int i=0;i<100;++i)addItem(QStringLiteral("Native list row %1").arg(i,3,10,QLatin1Char('0')));
        auto *shortcut=new QShortcut(QKeySequence(Qt::CTRL|Qt::Key_L),this);
        connect(shortcut,&QShortcut::activated,this,[this]{shortcut_=true;qInfo("[QT-INPUT] Ctrl+L activated");});
        auto *timer=new QTimer(this);connect(timer,&QTimer::timeout,this,[this]{
            if(windowHandle()&&windowHandle()->geometry().topLeft()!=QPoint()&&lastRoot_!=windowHandle()->geometry()){
                lastRoot_=windowHandle()->geometry();qInfo("[QT-INPUT] root %d %d %d %d",lastRoot_.x(),lastRoot_.y(),lastRoot_.width(),lastRoot_.height());
            }
            if(menu_&&menu_->isVisible()&&menu_->windowHandle()) {
                const QRect r=menu_->windowHandle()->geometry(),a=menu_->actionGeometry(menu_->actions().first());
                if(menuRect_!=r&&r.topLeft()!=QPoint()) {menuRect_=r;qInfo("[QT-INPUT] menu %d %d %d %d action %d %d",r.x(),r.y(),r.width(),r.height(),a.center().x(),a.center().y());}
            }
        });timer->start(100);
    }
protected:
    void wheelEvent(QWheelEvent *e) override {
        const int before=verticalScrollBar()->value();QListWidget::wheelEvent(e);const int after=verticalScrollBar()->value();
        const int angle=e->angleDelta().y();qInfo("[QT-INPUT] wheel angle=%d before=%d after=%d mods=%u inverted=%d",angle,before,after,unsigned(e->modifiers().toInt()),int(e->inverted()));
        if(e->angleDelta()==QPoint(0,-120)&&after>before&&!e->inverted())down_=true;
        if(e->angleDelta()==QPoint(0,120)&&after<before&&down_&&!e->inverted())up_=true;
    }
    void mousePressEvent(QMouseEvent *e) override {
        QListWidget::mousePressEvent(e);
        if(e->button()==Qt::LeftButton && (e->modifiers()&Qt::ShiftModifier) && selectedItems().size()>1) {
            shift_=true;qInfo("[QT-INPUT] Shift click selected=%lld",static_cast<long long>(selectedItems().size()));
        }
        if(e->button()==Qt::RightButton)qInfo("[QT-INPUT] right button press mods=%u",unsigned(e->modifiers().toInt()));
    }
    void contextMenuEvent(QContextMenuEvent *e) override {
        if(e->reason()!=QContextMenuEvent::Mouse)return;
        qInfo("[QT-INPUT] real mouse context menu");
        if(menu_)menu_->deleteLater();menu_=new QMenu(this);menuRect_=QRect();
        auto *a=menu_->addAction(QStringLiteral("Verify context action"));
        connect(a,&QAction::triggered,this,[this]{context_=true;qInfo("[QT-INPUT] context action triggered");});
        menu_->popup(e->globalPos());e->accept();
    }
    void closeEvent(QCloseEvent *e) override {
        if(down_&&up_&&shift_&&shortcut_&&context_)qInfo("[QT-INPUT] PASS all ordinary input checks");
        else{qCritical("[QT-INPUT] FAIL missing proof down=%d up=%d shift=%d shortcut=%d menu=%d",down_,up_,shift_,shortcut_,context_);QCoreApplication::exit(5);}
        QListWidget::closeEvent(e);
    }
private:
    bool down_=false,up_=false,shift_=false,shortcut_=false,context_=false;
    QRect lastRoot_,menuRect_;QMenu *menu_=nullptr;
};
}
int main(int argc,char **argv){QApplication app(argc,argv);app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));if(app.platformName()!=QStringLiteral("dunit"))return 2;InputList list;list.show();QTimer::singleShot(120000,&app,[]{qCritical("[QT-INPUT] FAIL timeout");QCoreApplication::exit(7);});return app.exec();}
