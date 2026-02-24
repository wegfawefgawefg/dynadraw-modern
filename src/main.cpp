#include <SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr int kInitialWindowWidth = 1000;
constexpr int kInitialWindowHeight = 700;
constexpr int kSliderHeight = 15;
constexpr int kSliderLeft = 200;
constexpr std::size_t kMaxPolygons = 50000;
constexpr float kCanvasXMax = 1.25f;
constexpr float kCanvasYMax = 1.0f;
constexpr float kMinEpsilon = 0.000001f;
constexpr float kSqrt2 = 1.41421356237f;
constexpr double kStrokeTimeSliceSeconds = 0.005;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Filter {
    float curx = 0.0f;
    float cury = 0.0f;
    float velx = 0.0f;
    float vely = 0.0f;
    float vel = 0.0f;
    float accx = 0.0f;
    float accy = 0.0f;
    float acc = 0.0f;
    float angx = 0.0f;
    float angy = 0.0f;
    float lastx = 0.0f;
    float lasty = 0.0f;
    bool fixed_angle = true;
};

struct Quad {
    std::array<Vec2, 4> vertices{};
};

struct LaunchOptions {
    int width = kInitialWindowWidth;
    int height = kInitialWindowHeight;
    bool floating = false;
    bool fullscreen = false;
    bool resizable = true;
};

enum class LeftMode {
    None,
    MassSlider,
    DragSlider,
    Drawing,
};

enum class ParseResult {
    Ok,
    Help,
    Error,
};

float flerp(float f0, float f1, float p) {
    return (f0 * (1.0f - p)) + (f1 * p);
}

class DynadrawApp {
public:
    explicit DynadrawApp(const LaunchOptions& options);

    bool init();
    void run();
    void shutdown();

private:
    void processEvents();
    void updateDragAction(double frame_seconds);
    void render();

    void clearScreen();
    void startStroke();
    void updateWindowTitle();

    float parameterFromMouseX(int x) const;
    float mouseBottomY(int y_top) const;
    Vec2 mouseToWorld(int x_top, int y_top) const;
    SDL_FPoint worldToScreen(const Vec2& point) const;

    bool filterApply(const Vec2& target);
    void drawSegment();
    bool savePolys(const std::string& path) const;

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    LaunchOptions launch_options_{};

    int width_px_ = kInitialWindowWidth;
    int height_px_ = kInitialWindowHeight;

    bool running_ = true;
    bool left_pressed_ = false;
    LeftMode left_mode_ = LeftMode::None;

    int mouse_x_ = 0;
    int mouse_y_ = 0;

    float init_width_ = 1.5f;
    float width_ = init_width_;

    float cur_mass_ = 0.5f;
    float cur_drag_ = 0.15f;

    float old_delx_ = 0.0f;
    float old_dely_ = 0.0f;

    Filter mouse_filter_{};
    std::vector<Quad> polys_;
    bool warned_out_of_polys_ = false;
    double draw_accumulator_seconds_ = 0.0;
};

bool parsePositiveInt(const std::string& value, int* out) {
    try {
        const int parsed = std::stoi(value);
        if (parsed <= 0) {
            return false;
        }
        *out = parsed;
        return true;
    } catch (const std::invalid_argument&) {
        return false;
    } catch (const std::out_of_range&) {
        return false;
    }
}

bool parseSizeString(const std::string& value, int* width, int* height) {
    const std::size_t x_pos = value.find('x');
    if (x_pos == std::string::npos) {
        return false;
    }
    const std::string w = value.substr(0, x_pos);
    const std::string h = value.substr(x_pos + 1);
    return parsePositiveInt(w, width) && parsePositiveInt(h, height);
}

void printUsage(const char* argv0) {
    std::cerr << "Usage: " << argv0 << " [options]\n";
    std::cerr << "  --size WxH       Set initial window size (example: 1280x720)\n";
    std::cerr << "  --width N        Set initial window width\n";
    std::cerr << "  --height N       Set initial window height\n";
    std::cerr << "  --fullscreen     Start fullscreen desktop mode\n";
    std::cerr << "  --windowed       Force windowed mode\n";
    std::cerr << "  --floating       Keep window always on top\n";
    std::cerr << "  --no-resize      Disable resizing\n";
    std::cerr << "  -h, --help       Show this help\n";
}

ParseResult parseArgs(int argc, char** argv, LaunchOptions* options) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];

        if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return ParseResult::Help;
        }
        if (arg == "--fullscreen") {
            options->fullscreen = true;
            continue;
        }
        if (arg == "--windowed") {
            options->fullscreen = false;
            continue;
        }
        if (arg == "--floating") {
            options->floating = true;
            continue;
        }
        if (arg == "--no-resize") {
            options->resizable = false;
            continue;
        }
        if (arg.rfind("--size=", 0) == 0) {
            if (!parseSizeString(arg.substr(7), &options->width, &options->height)) {
                std::cerr << "invalid value for --size: " << arg.substr(7) << "\n";
                return ParseResult::Error;
            }
            continue;
        }
        if (arg == "--size") {
            if (i + 1 >= argc || !parseSizeString(argv[i + 1], &options->width, &options->height)) {
                std::cerr << "missing/invalid value for --size\n";
                return ParseResult::Error;
            }
            ++i;
            continue;
        }
        if (arg.rfind("--width=", 0) == 0) {
            if (!parsePositiveInt(arg.substr(8), &options->width)) {
                std::cerr << "invalid value for --width: " << arg.substr(8) << "\n";
                return ParseResult::Error;
            }
            continue;
        }
        if (arg == "--width") {
            if (i + 1 >= argc || !parsePositiveInt(argv[i + 1], &options->width)) {
                std::cerr << "missing/invalid value for --width\n";
                return ParseResult::Error;
            }
            ++i;
            continue;
        }
        if (arg.rfind("--height=", 0) == 0) {
            if (!parsePositiveInt(arg.substr(9), &options->height)) {
                std::cerr << "invalid value for --height: " << arg.substr(9) << "\n";
                return ParseResult::Error;
            }
            continue;
        }
        if (arg == "--height") {
            if (i + 1 >= argc || !parsePositiveInt(argv[i + 1], &options->height)) {
                std::cerr << "missing/invalid value for --height\n";
                return ParseResult::Error;
            }
            ++i;
            continue;
        }

        std::cerr << "unknown option: " << arg << "\n";
        printUsage(argv[0]);
        return ParseResult::Error;
    }

    return ParseResult::Ok;
}

DynadrawApp::DynadrawApp(const LaunchOptions& options)
    : launch_options_(options),
      width_px_(options.width),
      height_px_(options.height) {}

bool DynadrawApp::init() {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return false;
    }

    Uint32 window_flags = 0;
    if (launch_options_.resizable) {
        window_flags |= SDL_WINDOW_RESIZABLE;
    }
    if (launch_options_.fullscreen) {
        window_flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }
    if (launch_options_.floating) {
        window_flags |= SDL_WINDOW_ALWAYS_ON_TOP;
    }

    window_ = SDL_CreateWindow(
        "dynadraw-modern",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        width_px_,
        height_px_,
        window_flags
    );
    if (window_ == nullptr) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        return false;
    }

    renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (renderer_ == nullptr) {
        renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);
    }
    if (renderer_ == nullptr) {
        std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << "\n";
        return false;
    }

    SDL_GetWindowSize(window_, &width_px_, &height_px_);
    polys_.reserve(kMaxPolygons);
    clearScreen();
    updateWindowTitle();
    return true;
}

void DynadrawApp::shutdown() {
    if (renderer_ != nullptr) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_ != nullptr) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    SDL_Quit();
}

void DynadrawApp::run() {
    const double perf_frequency = static_cast<double>(SDL_GetPerformanceFrequency());
    Uint64 previous_counter = SDL_GetPerformanceCounter();

    while (running_) {
        processEvents();
        const Uint64 now_counter = SDL_GetPerformanceCounter();
        double frame_seconds = static_cast<double>(now_counter - previous_counter) / perf_frequency;
        previous_counter = now_counter;
        frame_seconds = std::clamp(frame_seconds, 0.0, 0.050);

        updateDragAction(frame_seconds);
        render();
    }
}

void DynadrawApp::clearScreen() {
    polys_.clear();
    warned_out_of_polys_ = false;
}

void DynadrawApp::startStroke() {
    const Vec2 world = mouseToWorld(mouse_x_, mouse_y_);
    mouse_filter_.curx = world.x;
    mouse_filter_.cury = world.y;
    mouse_filter_.lastx = world.x;
    mouse_filter_.lasty = world.y;
    mouse_filter_.velx = 0.0f;
    mouse_filter_.vely = 0.0f;
    mouse_filter_.vel = 0.0f;
    mouse_filter_.accx = 0.0f;
    mouse_filter_.accy = 0.0f;
    mouse_filter_.acc = 0.0f;
    old_delx_ = 0.0f;
    old_dely_ = 0.0f;
    draw_accumulator_seconds_ = 0.0;
}

float DynadrawApp::parameterFromMouseX(int x) const {
    if (width_px_ <= kSliderLeft) {
        return 0.0f;
    }

    const float p = static_cast<float>(x - kSliderLeft) / static_cast<float>(width_px_ - kSliderLeft);
    return std::clamp(p, 0.0f, 1.0f);
}

float DynadrawApp::mouseBottomY(int y_top) const {
    return static_cast<float>(height_px_ - y_top);
}

Vec2 DynadrawApp::mouseToWorld(int x_top, int y_top) const {
    const float x_norm = static_cast<float>(x_top) / static_cast<float>(std::max(1, width_px_));
    const float y_norm = mouseBottomY(y_top) / static_cast<float>(std::max(1, height_px_));
    return {
        x_norm * kCanvasXMax,
        y_norm * kCanvasYMax,
    };
}

SDL_FPoint DynadrawApp::worldToScreen(const Vec2& point) const {
    const float x = (point.x / kCanvasXMax) * static_cast<float>(width_px_);
    const float y_bottom = (point.y / kCanvasYMax) * static_cast<float>(height_px_);
    const float y = static_cast<float>(height_px_) - y_bottom;
    return {x, y};
}

bool DynadrawApp::filterApply(const Vec2& target) {
    const float mass = flerp(1.0f, 160.0f, cur_mass_);
    const float drag = flerp(0.0f, 0.5f, cur_drag_ * cur_drag_);

    const float fx = target.x - mouse_filter_.curx;
    const float fy = target.y - mouse_filter_.cury;
    mouse_filter_.acc = std::sqrt((fx * fx) + (fy * fy));
    if (mouse_filter_.acc < kMinEpsilon) {
        return false;
    }

    mouse_filter_.accx = fx / mass;
    mouse_filter_.accy = fy / mass;

    mouse_filter_.velx += mouse_filter_.accx;
    mouse_filter_.vely += mouse_filter_.accy;
    mouse_filter_.vel = std::sqrt((mouse_filter_.velx * mouse_filter_.velx) + (mouse_filter_.vely * mouse_filter_.vely));

    mouse_filter_.angx = -mouse_filter_.vely;
    mouse_filter_.angy = mouse_filter_.velx;
    if (mouse_filter_.vel < kMinEpsilon) {
        return false;
    }

    mouse_filter_.angx /= mouse_filter_.vel;
    mouse_filter_.angy /= mouse_filter_.vel;
    if (mouse_filter_.fixed_angle) {
        mouse_filter_.angx = 0.6f;
        mouse_filter_.angy = 0.2f;
    }

    mouse_filter_.velx *= (1.0f - drag);
    mouse_filter_.vely *= (1.0f - drag);

    mouse_filter_.lastx = mouse_filter_.curx;
    mouse_filter_.lasty = mouse_filter_.cury;
    mouse_filter_.curx += mouse_filter_.velx;
    mouse_filter_.cury += mouse_filter_.vely;

    return true;
}

void DynadrawApp::drawSegment() {
    float wid = (0.04f - mouse_filter_.vel) * width_;
    if (wid < 0.00001f) {
        wid = 0.00001f;
    }

    const float delx = mouse_filter_.angx * wid;
    const float dely = mouse_filter_.angy * wid;

    if (polys_.size() >= kMaxPolygons) {
        if (!warned_out_of_polys_) {
            std::cerr << "out of polys - increase kMaxPolygons\n";
            warned_out_of_polys_ = true;
        }
        return;
    }

    Quad quad{};
    const float px = mouse_filter_.lastx;
    const float py = mouse_filter_.lasty;
    const float nx = mouse_filter_.curx;
    const float ny = mouse_filter_.cury;

    quad.vertices[0] = {px + old_delx_, py + old_dely_};
    quad.vertices[1] = {px - old_delx_, py - old_dely_};
    quad.vertices[2] = {nx - delx, ny - dely};
    quad.vertices[3] = {nx + delx, ny + dely};

    polys_.push_back(quad);
    old_delx_ = delx;
    old_dely_ = dely;
}

bool DynadrawApp::savePolys(const std::string& path) const {
    std::ofstream out(path, std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        std::cerr << "dynadraw: can't open output file [" << path << "]\n";
        return false;
    }

    out << "%!\n";
    out << (0.25f * 72.0f) << " " << ((11.0f - 0.75f) * 72.0f) << " translate\n";
    out << "-90 rotate\n";
    out << (8.0f * 72.0f) << " " << (8.0f * 72.0f) << " scale\n";
    out << "0.0 setgray\n";

    for (const Quad& quad : polys_) {
        out << "newpath\n";
        out << quad.vertices[0].x << " " << quad.vertices[0].y << " moveto\n";
        out << quad.vertices[1].x << " " << quad.vertices[1].y << " lineto\n";
        out << quad.vertices[2].x << " " << quad.vertices[2].y << " lineto\n";
        out << quad.vertices[3].x << " " << quad.vertices[3].y << " lineto\n";
        out << "closepath\n";
        out << "fill\n";
    }

    out << "showpage\n";
    std::cerr << "PostScript saved to " << path << "\n";
    return true;
}

void DynadrawApp::processEvents() {
    SDL_Event event;
    while (SDL_PollEvent(&event) != 0) {
        switch (event.type) {
            case SDL_QUIT:
                running_ = false;
                break;
            case SDL_WINDOWEVENT:
                if (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    width_px_ = event.window.data1;
                    height_px_ = event.window.data2;
                }
                break;
            case SDL_MOUSEMOTION:
                mouse_x_ = event.motion.x;
                mouse_y_ = event.motion.y;
                break;
            case SDL_MOUSEBUTTONDOWN:
                mouse_x_ = event.button.x;
                mouse_y_ = event.button.y;
                if (event.button.button == SDL_BUTTON_LEFT) {
                    left_pressed_ = true;
                    const float by = mouseBottomY(mouse_y_);
                    if (by > 0.0f && by < static_cast<float>(2 * kSliderHeight)) {
                        left_mode_ = (by > static_cast<float>(kSliderHeight)) ? LeftMode::MassSlider : LeftMode::DragSlider;
                    } else {
                        left_mode_ = LeftMode::Drawing;
                        startStroke();
                    }
                } else if (event.button.button == SDL_BUTTON_MIDDLE) {
                    clearScreen();
                } else if (event.button.button == SDL_BUTTON_RIGHT) {
                    mouse_filter_.fixed_angle = !mouse_filter_.fixed_angle;
                    updateWindowTitle();
                }
                break;
            case SDL_MOUSEBUTTONUP:
                mouse_x_ = event.button.x;
                mouse_y_ = event.button.y;
                if (event.button.button == SDL_BUTTON_LEFT) {
                    left_pressed_ = false;
                    left_mode_ = LeftMode::None;
                }
                break;
            case SDL_KEYDOWN:
                if (event.key.repeat != 0) {
                    break;
                }
                switch (event.key.keysym.sym) {
                    case SDLK_ESCAPE:
                    case SDLK_q:
                        running_ = false;
                        break;
                    case SDLK_UP:
                        init_width_ *= kSqrt2;
                        width_ = init_width_;
                        updateWindowTitle();
                        break;
                    case SDLK_DOWN:
                        init_width_ /= kSqrt2;
                        width_ = init_width_;
                        updateWindowTitle();
                        break;
                    case SDLK_c:
                        clearScreen();
                        break;
                    case SDLK_s:
                        savePolys("dynadraw.ps");
                        break;
                    case SDLK_f:
                        mouse_filter_.fixed_angle = !mouse_filter_.fixed_angle;
                        updateWindowTitle();
                        break;
                    default:
                        break;
                }
                break;
            default:
                break;
        }
    }
}

void DynadrawApp::updateDragAction(double frame_seconds) {
    if (!left_pressed_) {
        draw_accumulator_seconds_ = 0.0;
        return;
    }

    if (left_mode_ == LeftMode::MassSlider) {
        draw_accumulator_seconds_ = 0.0;
        const float p = parameterFromMouseX(mouse_x_);
        if (std::fabs(p - cur_mass_) > 0.00001f) {
            cur_mass_ = p;
            updateWindowTitle();
        }
        return;
    }

    if (left_mode_ == LeftMode::DragSlider) {
        draw_accumulator_seconds_ = 0.0;
        const float p = parameterFromMouseX(mouse_x_);
        if (std::fabs(p - cur_drag_) > 0.00001f) {
            cur_drag_ = p;
            updateWindowTitle();
        }
        return;
    }

    if (left_mode_ != LeftMode::Drawing) {
        draw_accumulator_seconds_ = 0.0;
        return;
    }

    draw_accumulator_seconds_ += frame_seconds;
    const Vec2 target = mouseToWorld(mouse_x_, mouse_y_);
    int safety_counter = 0;
    while (draw_accumulator_seconds_ >= kStrokeTimeSliceSeconds && safety_counter < 128) {
        if (filterApply(target)) {
            drawSegment();
        }
        draw_accumulator_seconds_ -= kStrokeTimeSliceSeconds;
        ++safety_counter;
    }
    if (safety_counter == 128) {
        draw_accumulator_seconds_ = 0.0;
    }
}

void DynadrawApp::render() {
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer_, 236, 236, 236, 255);
    SDL_RenderClear(renderer_);

#if SDL_VERSION_ATLEAST(2, 0, 18)
    static constexpr int indices[6] = {0, 1, 2, 0, 2, 3};
    SDL_Color stroke_color{0, 0, 0, 255};
    for (const Quad& quad : polys_) {
        SDL_Vertex vertices[4];
        for (int i = 0; i < 4; ++i) {
            vertices[i].position = worldToScreen(quad.vertices[i]);
            vertices[i].color = stroke_color;
            vertices[i].tex_coord = {0.0f, 0.0f};
        }
        SDL_RenderGeometry(renderer_, nullptr, vertices, 4, indices, 6);
    }
#else
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    for (const Quad& quad : polys_) {
        for (int i = 0; i < 4; ++i) {
            const SDL_FPoint p0 = worldToScreen(quad.vertices[i]);
            const SDL_FPoint p1 = worldToScreen(quad.vertices[(i + 1) % 4]);
            SDL_RenderDrawLineF(renderer_, p0.x, p0.y, p1.x, p1.y);
        }
    }
#endif

    const int slider_top = height_px_ - (2 * kSliderHeight);

    SDL_SetRenderDrawColor(renderer_, 214, 214, 214, 255);
    SDL_Rect slider_area{0, slider_top, width_px_, 2 * kSliderHeight};
    SDL_RenderFillRect(renderer_, &slider_area);

    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderDrawLine(renderer_, kSliderLeft, slider_top, kSliderLeft, height_px_);
    SDL_RenderDrawLine(renderer_, 0, slider_top, width_px_, slider_top);
    SDL_RenderDrawLine(renderer_, 0, slider_top + kSliderHeight, width_px_, slider_top + kSliderHeight);

    const int slider_range = std::max(1, width_px_ - kSliderLeft);
    const int mass_x_raw = kSliderLeft + static_cast<int>(cur_mass_ * static_cast<float>(slider_range));
    const int drag_x_raw = kSliderLeft + static_cast<int>(cur_drag_ * static_cast<float>(slider_range));
    const int marker_max_x = std::max(0, width_px_ - 4);
    const int mass_x = std::clamp(mass_x_raw, 0, marker_max_x);
    const int drag_x = std::clamp(drag_x_raw, 0, marker_max_x);

    SDL_SetRenderDrawColor(renderer_, 28, 120, 220, 255);
    SDL_Rect mass_marker{mass_x, slider_top, 4, kSliderHeight};
    SDL_Rect drag_marker{drag_x, slider_top + kSliderHeight, 4, kSliderHeight};
    SDL_RenderFillRect(renderer_, &mass_marker);
    SDL_RenderFillRect(renderer_, &drag_marker);

    SDL_RenderPresent(renderer_);
}

void DynadrawApp::updateWindowTitle() {
    char title[256];
    std::snprintf(
        title,
        sizeof(title),
        "dynadraw-modern | mass %.3f drag %.3f width %.3f | angle %s",
        cur_mass_,
        cur_drag_,
        init_width_,
        mouse_filter_.fixed_angle ? "fixed" : "velocity"
    );
    SDL_SetWindowTitle(window_, title);
}

}  // namespace

int main(int argc, char** argv) {
    LaunchOptions options;
    const ParseResult parse_result = parseArgs(argc, argv, &options);
    if (parse_result == ParseResult::Help) {
        return 0;
    }
    if (parse_result == ParseResult::Error) {
        return 1;
    }

    DynadrawApp app(options);
    if (!app.init()) {
        app.shutdown();
        return 1;
    }

    app.run();
    app.shutdown();
    return 0;
}
