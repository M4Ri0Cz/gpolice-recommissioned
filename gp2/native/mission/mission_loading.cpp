#include "mission_loading.hpp"
#include "windows_platform.hpp"
#include <array>
#include <cerrno>
#include <csignal>
#include <cstring>
#ifndef _WIN32
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <stdexcept>
#include <sys/wait.h>
#include <unistd.h>
#endif
#include <vector>

#ifndef _WIN32
extern char** environ;
#endif
namespace woj::mission {
namespace {
#ifndef _WIN32
struct Worker {
    int input=-1;
    pid_t pid=-1;
    ~Worker() {
        if(input>=0)close(input);
        if(pid>0) {
            // Include any XA decoder started by the Python importer.
            kill(-pid,SIGCONT);
            kill(-pid,SIGTERM);
            while(waitpid(pid,nullptr,0)<0 && errno==EINTR) {}
        }
    }
};
#endif
}
std::filesystem::path prepare_selection(const std::filesystem::path& launcher,
    const std::filesystem::path& menu,const std::string& phase,const std::string& kind,
    int number,const std::function<void(int)>& service) {
    const auto script=launcher.parent_path()/"native/mission/mission_loading.py";
#ifdef _WIN32
    std::string buffer,reason;std::filesystem::path result;int stage=phase=="world"?-1:0;
    auto consume=[&](std::string_view chunk) {
        buffer.append(chunk);
        for(auto end=buffer.find('\n');end!=std::string::npos;end=buffer.find('\n')) {
            auto line=buffer.substr(0,end);buffer.erase(0,end+1);
            if(!line.empty() && line.back()=='\r')line.pop_back();
            if(line.size()>16384)throw std::runtime_error("Invalid mission preparation reply");
            if(line.size()==7 && line.compare(0,6,"stage ")==0 && line[6]>='0' && line[6]<='9')stage=line[6]-'0';
            else if(line.rfind("ready ",0)==0)result=std::filesystem::u8path(line.substr(6));
            else if(line.rfind("error ",0)==0)reason=line.substr(6);
        }
        if(buffer.size()>16384)throw std::runtime_error("Invalid mission preparation reply");
    };
    const auto code=platform::python({script.u8string(),phase,menu.u8string(),kind,std::to_string(number)},consume,[&]{service(stage);return true;});
    if(code || !buffer.empty() || !result.is_absolute())throw std::runtime_error(reason.empty()?"Could not prepare "+kind+" "+std::to_string(number):reason);
    return result;
#else
    std::vector<std::string> args={"python3",script.string(),phase,menu.string(),kind,std::to_string(number)};
    std::vector<char*> argv;for(auto& s:args)argv.push_back(s.data());argv.push_back(nullptr);
    int pipefd[2];
    if(pipe2(pipefd,O_CLOEXEC)<0)throw std::runtime_error("Cannot open mission preparation pipe");
    Worker worker;worker.input=pipefd[0];
    posix_spawn_file_actions_t io;
    posix_spawn_file_actions_init(&io);
    posix_spawn_file_actions_adddup2(&io,pipefd[1],STDOUT_FILENO);
    posix_spawnattr_t attr;
    posix_spawnattr_init(&attr);
    posix_spawnattr_setpgroup(&attr,0);
    posix_spawnattr_setflags(&attr,POSIX_SPAWN_SETPGROUP);
    pid_t pid;
    int error=posix_spawnp(&pid,"python3",&io,&attr,argv.data(),environ);
    posix_spawnattr_destroy(&attr);posix_spawn_file_actions_destroy(&io);close(pipefd[1]);
    if(error)throw std::runtime_error("Cannot start mission preparation: "+std::string(strerror(error)));
    worker.pid=pid;
    std::string buffer,reason;
    std::filesystem::path result;
    int stage=phase=="world"?-1:0;
    for(;;) {
        service(stage);
        pollfd pfd{worker.input,POLLIN,0};
        int ready=poll(&pfd,1,16);
        if(ready<0 && errno==EINTR)continue;
        if(ready<0)throw std::runtime_error("Cannot poll mission preparation");
        if(!ready)continue;
        char chunk[2048];const auto n=read(worker.input,chunk,sizeof(chunk));
        if(n<0 && errno==EINTR)continue;
        if(n<0)throw std::runtime_error("Cannot read mission preparation");
        if(!n)break;
        buffer.append(chunk,size_t(n));
        for(auto end=buffer.find('\n');end!=std::string::npos;end=buffer.find('\n')) {
            const auto line=buffer.substr(0,end);buffer.erase(0,end+1);
            if(line.size()==7 && line.compare(0,6,"stage ")==0 && line[6]>='0' && line[6]<='9')stage=line[6]-'0';
            else if(line.rfind("ready ",0)==0)result=line.substr(6);
            else if(line.rfind("error ",0)==0)reason=line.substr(6);
        }
        if(buffer.size()>16384)throw std::runtime_error("Invalid mission preparation reply");
    }
    int status=0;pid_t waited;
    do {waited=waitpid(pid,&status,0);}while(waited<0 && errno==EINTR);
    worker.pid=-1;
    if(waited!=pid || !WIFEXITED(status) || WEXITSTATUS(status)!=0 || !result.is_absolute())
        throw std::runtime_error(reason.empty()?"Could not prepare "+kind+" "+std::to_string(number):reason);
    return result;
#endif
}
}
