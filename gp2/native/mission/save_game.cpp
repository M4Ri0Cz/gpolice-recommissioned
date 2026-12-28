#include "debug_tools.hpp"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include "platform/windows_host_file.hpp"
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

namespace woj::debug {
namespace fs=std::filesystem;
namespace {
constexpr std::size_t max_bytes=4096;
struct Checksum {
    std::uint64_t value=14695981039346656037ull;
    void add(std::string_view s) {for(unsigned char c:s) {value^=c;value*=1099511628211ull;}}
    std::string text() const {std::ostringstream s;s<<std::hex<<std::setfill('0')<<std::setw(16)<<value;return s.str();}
};
std::string checksum(std::string_view s) {Checksum c;c.add(s);return c.text();}
std::string read_bytes(const fs::path& p) {
    std::ifstream in(p,std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error("Cannot read save file: "+p.u8string());
    auto size=in.tellg();
    if(size<0 || size>std::streamoff(max_bytes))throw std::runtime_error("Save file exceeds the 4 KiB limit");
    std::string text(std::size_t(size),'\0');in.seekg(0);
    if(!in.read(text.data(),size))throw std::runtime_error("Cannot read complete save file");
    return text;
}
// A private exclusive sibling, synchronized before rename: failures retain the old slot.
void atomic_write(const fs::path& path,const std::string& text) {
#ifdef _WIN32
    gp::host::atomic_write(path,text);
#else
    auto pattern=path.u8string()+".tmp-XXXXXX";
    std::vector<char> name(pattern.begin(),pattern.end());name.push_back(0);
    int fd=mkstemp(name.data());
    if(fd<0)throw std::runtime_error("Cannot create save: "+std::string(std::strerror(errno)));
    try {
        std::size_t at=0;
        while(at<text.size()) {
            auto n=::write(fd,text.data()+at,text.size()-at);
            if(n<0 && errno==EINTR)continue;
            if(n<=0)throw std::runtime_error("Cannot write save: "+std::string(std::strerror(errno)));
            at+=std::size_t(n);
        }
        if(fsync(fd)<0)throw std::runtime_error("Cannot synchronize save");
        const int closed=::close(fd);fd=-1;
        if(closed<0)throw std::runtime_error("Cannot close save");
        fs::rename(name.data(),path);
        // Best-effort directory sync after the atomic commit, not a false failure after success.
        int dir=::open(path.parent_path().c_str(),O_RDONLY|O_DIRECTORY);
        if(dir>=0) {fsync(dir);::close(dir);}
    } catch(...) {
        if(fd>=0)::close(fd);
        std::error_code ec;fs::remove(name.data(),ec);throw;
    }
#endif
}
}
fs::path save_directory() {return demo_directory().parent_path()/"saves";}
fs::path save_slot(int slot) {
    // Slot 5 remains readable through the launcher for the earlier five-slot build.
    // New menu writes are limited to campaign_slot_count (four).
    if(slot<1 || slot>5)throw std::runtime_error("Save slot must be 1..5");
    return save_directory()/("campaign-"+std::to_string(slot)+".wojsave");
}
bool campaign_save_available(const mission::Session& s,std::string_view kind,int number) {
    return kind=="story" && number>=1 && number<=30 && !s.scenario.cinematic &&
           s.panel.screen==mission::Screen::result && s.scenario.result==mission::MissionResult::success;
}
campaign::Profile SavedGame::effective_profile() const {
    if(profile)return *profile;
    campaign::Profile p;p.new_game(1);p.complete_story(completed,false);
    return p;
}
std::string save_text(const SavedGame& s) {
    std::ostringstream out;
    out<<"woj-campaign "<<(s.profile?2:1)<<"\ncompleted "<<s.completed<<"\ncreated "<<std::quoted(s.created)<<'\n';
    if(s.profile)out<<"profile "<<std::quoted(campaign::encode(*s.profile))<<'\n';
    auto body=out.str();return body+"checksum "+checksum(body)+"\n";
}
SavedGame parse_save(std::string_view text) {
    auto fail=[](const char* why)->void {throw std::runtime_error(why);};
    if(text.substr(0,9)=="woj-save ")fail("Mid-mission saves are disabled; use a campaign save made after mission success");
    if(text.size()>max_bytes)fail("Save file exceeds the 4 KiB limit");
    const auto end=text.rfind("checksum ");
    if(end==text.npos || text.substr(end)!=std::string("checksum ")+checksum(text.substr(0,end))+"\n")
        fail("Save is damaged or incomplete (checksum)");
    std::istringstream in{std::string(text.substr(0,end))};
    std::string line,tag;SavedGame s;
    if(!std::getline(in,line) || (line!="woj-campaign 1" && line!="woj-campaign 2"))fail("Unsupported campaign save version");
    const bool with_profile=line=="woj-campaign 2";
    if(!(in>>tag>>s.completed) || tag!="completed" || s.completed<(with_profile?0:1) || s.completed>30)fail("Invalid completed mission");
    if(!(in>>tag>>std::quoted(s.created)) || tag!="created" || s.created.size()!=19)fail("Invalid save date");
    const std::string pattern="0000-00-00 00:00:00";
    for(std::size_t i=0;i<pattern.size();++i)
        if(pattern[i]=='0'?(s.created[i]<'0' || s.created[i]>'9'):s.created[i]!=pattern[i])fail("Invalid save date");
    if(with_profile) {
        std::string encoded;
        if(!(in>>tag>>std::quoted(encoded)) || tag!="profile")fail("Missing campaign profile");
        s.profile=campaign::decode(encoded);
        if(!s.profile->started)fail("Saved campaign has not started");
    }
    if(save_text(s)!=text)fail("Unrecognized campaign save data");
    return s;
}
SavedGame read_save(const fs::path& p) {return parse_save(read_bytes(p));}
void write_save(const fs::path& p,const SavedGame& s) {
    const auto text=save_text(s);
    parse_save(text); // Same validation on write as on load, before touching a slot.
    fs::create_directories(p.parent_path());
    if(fs::exists(p)) {
        const auto old=read_bytes(p);bool valid=true;
        try {parse_save(old);}catch(const std::exception&) {valid=false;}
        if(valid) {
            auto backup=p;
            backup+=".bak";
            atomic_write(backup,old);
        }
    }
    atomic_write(p,text);
}
} // namespace woj::debug
