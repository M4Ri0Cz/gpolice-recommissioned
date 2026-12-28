#include "mission_loading.hpp"
#include <cassert>
#include <iostream>
namespace fs=std::filesystem;
template<class F> void rejected(F f){bool failed=false;try{f();}catch(const std::exception&){failed=true;}assert(failed);}
int main(int argc,char** argv) {
    assert(argc==2);auto root=fs::u8path(argv[1]);auto launcher=root/L"launcher/play";auto menu=root/fs::u8path("Žluťoučký kůň/menu");
    unsigned ticks=0;bool stage2=false;
    auto service=[&](int stage){++ticks;if(stage==2)stage2=true;};
    auto result=woj::mission::prepare_selection(launcher,menu,"world","story",1,service);
    assert(result==fs::absolute(menu) && ticks>1 && stage2);
    for(auto phase:{"bad","relative","partial","long"})rejected([&]{woj::mission::prepare_selection(launcher,menu,phase,"story",1,service);});
    rejected([&]{woj::mission::prepare_selection(launcher,menu,"world","story",1,[](int){throw std::runtime_error("cancel");});});
    std::cout<<"PASS actual prepare_selection stage/ready/error, split lines, UTF-8 result, malformed/oversize reply and service cancellation\n";
}
