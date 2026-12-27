#include <QtCore/QCoreApplication>
#include <QtCore/QDebug>
#include <QtXml/QDomDocument>
#include <QtXml/QDomElement>
static bool check(bool ok,const char *label)
{
    if(!ok)qCritical("[QT-XML] FAIL %s",label);
    return ok;
}
int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    QDomDocument doc;
    const QByteArray input("<ledger><entry id=\"1\">Alpha &amp; β</entry><entry id=\"2\"><value>17</value></entry></ledger>");
    if(!check(bool(doc.setContent(input)),"parse"))return 2;
    auto root=doc.documentElement();
    auto entries=root.elementsByTagName(QStringLiteral("entry"));
    if(!check(root.tagName()==QStringLiteral("ledger")&&entries.size()==2,"root and entries"))return 3;
    auto first=entries.at(0).toElement(), second=entries.at(1).toElement();
    if(!check(first.attribute(QStringLiteral("id"))==QStringLiteral("1")&&first.text()==QString::fromUtf8("Alpha & β"),"first exact"))return 4;
    if(!check(second.attribute(QStringLiteral("id"))==QStringLiteral("2")&&second.firstChildElement(QStringLiteral("value")).text()==QStringLiteral("17"),"second exact"))return 5;
    second.firstChildElement(QStringLiteral("value")).firstChild().setNodeValue(QStringLiteral("23"));
    auto third=doc.createElement(QStringLiteral("entry"));
    third.setAttribute(QStringLiteral("id"),QStringLiteral("3"));
    third.appendChild(doc.createTextNode(QStringLiteral("A < B")));
    root.appendChild(third);
    const QByteArray expected("<ledger><entry id=\"1\">Alpha &amp; β</entry><entry id=\"2\"><value>23</value></entry><entry id=\"3\">A &lt; B</entry></ledger>");
    const QByteArray serialized=doc.toByteArray(-1);
    if(!check(serialized==expected,"exact serialized bytes")){qCritical("%s",serialized.constData());return 6;}
    QDomDocument roundtrip;
    if(!check(bool(roundtrip.setContent(serialized))&&roundtrip.documentElement().elementsByTagName(QStringLiteral("entry")).size()==3&&roundtrip.documentElement().lastChildElement().text()==QStringLiteral("A < B"),"roundtrip"))return 7;
    qInfo("[QT-XML] PASS generated DOM parse, UTF8, exact mutation and serialization, roundtrip");
    return 0;
}
