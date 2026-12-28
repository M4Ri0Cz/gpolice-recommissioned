#include "../native/mission/platform/windows_child.hpp"
#include <cassert>
#include <iostream>
#include <fstream>
namespace fs=std::filesystem;
void emit(std::string_view text){DWORD n;assert(WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text.data(),DWORD(text.size()),&n,nullptr)&&n==text.size());}
template<class F> void rejected(F f){bool failed=false;try{f();}catch(const std::exception&){failed=true;}assert(failed);}
int test_main(int argc,char** argv) {
    if(argc>1 && std::string(argv[1])=="--split") {emit("sta");Sleep(20);emit("ge 2\n");return 7;}
    if(argc>1 && std::string(argv[1])=="--large") {for(unsigned i=0;i<256;i++)emit(std::string(4096,'x'));return 0;}
    if(argc>1 && std::string(argv[1])=="--sleep") {emit(std::to_string(GetCurrentProcessId())+"\n");Sleep(60000);return 0;}
    if(argc>1 && (std::string(argv[1])=="--nested" || std::string(argv[1])=="--nested-exit")) {
        auto self=gp::host::executable_path();std::wstring cmd=gp::host::quote(self.wstring())+L" --sleep";STARTUPINFOW si{};si.cb=sizeof si;PROCESS_INFORMATION pi{};
        assert(CreateProcessW(self.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi));
        CloseHandle(pi.hThread);emit(std::to_string(pi.dwProcessId)+"\n");CloseHandle(pi.hProcess);if(std::string(argv[1])=="--nested-exit")return 0;Sleep(60000);return 0;
    }
    if(argc>2 && std::string(argv[1])=="--args") {for(int i=2;i<argc;++i)emit(std::string(argv[i])+"\n");return 0;}
    assert(argc==2);auto dir=fs::u8path(argv[1]);auto self=gp::host::executable_path();
    dir/=L"Žluťoučký kůň";fs::create_directories(dir);auto spaced=dir/L"helper with spaces.exe";fs::copy_file(self,spaced,fs::copy_options::overwrite_existing);
    const DWORD original_mode=GetThreadErrorMode();
    std::string output;unsigned ticks=0;DWORD before=0,after=0;DWORD cold=0;GetProcessHandleCount(GetCurrentProcess(),&cold);
    assert(gp::host::run_child(spaced,{"--split"})==7);
    GetProcessHandleCount(GetCurrentProcess(),&before);
    std::fprintf(stderr,"first process creation: handles %lu -> %lu; stable lifetime checked below\n",cold,before);
    auto count=[&](const char* stage){DWORD n=0;GetProcessHandleCount(GetCurrentProcess(),&n);std::fprintf(stderr,"%s handles=%lu baseline=%lu\n",stage,n,before);};count("before");
    auto consume=[&](std::string_view s){output.append(s);};
    assert(gp::host::run_child(spaced,{"--split"},consume,[&]{++ticks;return true;})==7 && output=="stage 2\n" && ticks>1);
    count("split");output.clear();assert(gp::host::run_child(spaced,{"--args","a b","quote\"x","tail\\","","Žluťoučký 音"},consume)==0);assert(output=="a b\nquote\"x\ntail\\\n\nŽluťoučký 音\n");
    count("args");rejected([&]{gp::host::run_child("relative.exe",{});});
    auto invalid=dir/L"invalid.exe";{std::ofstream f(invalid);f<<"not a PE executable";}
    rejected([&]{gp::host::run_child(invalid,{});});
    rejected([&]{gp::host::run_child(spaced,{"\xff"});});
    rejected([&]{gp::host::run_child(fs::path(spaced.native()+std::wstring(L"\0tail",5)),{});});
    rejected([&]{gp::host::run_child(spaced,{std::string("x\0y",3)});});
    rejected([&]{gp::host::run_child(spaced,{std::string(40000,'x')});});
    rejected([&]{gp::host::run_child(spaced,{"--large"},{},{},3000,8192);});
    rejected([&]{gp::host::run_child(spaced,{"--sleep"},{},{},50);});
    count("errors");output.clear();HANDLE owned=nullptr;
    rejected([&]{gp::host::run_child(spaced,{"--nested"},[&](std::string_view s){output.append(s);auto e=output.find('\n');if(e!=output.npos && !owned)owned=OpenProcess(SYNCHRONIZE,FALSE,DWORD(std::stoul(output.substr(0,e))));},[&]{return !owned;},3000);});
    assert(owned);assert(WaitForSingleObject(owned,5000)==WAIT_OBJECT_0);CloseHandle(owned);
    output.clear();owned=nullptr;
    assert(gp::host::run_child(spaced,{"--nested-exit"},[&](std::string_view s){output.append(s);auto e=output.find('\n');if(e!=output.npos && !owned)owned=OpenProcess(SYNCHRONIZE,FALSE,DWORD(std::stoul(output.substr(0,e))));})==0);
    assert(owned && WaitForSingleObject(owned,5000)==WAIT_OBJECT_0);CloseHandle(owned);
    for(unsigned i=0;i<12;++i)assert(gp::host::run_child(spaced,{"--split"})==7);
    assert(GetThreadErrorMode()==original_mode);
    count("after-12-repeat");GetProcessHandleCount(GetCurrentProcess(),&after);assert(after<=before);
    std::cout<<"PASS absolute executable, spaces/quotes/empty args, split stdout, nonzero exit, bounded output, timeout/cancel/nested owned child cleanup and handle lifetime\n";
    return 0;
}

int wmain(int argc,wchar_t** wide) {
    std::vector<std::string> words;std::vector<char*> args;
    for(int i=0;i<argc;++i){int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide[i],-1,nullptr,0,nullptr,nullptr);assert(n>0);std::string text(size_t(n),'\0');assert(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide[i],-1,text.data(),n,nullptr,nullptr)==n);text.pop_back();words.push_back(text);}
    for(auto& text:words)args.push_back(text.data());
    return test_main(argc,args.data());
}
