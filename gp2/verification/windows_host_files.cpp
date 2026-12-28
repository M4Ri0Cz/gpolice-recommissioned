#include "../native/mission/platform/windows_host_file.hpp"
#include "display_config.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
namespace fs=std::filesystem;
std::string read(const fs::path& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
const char* failing;
void fail(const char* stage,size_t n){if(std::string(stage)==failing && (std::string(stage)!="write" || n))throw std::runtime_error("injected");}
template<class F> void rejected(F f){bool failed=false;try{f();}catch(const std::exception&){failed=true;}assert(failed);}
int main(int argc,char** argv) {
    assert(argc==2);auto dir=fs::u8path(argv[1])/fs::u8path("Žluťoučký kůň-音");fs::create_directories(dir);auto target=dir/L"config.ini";
    auto collision=dir/(L".config.ini."+std::to_wstring(GetCurrentProcessId())+L".0.tmp");
    {std::ofstream f(collision);f<<"other transaction";}
    gp::host::atomic_write(target,std::string("old\0binary",10));
    assert(read(collision)=="other transaction");fs::remove(collision);
    const auto old=read(target);assert(old.size()==10);
    gp::ReadonlyFile file;assert(file.open(target));const auto first=file.data();
    assert(!file.open(dir/L"absent"));assert(file.data()==first);assert(!file.open("\xff"));assert(file.data()==first);
    file=gp::ReadonlyFile();
    for(auto stage:{"write","flush","publish"}) {
        failing=stage;rejected([&]{gp::host::atomic_write(target,std::string(20000,'x'),true,fail);});assert(read(target)==old);
        auto fresh=dir/L"fresh.ini";fs::remove(fresh);rejected([&]{gp::host::atomic_write(fresh,std::string(20000,'x'),true,fail);});assert(!fs::exists(fresh));
    }
    assert(!gp::host::atomic_write(target,"collision",false));assert(read(target)==old);
    assert(SetFileAttributesW(target.c_str(),FILE_ATTRIBUTE_READONLY));rejected([&]{gp::host::atomic_write(target,"bad");});assert(read(target)==old);SetFileAttributesW(target.c_str(),FILE_ATTRIBUTE_NORMAL);
    auto conflict=dir/L"directory";fs::create_directories(conflict);rejected([&]{gp::host::atomic_write(conflict,"bad");});assert(fs::is_directory(conflict));
    gp::host::atomic_write(target,"new");assert(read(target)=="new");
    woj::display::save_text(target,"new","retained\r\n");assert(read(target)=="retained\r\n");
    rejected([&]{woj::display::save_text(target,"stale","bad");});assert(read(target)=="retained\r\n");
    auto config=dir/L"created.ini";gp::host::atomic_write(config,std::string(woj::display::default_template()));
    auto loaded=woj::display::load(config,true);assert(loaded.text==woj::display::default_template());
    assert(_wputenv_s(L"XDG_CONFIG_HOME",L"")==0 && _wputenv_s(L"WOJ_CONFIG",L"")==0);
    const auto local=dir/L"private-profile";assert(_wputenv_s(L"LOCALAPPDATA",local.c_str())==0);
    auto fresh=woj::display::load(std::nullopt,true);assert(fresh.path==local/L"GPoliceWeaponsOfJustice/GPoliceWOJ.ini");
    assert(fresh.text==woj::display::default_template());
    assert(_wputenv_s(L"WOJ_CONFIG",config.c_str())==0);assert(woj::display::load(std::nullopt,true).path==config);
    for(auto& entry:fs::directory_iterator(dir))assert(entry.path().extension()!=L".tmp");
    std::cout<<"PASS C++ Unicode mapping; exclusive binary atomic replace; partial-write/flush/publish failure retention; readonly/collision/directory; actual config save/load\n";
}
