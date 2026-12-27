#include <QtCore/QCoreApplication>
#include <QtCore/QElapsedTimer>
#include <QtCore/QTimer>
#include <QtCore/QDebug>
#include <QtNetwork/QTcpSocket>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkRequest>
#include <QtNetwork/QNetworkReply>
#include <dunit/posix-sockets.h>
#include <dunit/syscall.h>
#include <unistd.h>
#include <poll.h>
#include <cerrno>
#include <cstdlib>
#include <cstdint>

static uint32_t receiveGrant()
{
    const char *env = getenv("DUNIT_NET_SUPERVISOR");
    char *end=nullptr;
    unsigned long sup=env ? strtoul(env,&end,10) : 0;
    if(!sup || sup>UINT32_MAX || !end || *end) return 0;
    QElapsedTimer clock; clock.start();
    while(clock.elapsed()<25000) {
        uint8_t bytes[256]; uint32_t sender=0,attachment=0;
        long len=syscall(SYS_IPC_RECEIVE_HANDLE,(long)bytes,(long)sizeof bytes,
                         (long)&sender,(long)&attachment,0L,0L);
        if(len<0 && errno==EAGAIN) {poll(nullptr,0,20);continue;}
        if(len<0) return 0;
        if(attachment && syscall(SYS_HANDLE_CLOSE,(long)attachment,0L,0L,0L,0L,0L)!=0) return 0;
        if(sender==sup && !attachment && len==4)
            return uint32_t(bytes[0])|(uint32_t(bytes[1])<<8)|(uint32_t(bytes[2])<<16)|(uint32_t(bytes[3])<<24);
    }
    return 0;
}
static constexpr auto tcpReply="HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: 21\r\n\r\nqt-native-tcp-fixture";
int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    const auto grant=receiveGrant();
    if(!grant || dunit_socket_use_grant(grant)!=0){qCritical("[QT-NET] FAIL grant");return 2;}
    {
        QTcpSocket tcp;
        tcp.connectToHost(QHostAddress(QStringLiteral("192.0.2.2")),80);
        if(!tcp.waitForConnected(10000)){qCritical("[QT-NET] FAIL TCP connect %s",qPrintable(tcp.errorString()));return 3;}
        const QByteArray req="GET /qt-tcp HTTP/1.1\r\nHost: 192.0.2.2\r\nConnection: close\r\n\r\n";
        if(tcp.write(req)!=req.size()){qCritical("[QT-NET] FAIL TCP write");return 4;}
        if(tcp.bytesToWrite() && !tcp.waitForBytesWritten(10000)){qCritical("[QT-NET] FAIL TCP flush");return 5;}
        QByteArray result;
        QElapsedTimer clock;clock.start();
        while(clock.elapsed()<15000 && result.size()<qsizetype(sizeof("HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: 21\r\n\r\nqt-native-tcp-fixture")-1)){
            result+=tcp.readAll();
            if(tcp.state()==QAbstractSocket::UnconnectedState)break;
            if(!tcp.bytesAvailable()&&!tcp.waitForReadyRead(2000)&&tcp.state()==QAbstractSocket::UnconnectedState)break;
        }
        result+=tcp.readAll();
        if(result!=QByteArray(tcpReply)){qCritical("[QT-NET] FAIL TCP bytes size=%lld",static_cast<long long>(result.size()));return 6;}
        tcp.disconnectFromHost(); qInfo("[QT-NET] exact numeric IPv4 QTcpSocket HTTP response");
    }
    QNetworkAccessManager manager;
    QNetworkRequest request(QUrl(QStringLiteral("http://192.0.2.2/qt-http")));
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute,false);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
    request.setRawHeader("Accept-Encoding","identity");
    auto *reply=manager.get(request);
    QObject::connect(reply,&QNetworkReply::finished,&app,[&]{
        const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto body=reply->readAll();
        if(reply->error()!=QNetworkReply::NoError||status!=200||body!="qt-native-http-fixture"){
            qCritical("[QT-NET] FAIL HTTP status=%d err=%d %s",status,int(reply->error()),qPrintable(reply->errorString()));app.exit(7);return;
        }
        qInfo("[QT-NET] PASS exact QNetworkAccessManager HTTP/1.1 response");app.quit();
    });
    QTimer::singleShot(20000,&app,[&]{qCritical("[QT-NET] FAIL timeout");reply->abort();app.exit(8);});
    return app.exec();
}
