#pragma once
#include <QtWidgets/QWidget>
class QPushButton;
class QLabel;
class Panel final : public QWidget
{
    Q_OBJECT
public:
    explicit Panel(QWidget *parent=nullptr);
    bool qualified() const noexcept { return clicked_; }
protected:
    void closeEvent(QCloseEvent*) override;
private slots:
    void activate();
private:
    QString resource_;
    bool clicked_=false;
    QLabel *label_=nullptr;
    QPushButton *button_=nullptr;
};
