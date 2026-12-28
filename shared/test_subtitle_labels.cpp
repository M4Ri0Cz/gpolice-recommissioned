// Standalone offscreen check. Use the actual presenter and its generated font.
#include "subtitle_s1.cpp"
#include <cstdio>
#include <vector>

namespace {
void require(bool ok, const char* message) {
    if (!ok) {
        std::fprintf(stderr, "%s\n", message);
        std::exit(1);
    }
}

// Speaker labels are shown in capitals. Changing only the case in the source
// label cannot change the image or the spoken line, even at a wrapping boundary.
void check(const char* key, const Cue& source, int w, int h, bool sample) {
    Cue other = source;
    for (char& c : other.speaker) {
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        else if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    }
    require(std::strcmp(source.speaker, other.speaker) != 0, "Missing case change");
    using Image = std::vector<unsigned char>;
    Image first(w * h * 4), second(first.size());
    auto draw = [&](const Cue& cue, Image& pixels) {
        glClear(GL_COLOR_BUFFER_BIT);
        require(paint(cue, w, h, key, sample), "Subtitle failed to draw");
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        require(glGetError() == GL_NO_ERROR, "GL readback failed");
        bool ink = false;
        for (size_t i = 0; i < pixels.size(); i += 4)
            if (pixels[i] > 160 && pixels[i + 1] > 160 && pixels[i + 2] > 160) {
                ink = true;
                break;
            }
        require(ink, "No dialogue pixels");
    };
    for (unsigned size = 0; size < 3; ++size) {
        for (unsigned labels : {0u, 512u}) {
            style = size | (75u << 2) | labels;
            draw(source, first);
            draw(other, second);
            if (first != second) {
                std::fprintf(stderr, "Label changed dialogue at %s, cue %u, size %u, labels %u\n",
                             key, source.begin, size, !!labels);
                std::exit(1);
            }
        }
    }
}
}

int main(int argc, char** argv) {
    require(argc == 2 || argc == 4, "Supply legacy or modern and optionally the two English packs");
    const bool legacy = !std::strcmp(argv[1], "legacy");
    require(legacy || !std::strcmp(argv[1], "modern"), "Unknown GL path");
    require(SDL_Init(SDL_INIT_VIDEO) == 0, "SDL video unavailable");
    const int w = legacy ? 800 : 1280, h = legacy ? 600 : 720;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, legacy ? 1 : 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, legacy ? 4 : 2);
    if (!legacy) SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    auto* window = SDL_CreateWindow("Caption test", 0, 0, w, h, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    require(window != nullptr, "OpenGL window unavailable");
    auto context = SDL_GL_CreateContext(window);
    require(context != nullptr, "OpenGL context unavailable");
    while (glGetError() != GL_NO_ERROR) {}
    glClearColor(.17f, .18f, .19f, 1);
    const Cue line{0, 1000, "Relay One", "Relay One to dispatch.|Call received.", 0};
    check("101", line, w, h, false);
    check("18-1", line, w, h, false);
    check("FILM", line, w, h, false);
    check("menu", line, w, h, true);
    std::printf("%s %dx%d synthetic=4\n", glGetString(GL_VERSION), w, h);
    for (int i = 2; i < argc; ++i) {
        const char* name = i == 2 ? "gp1" : "gp2";
        gp_sub::Pack pack;
        require(gp_sub::load(argv[i], name, pack), "Pack validation failed");
        unsigned total = 0, matches = 0;
        for (const auto& take : pack) for (const auto& c : take.cues) {
            ++total;
            const auto n = std::strlen(c.speaker);
            if (n && !std::strncmp(c.words, c.speaker, n)) {
                check(take.key, c, w, h, false);
                ++matches;
            }
        }
        require(matches != 0, "No matching spoken names in pack");
        std::printf("%s cues=%u matching=%u comparisons=%u\n", name, total, matches, 6 * matches);
    }
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
}
