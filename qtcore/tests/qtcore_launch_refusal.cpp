#include <QCoreApplication>
#include <cstdio>
int main(int argc, char **argv)
{
    std::puts("[QTCORE-LAUNCH] before application initialization");
    std::fflush(stdout);
    QCoreApplication app(argc, argv);
    std::puts("[QTCORE-LAUNCH] ERROR: unqualified launch accepted");
    return 1;
}
