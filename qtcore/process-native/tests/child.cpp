// Local fixed ordinary fixture: literal arguments/environment, exact stdin/EOF,
// deterministic bounded output on both independent standard streams.
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <algorithm>
namespace {
constexpr char input[]="native-input\n";
constexpr size_t outSize=70001, errSize=66003;
unsigned char byteAt(size_t index,unsigned seed){return static_cast<unsigned char>('A'+(index+seed)%26);}
bool completeWrite(int fd,const char *p,size_t n){while(n){ssize_t r=write(fd,p,n);if(r<0&&errno==EINTR)continue;if(r<=0)return false;p+=r;n-=size_t(r);}return true;}
bool emitChunk(int fd,size_t &position,size_t total,unsigned seed){char block[4096];size_t n=std::min(total-position,sizeof(block));for(size_t i=0;i<n;++i)block[i]=static_cast<char>(byteAt(position+i,seed));if(!completeWrite(fd,block,n))return false;position+=n;return true;}
}
int main(int argc,char **argv){
    const char *env=getenv("DUNIT_QPROCESS_FIXTURE");
    if(argc!=2||strcmp(argv[0],"/app/qprocess_child")||!env||strcmp(env,"ready"))return 2;
    if(!strcmp(argv[1],"immediate-child")){
        const char a[]="immediate-out",b[]="immediate-err";
        return completeWrite(STDOUT_FILENO,a,sizeof(a)-1)&&completeWrite(STDERR_FILENO,b,sizeof(b)-1)?7:8;
    }
    if(!strcmp(argv[1],"wide-positive") || !strcmp(argv[1],"wide-negative")){
        const char a[]="wide-out",b[]="wide-err";
        if(!completeWrite(STDOUT_FILENO,a,sizeof(a)-1)||!completeWrite(STDERR_FILENO,b,sizeof(b)-1))return 8;
        return !strcmp(argv[1],"wide-positive")?256:-1;
    }
    if(strcmp(argv[1],"literal-child"))return 2;
    char buf[sizeof(input)];size_t used=0;
    while(used<sizeof(buf)){ssize_t n=read(STDIN_FILENO,buf+used,sizeof(buf)-used);if(n<0&&errno==EINTR)continue;if(n<0)return 3;if(n==0)break;used+=size_t(n);}
    if(used!=sizeof(input)-1||memcmp(buf,input,used))return 4; // EOF confirmed.
    size_t out=0,err=0;
    while(out<outSize||err<errSize){if(out<outSize&&!emitChunk(STDOUT_FILENO,out,outSize,3))return 5;if(err<errSize&&!emitChunk(STDERR_FILENO,err,errSize,11))return 6;}
    return 23;
}
