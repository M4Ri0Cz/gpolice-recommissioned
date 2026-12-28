#include "platform/windows_child.hpp"
#include <iostream>

int wmain(int argc,wchar_t** argv) try {
    if(argc!=4) return 2;
    const std::filesystem::path python(argv[1]), launcher(argv[2]), snapshot(argv[3]);
    if(!launcher.is_absolute() || launcher.filename()!=L"GPed" ||
       !snapshot.is_absolute() || snapshot.filename()!=L"snapshot.gped") return 2;
    return int(gp::host::run_child(python,{"-I","-X","utf8","-B",launcher.u8string(),
        "--session",snapshot.u8string()},[](std::string_view chunk){std::cout<<chunk<<std::flush;},
        [&]{return !std::filesystem::exists(snapshot.parent_path()/"stop");},
        0xffffffffu, 64*1024*1024));
} catch(const std::exception& e){std::cerr<<"GPed worker: "<<e.what()<<'\n';return 1;}
