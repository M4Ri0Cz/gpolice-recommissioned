#pragma once
// HD presentation availability (docs/GRAPHICS-SETUP.md#hd-presentation).
// The saved choices in GPoliceWOJ.ini are never changed here. What this system
// can show is derived from them and from the files and OpenGL features below.
#include "display_config.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace woj::mission::presentation {
// Each field is empty when the feature can be shown, otherwise the reason.
struct State {
    std::string fonts;     // GP1 lettering cache, fonts.bin beside hud.bin (prepared by ./play)
    std::string menu_art;  // menu-scenes-v1: pictures 18, 272, 273, 274 and 1273
    std::string monitor;   // WOJMonitor.bin beside the game
    std::string opengl;    // the CRT's OpenGL 3.0 post-processing
};
// The state the game has established so far. Graphics Setup reads it.
State& current();
// The monitor pack beside the executable: header, size and signature. Probed
// once; a later load failure is recorded with monitor_failed().
const std::string& monitor_problem();
void monitor_failed(const std::string& why);
// The five menu pictures as ui_art::installed_pack finds them for this menu:
// files, sizes and headers. A picture that fails to load later (its pixel
// checksum) is recorded with menu_art_failed() for the rest of the session.
std::string menu_art_problem(const std::filesystem::path& menu);
void menu_art_failed(const std::string& why);
std::string check_monitor(const std::filesystem::path& file);

// The HUD row: 0 Original, 1 HD. The Menus row: 0 Original, 1 HD 4:3,
// 2 Recommissioned. Returns why a choice cannot be shown, or "".
std::string unavailable(const State&,bool menus,int choice);
// The settings this system shows for the saved ones. The paired HD HUD and the
// HD menus fall back to the nearest choice that can be shown. Deliberate mixed
// INI combinations keep the part that can still be shown.
display::Settings shown(display::Settings saved,const State&);
// One line per row whose shown choice differs from the saved one.
std::vector<std::string> report(const display::Settings& saved,const State&);
}
