#include "pad.hpp"
#include "session.hpp"
#include <algorithm>
#include <iterator>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <thread>

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
Session *Session::active = nullptr;

namespace {
constexpr char title[] = "G-Police: Weapons of Justice";
void checkSDL(bool ok, const char *action) {
    if (!ok) throw std::runtime_error(std::string(action) + ": " + SDL_GetError());
}
template<class F> void bind(void *module, F &function, const char *name) {
    function = reinterpret_cast<F>(SDL_LoadFunction(module, name));
    checkSDL(function != nullptr, name);
}
}

Session::Session(Paths config) : paths(std::move(config)) { active = this; }
Session::~Session() {
    if (loaded) core.unload_game();
    if (initialized) core.deinit();
    if (pad) SDL_GameControllerClose(pad);
    if (audio) SDL_CloseAudioDevice(audio);
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    if (module) SDL_UnloadObject(module);
    SDL_Quit();
    active = nullptr;
}

void Session::openCore() {
    module = SDL_LoadObject(paths.core.c_str());
    checkSDL(module != nullptr, "Load PAL runtime");
#define WOJ_LOAD(member) bind(module, core.member, "retro_" #member)
    WOJ_LOAD(api_version);
    WOJ_LOAD(set_environment);
    WOJ_LOAD(set_video_refresh);
    WOJ_LOAD(set_audio_sample);
    WOJ_LOAD(set_audio_sample_batch);
    WOJ_LOAD(set_input_poll);
    WOJ_LOAD(set_input_state);
    WOJ_LOAD(init);
    WOJ_LOAD(deinit);
    WOJ_LOAD(load_game);
    WOJ_LOAD(unload_game);
    WOJ_LOAD(get_system_av_info);
    WOJ_LOAD(set_controller_port_device);
    WOJ_LOAD(get_memory_data);
    WOJ_LOAD(get_memory_size);
    WOJ_LOAD(run);
#undef WOJ_LOAD
    if (core.api_version() != RETRO_API_VERSION) throw std::runtime_error("Incompatible libretro API");
    core.set_environment(environment);
    core.set_video_refresh(video);
    core.set_audio_sample_batch(sound);
    core.set_audio_sample([](int16_t left, int16_t right) {
        const int16_t stereo[]{left, right};
        sound(stereo, 1);
    });
    core.set_input_state(input);
    core.set_input_poll([] {});
    core.init();
    initialized = true;
    retro_game_info disc{paths.cue.c_str(), nullptr, 0, nullptr};
    if (!core.load_game(&disc)) throw std::runtime_error("The runtime could not open the disc");
    loaded = true;
    core.set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
    retro_system_av_info av{};
    core.get_system_av_info(&av);
    rate = av.timing.fps;
    if (!(rate > 45 && rate < 55)) throw std::runtime_error("Expected PAL field timing");
    openAudio(av.timing.sample_rate);
    openCard();
}

bool Session::environment(unsigned cmd, void *data) {
    auto &s = *active;
    switch (cmd) {
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *static_cast<const char **>(data) = s.paths.bios.c_str(); return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *static_cast<const char **>(data) = s.paths.saves.c_str(); return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: static_cast<retro_log_callback *>(data)->log = log; return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE: *static_cast<bool *>(data) = true; return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
        auto fmt = *static_cast<retro_pixel_format *>(data);
        if (fmt != RETRO_PIXEL_FORMAT_XRGB8888 && fmt != RETRO_PIXEL_FORMAT_RGB565 && fmt != RETRO_PIXEL_FORMAT_0RGB1555) return false;
        s.format = fmt;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_VARIABLES:
        for (auto *v = static_cast<retro_variable *>(data); v->key; ++v) {
            std::string spec(v->value);
            auto start = spec.find("; ");
            if (start == std::string::npos) continue;
            auto end = spec.find('|', start + 2);
            s.variables[v->key] = spec.substr(start + 2, end - (start + 2));
        }
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        auto &v = *static_cast<retro_variable *>(data);
        auto value = s.variables.find(v.key);
        v.value = value == s.variables.end() ? nullptr : value->second.c_str();
        return v.value != nullptr;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *static_cast<bool *>(data) = false; return true;
    case RETRO_ENVIRONMENT_SHUTDOWN: s.running = false; return true;
    default: return false;
    }
}
void Session::log(retro_log_level level, const char *fmt, ...) {
    if (level < RETRO_LOG_WARN) return;
    va_list args;
    va_start(args, fmt);
    std::vfprintf(stderr, fmt, args);
    va_end(args);
}

void Session::openWindow() {
    checkSDL(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) == 0, "Initialize SDL video");
    window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              960, 720, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    checkSDL(window != nullptr, "Create window");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    checkSDL(renderer != nullptr, "Create renderer");
    checkSDL(SDL_RenderSetLogicalSize(renderer, 960, 720) == 0, "Set display aspect");
    if (!paths.route.empty() && paths.handoff) SDL_SetWindowTitle(window, "Weapons of Justice — Loading mission");
}
void Session::openPad() {
    if (pad) return;
    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER) && SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) return;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i) && (pad = SDL_GameControllerOpen(i))) break;
    }
}
void Session::openAudio(double sampleRate) {
    SDL_AudioSpec spec{};
    spec.freq = static_cast<int>(std::lround(sampleRate));
    spec.format = AUDIO_S16SYS;
    spec.channels = 2;
    spec.samples = 1024;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {
        audio = SDL_OpenAudioDevice(nullptr, 0, &spec, nullptr, 0);
    }
    if (audio) SDL_PauseAudioDevice(audio, 0);
    else std::cerr << "Audio device unavailable: " << SDL_GetError() << '\n';
}
size_t Session::sound(const int16_t *samples, size_t count) {
    auto &s = *active;
    s.audioFrames += count;
    if (std::any_of(samples, samples + count * 2, [](int16_t x) { return x != 0; })) ++s.nonSilentFrames;
    if (s.audio && !s.fast) {
        // Discard stale queued audio after suspension or a stalled host device.
        if (SDL_GetQueuedAudioSize(s.audio) > 44100 * 4 / 4) SDL_ClearQueuedAudio(s.audio);
        if (SDL_QueueAudio(s.audio, samples, static_cast<Uint32>(count * 4)) != 0) {
            std::cerr << "Queue audio: " << SDL_GetError() << '\n';
        }
    }
    return count;
}

void Session::openCard() {
    constexpr size_t size = 128 * 1024;
    if (core.get_memory_size(RETRO_MEMORY_SAVE_RAM) != size) throw std::runtime_error("Expected a 128 KiB slot-one card");
    card = static_cast<uint8_t *>(core.get_memory_data(RETRO_MEMORY_SAVE_RAM));
    if (!card) throw std::runtime_error("Missing slot-one card");
    cardfile = paths.saves / "slot-1.mcr";
    if (fs::exists(cardfile)) {
        std::ifstream in(cardfile, std::ios::binary);
        if (fs::file_size(cardfile) != size || !in.read(reinterpret_cast<char *>(card), size))
            throw std::runtime_error("Cannot load the complete card " + cardfile.string());
    }
    lastCard.assign(card, card + size);
}
void Session::flushCard() {
    if (std::equal(lastCard.begin(), lastCard.end(), card)) return;
    auto temp = paths.saves / "slot-1.mcr.tmp";
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char *>(card), lastCard.size());
    out.close();
    if (!out) throw std::runtime_error("Writing memory card failed at " + temp.string());
    fs::rename(temp, cardfile);
    std::copy_n(card, lastCard.size(), lastCard.begin());
}

void Session::video(const void *pixels, unsigned w, unsigned h, size_t pitch) {
    auto &s = *active;
    if (!pixels || w == 0 || h == 0) return;
    if (w > 2048 || h > 1024) throw std::runtime_error("Unsupported core frame dimensions");
    if (s.width != w || s.height != h) {
        s.width = w;
        s.height = h;
        s.frame.resize(size_t(w) * h);
        if (s.texture) { SDL_DestroyTexture(s.texture); s.texture = nullptr; }
    }
    const Uint32 src = s.format == RETRO_PIXEL_FORMAT_XRGB8888 ? SDL_PIXELFORMAT_RGB888 :
                       s.format == RETRO_PIXEL_FORMAT_RGB565 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_RGB555;
    checkSDL(SDL_ConvertPixels(w, h, src, pixels, static_cast<int>(pitch),
                              SDL_PIXELFORMAT_RGB888, s.frame.data(), w * 4) == 0, "Copy game pixels");
}
void Session::present() {
    if (frame.empty()) return;
    if (!texture) {
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, width, height);
        checkSDL(texture != nullptr, "Create game texture");
    }
    checkSDL(SDL_UpdateTexture(texture, nullptr, frame.data(), width * 4) == 0, "Upload game frame");
    SDL_RenderClear(renderer);
    checkSDL(SDL_RenderCopy(renderer, texture, nullptr, nullptr) == 0, "Draw game frame");
    SDL_RenderPresent(renderer);
}
void Session::capture(const std::string &name) {
    if (paths.captures.empty() || frame.empty() || name.empty() ||
        name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") != std::string::npos)
        throw std::runtime_error("Invalid capture name, missing frame or capture directory");
    std::ofstream out(paths.captures / (name + ".ppm"), std::ios::binary);
    out << "P6\n" << width << " " << height << "\n255\n";
    for (uint32_t p : frame) {
        const uint8_t rgb[]{uint8_t(p >> 16), uint8_t(p >> 8), uint8_t(p)};
        out.write(reinterpret_cast<const char *>(rgb), 3);
    }
    out.close();
    if (!out) throw std::runtime_error("Could not write capture " + name);
    std::cout << "Captured " << name << " at field " << fields << '\n';
}

void Session::poll() {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) running = false;
        if (e.type == SDL_CONTROLLERDEVICEADDED && !fast && !pad) openPad();
        if (e.type == SDL_CONTROLLERDEVICEREMOVED && pad &&
            e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) {
            SDL_GameControllerClose(pad);
            pad = nullptr;
            if (!fast) openPad();
        }
    }
}
uint16_t Session::readPad() const { return readDigitalPad(pad); }
int16_t Session::input(unsigned port, unsigned device, unsigned index, unsigned id) {
    return port == 0 && device == RETRO_DEVICE_JOYPAD && index == 0 && id < 16 && (active->buttons & (1U << id));
}
void Session::step() {
    core.run();
    ++fields;
    if (fields % 100 == 0) flushCard();
}
void Session::replay() {
    std::ifstream in(paths.route);
    if (!in) throw std::runtime_error("Cannot open input route " + paths.route.string());
    fast = true;
    std::string line, command, name, extra;
    unsigned lineNumber = 0;
    while (running && std::getline(in, line)) {
        ++lineNumber;
        std::istringstream row(line.substr(0, line.find('#')));
        if (!(row >> command)) continue;
        unsigned count, mask;
        if (command == "snap" && row >> name && !(row >> extra)) { capture(name); continue; }
        if (command != "run" || !(row >> count >> std::hex >> mask) || (row >> extra) ||
            !count || count > 1000000 || mask > 0xffff)
            throw std::runtime_error("Invalid pad route at line " + std::to_string(lineNumber));
        buttons = static_cast<uint16_t>(mask);
        for (unsigned i = 0; i < count && running; ++i) {
            poll();
            if (!running) break;
            step();
            if (fields % 12 == 0) present();
        }
    }
    if (in.bad()) throw std::runtime_error("Error reading the pad route");
    buttons = 0;
    fast = false;
    present();
}
void Session::play() {
    SDL_SetWindowTitle(window, title);
    openPad();
    const auto interval = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1 / rate));
    auto deadline = Clock::now();
    while (running) {
        poll();
        if (!running) break;
        buttons = readPad();
        step();
        present();
        deadline += interval;
        auto now = Clock::now();
        if (now - deadline > 4 * interval) deadline = now;
        std::this_thread::sleep_until(deadline);
    }
}
int Session::run() {
    openWindow();
    openCore();
    if (!paths.route.empty()) replay();
    if (running && (paths.route.empty() || paths.handoff)) {
        if (paths.handoff) std::cout << "Handing mission control to player at field " << fields << std::endl;
        play();
    }
    flushCard();
    std::cout << "Session ended at field " << fields << ", " << audioFrames
              << " stereo sample frames, " << nonSilentFrames << " non-silent audio batches.\n";
    return 0;
}
