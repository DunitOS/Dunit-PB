#include <cstdio>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <locale>
#include <sstream>
#include <string>
#include <locale.h>
#include <langinfo.h>
#include <unistd.h>
static void mark(const char* x) { (void)write(1,x,std::strlen(x)); }
int main() {
  mark("LOCALE_START\n");
  locale_t c=newlocale(LC_ALL_MASK,"C",nullptr);
  locale_t u=newlocale(LC_ALL_MASK,"C.UTF-8",nullptr);
  if(!c||!u) return 1;
  if(std::strcmp(nl_langinfo_l(CODESET,c),"ASCII") ||
     std::strcmp(nl_langinfo_l(CODESET,u),"UTF-8")) return 2;
  locale_t old=uselocale(c);
  if(!old) return 3;
  if(std::strcmp(nl_langinfo(CODESET),"ASCII")) return 4;
  if(!uselocale(u)||std::strcmp(nl_langinfo(CODESET),"UTF-8")) return 5;
  if(!uselocale(old)) return 6;
  freelocale(u);
  freelocale(c);
  mark("LOCALE_C_API_PASS\n");
  const auto cl=std::locale::classic();
  if(cl.name()!="C" || !std::use_facet<std::ctype<char>>(cl).is(std::ctype_base::digit,'7')) return 7;
  if(std::use_facet<std::numpunct<char>>(cl).decimal_point()!='.') return 8;
  std::ostringstream s;
  s.imbue(cl);
  s << "value=" << std::hex << 0x2a << ' ' << std::fixed << std::setprecision(2) << 19.25;
  if(!s || s.str()!="value=2a 19.25") return 9;
  std::istringstream in(" 42  19.25  green");
  in.imbue(cl);
  int n=0;
  double val=0;
  std::string word;
  if(!(in >> n >> val >> word) || n!=42 || val!=19.25 || word!="green") return 10;
  mark("LOCALE_STRINGSTREAM_PASS\n");
  std::cout << "DUNIT_REAL_IOSTREAM_PASS ascii=UTF-8 text=" << s.str() << " input=" << n << ' ' << word << std::endl;
  if(!std::cout) return 11;
  return 0;
}
