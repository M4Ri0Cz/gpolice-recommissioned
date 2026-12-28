#include "../native/mission/platform/windows_child.hpp"
#include "crash_log.hpp"
#include <fstream>
#include <cassert>
#include <iostream>
namespace fs=std::filesystem;
namespace {
std::string read(const fs::path& path) {
    std::ifstream in(path,std::ios::binary);assert(in);
    return {std::istreambuf_iterator<char>(in),{}};
}
struct ErrorCapture {
    HANDLE previous=GetStdHandle(STD_ERROR_HANDLE);
    gp::host::Handle file;
    explicit ErrorCapture(const fs::path& path):file(CreateFileW(path.c_str(),GENERIC_WRITE,
        FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr)) {
        assert(file.value!=INVALID_HANDLE_VALUE && SetStdHandle(STD_ERROR_HANDLE,file.value));
    }
    ~ErrorCapture(){assert(SetStdHandle(STD_ERROR_HANDLE,previous));}
};
void bounded(const std::string& text) {
    assert(text.size()<12288 && text.find("exception=0xe0475032")!=text.npos);
    assert(text.find("main_operation=s1-test")!=text.npos && text.find("[end-woj-crash]")!=text.npos);
    for(unsigned i=0;i<8;i++)assert((text.find("sample-"+std::to_string(i))!=text.npos)==(i>=4));
}
}
int wmain(int argc,wchar_t** argv) {
    if(argc==3 && std::wstring_view(argv[1])==L"--fault") {
        SetErrorMode(SEM_NOGPFAULTERRORBOX|SEM_FAILCRITICALERRORS);
        // Exact same production construction called by main's launch_settings.
        woj::mission::install_crash_log(woj::mission::crash_log_path(fs::path(argv[2])));
        woj::mission::crash_operation("s1-test");
        woj::mission::crash_launch(std::string(10000,'L'));
        for(unsigned i=0;i<8;i++)woj::mission::crash_activity("sample-"+std::to_string(i));
        RaiseException(0xe0475032,EXCEPTION_NONCONTINUABLE,0,nullptr);return 9;
    }
    assert(argc==2 && woj::mission::crash_log_path({}).empty());
    const auto root=fs::path(argv[1])/(L"qa-01-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    assert(fs::create_directory(root));fs::current_path(root);
    auto run=[&](const std::string& name,const fs::path& config) {
        auto stderr_path=root/fs::u8path(name+".stderr.log");
        std::cout<<"child_exe="<<gp::host::executable_path().u8string()<<" case="<<name<<" argv=[--fault,"<<config.u8string()<<"] expected_exception=0xe0475032\n"<<std::flush;
        DWORD code=0;
        {ErrorCapture capture(stderr_path);code=gp::host::run_child(gp::host::executable_path(),{"--fault",config.u8string()},{},{},10000);}
        assert(code==0xe0475032);std::cout<<"case="<<name<<" actual_exit=0x"<<std::hex<<code<<std::dec<<" stderr="<<stderr_path.u8string()<<'\n';
        auto text=read(stderr_path);bounded(text);
        return text;
    };
    const fs::path cases[]={fs::path(L"ascii/settings.ini"),fs::path(L"Žluťoučký kůň/settings.ini"),fs::path(L"Příliš žluťoučký/nastavení-音.ini")};
    unsigned number=0;
    for(const auto& relative:cases) {
        auto config=root/relative;fs::create_directories(config.parent_path());
        {std::ofstream out(config,std::ios::binary);out<<"private settings fixture\r\n";assert(out);}
        auto expected=config;expected+=L".crash.log"; // Independent native-string oracle.
        assert(woj::mission::crash_log_path(config).native()==expected.native());
        const auto stderr_text=run("path-"+std::to_string(++number),config);
        assert(fs::is_regular_file(expected));auto text=read(expected);bounded(text);assert(text==stderr_text);
        assert(read(config)=="private settings fixture\r\n");
        unsigned entries=0;
        for(const auto& entry:fs::directory_iterator(config.parent_path())) {
            assert(entry.path().filename()==config.filename() || entry.path().filename()==expected.filename());++entries;
        }
        assert(entries==2);std::cout<<"exact_report="<<expected.u8string()<<" bytes="<<text.size()<<" directory_entries=2 no_alternative_filename\n";
    }
    auto missing=root/L"absent/nastavení-音.ini";
    auto failed=run("missing-parent",missing);assert(failed.find("Cannot open GP2 crash log; using stderr")!=failed.npos);
    assert(!fs::exists(missing.parent_path()));
    auto conflict=root/L"conflict/nastavení-音.ini";auto conflict_log=conflict;conflict_log+=L".crash.log";
    fs::create_directories(conflict_log);
    failed=run("directory-target",conflict);assert(failed.find("Cannot open GP2 crash log; using stderr")!=failed.npos);
    assert(fs::is_directory(conflict_log) && fs::is_empty(conflict_log));
    failed=run("built-in-empty",{});assert(failed.find("Cannot open GP2 crash log")==failed.npos && !fs::exists(root/L".crash.log"));
    std::cout<<"PASS QA-01: actual production path helper + backend, ASCII/Unicode directory/basename, exact file/no alternative, retained config, bounded four breadcrumbs and unavailable/empty-path stderr fallback; six expected exception exits\n";
    return 0;
}
