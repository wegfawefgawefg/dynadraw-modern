#include "app/App.hpp"

#include <algorithm>
#include <cstddef>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <iostream>

#include "io/PostScript.hpp"

namespace dynadraw {
namespace {

bool closeFloat(float a, float b, float epsilon) {
    return std::fabs(a - b) <= epsilon;
}

bool drawSettingsEqual(const DrawSettings& a, const DrawSettings& b) {
    return closeFloat(a.mass, b.mass, 0.0001f) &&
           closeFloat(a.drag, b.drag, 0.0001f) &&
           closeFloat(a.width, b.width, 0.0001f) &&
           (a.fixed_angle == b.fixed_angle) &&
           (a.feel.use_fixed_timestep == b.feel.use_fixed_timestep) &&
           closeFloat(static_cast<float>(a.feel.fixed_timestep_seconds), static_cast<float>(b.feel.fixed_timestep_seconds), 0.000001f) &&
           (a.feel.max_substeps == b.feel.max_substeps) &&
           closeFloat(a.feel.adaptive_distance_scale, b.feel.adaptive_distance_scale, 0.001f) &&
           closeFloat(a.feel.input_smoothing, b.feel.input_smoothing, 0.001f) &&
           closeFloat(a.feel.velocity_width_scale, b.feel.velocity_width_scale, 0.001f);
}

}  // namespace

App::App(const LaunchOptions& options)
    : launch_options_(options),
      settings_(makePreset(options.profile)),
      width_px_(options.width),
      height_px_(options.height) {}

bool App::init() {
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

void App::shutdown() {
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

void App::run() {
    const double perf_frequency = static_cast<double>(SDL_GetPerformanceFrequency());
    Uint64 previous_counter = SDL_GetPerformanceCounter();

    while (running_) {
        processEvents();

        const Uint64 now_counter = SDL_GetPerformanceCounter();
        double frame_seconds = static_cast<double>(now_counter - previous_counter) / perf_frequency;
        previous_counter = now_counter;
        frame_seconds = std::clamp(frame_seconds, 0.0, 0.050);

        updateStroke(frame_seconds);
        render();
    }
}

void App::clearScreen() {
    polys_.clear();
    warned_out_of_polys_ = false;
    stroke_lengths_.clear();
    redo_strokes_.clear();
    active_stroke_start_ = 0;
    active_stroke_open_ = false;
}

void App::startStroke() {
    const Vec2 world = mouseToWorld(mouse_x_, mouse_y_);
    stroke_model_.beginStroke(world);
    smoothed_target_ = world;
    has_smoothed_target_ = true;
    draw_accumulator_seconds_ = 0.0;
    active_stroke_start_ = polys_.size();
    active_stroke_open_ = true;
}

void App::finalizeStroke() {
    if (!active_stroke_open_) {
        return;
    }

    active_stroke_open_ = false;
    if (polys_.size() <= active_stroke_start_) {
        return;
    }

    stroke_lengths_.push_back(polys_.size() - active_stroke_start_);
    redo_strokes_.clear();
}

void App::resetStrokeRuntime() {
    draw_accumulator_seconds_ = 0.0;
    has_smoothed_target_ = false;
}

bool App::appendStrokeStep(const Vec2& target) {
    if (polys_.size() >= kMaxPolygons) {
        if (!warned_out_of_polys_) {
            std::cerr << "out of polys - increase kMaxPolygons\n";
            warned_out_of_polys_ = true;
        }
        return false;
    }

    Quad quad{};
    if (!stroke_model_.step(target, settings_.draw, &quad)) {
        return false;
    }

    polys_.push_back(quad);
    return true;
}

void App::applyPreset(Profile profile) {
    settings_ = makePreset(profile);
    resetStrokeRuntime();
    updateWindowTitle();
}

void App::undoLastStroke() {
    if (left_pressed_ || stroke_lengths_.empty()) {
        return;
    }

    const std::size_t undo_count = stroke_lengths_.back();
    stroke_lengths_.pop_back();
    if (undo_count == 0 || undo_count > polys_.size()) {
        return;
    }

    std::vector<Quad> undone;
    undone.reserve(undo_count);
    const auto erase_begin = polys_.end() - static_cast<std::ptrdiff_t>(undo_count);
    undone.insert(undone.end(), erase_begin, polys_.end());
    polys_.erase(erase_begin, polys_.end());
    redo_strokes_.push_back(std::move(undone));
    warned_out_of_polys_ = false;
    updateWindowTitle();
}

void App::redoLastStroke() {
    if (left_pressed_ || redo_strokes_.empty()) {
        return;
    }

    std::vector<Quad> redone = std::move(redo_strokes_.back());
    redo_strokes_.pop_back();
    if (redone.empty()) {
        return;
    }

    if (polys_.size() + redone.size() > kMaxPolygons) {
        std::cerr << "redo skipped: too many polygons for buffer\n";
        return;
    }

    polys_.insert(polys_.end(), redone.begin(), redone.end());
    stroke_lengths_.push_back(redone.size());
    updateWindowTitle();
}

void App::refreshCustomizationState() {
    const DrawSettings preset_draw = makePreset(settings_.base_profile).draw;
    settings_.customized = !drawSettingsEqual(settings_.draw, preset_draw);
}

float App::parameterFromMouseX(int x) const {
    if (width_px_ <= kSliderLeft) {
        return 0.0f;
    }

    const float p = static_cast<float>(x - kSliderLeft) / static_cast<float>(width_px_ - kSliderLeft);
    return std::clamp(p, 0.0f, 1.0f);
}

float App::mouseBottomY(int y_top) const {
    return static_cast<float>(height_px_ - y_top);
}

Vec2 App::mouseToWorld(int x_top, int y_top) const {
    const float x_norm = static_cast<float>(x_top) / static_cast<float>(std::max(1, width_px_));
    const float y_norm = mouseBottomY(y_top) / static_cast<float>(std::max(1, height_px_));
    return {
        x_norm * kCanvasXMax,
        y_norm * kCanvasYMax,
    };
}

SDL_FPoint App::worldToScreen(const Vec2& point) const {
    const float x = (point.x / kCanvasXMax) * static_cast<float>(width_px_);
    const float y_bottom = (point.y / kCanvasYMax) * static_cast<float>(height_px_);
    const float y = static_cast<float>(height_px_) - y_bottom;
    return {x, y};
}

void App::processEvents() {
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
                    settings_.draw.fixed_angle = !settings_.draw.fixed_angle;
                    refreshCustomizationState();
                    updateWindowTitle();
                }
                break;
            case SDL_MOUSEBUTTONUP:
                mouse_x_ = event.button.x;
                mouse_y_ = event.button.y;
                if (event.button.button == SDL_BUTTON_LEFT) {
                    if (left_mode_ == LeftMode::Drawing) {
                        finalizeStroke();
                    }
                    left_pressed_ = false;
                    left_mode_ = LeftMode::None;
                    resetStrokeRuntime();
                }
                break;
            case SDL_KEYDOWN:
                if (event.key.repeat != 0) {
                    break;
                }
                if ((event.key.keysym.mod & KMOD_CTRL) != 0) {
                    if (event.key.keysym.sym == SDLK_z) {
                        if ((event.key.keysym.mod & KMOD_SHIFT) != 0) {
                            redoLastStroke();
                        } else {
                            undoLastStroke();
                        }
                        break;
                    }
                    if (event.key.keysym.sym == SDLK_y) {
                        redoLastStroke();
                        break;
                    }
                }

                switch (event.key.keysym.sym) {
                    case SDLK_ESCAPE:
                    case SDLK_q:
                        running_ = false;
                        break;
                    case SDLK_UP:
                        settings_.draw.width *= kSqrt2;
                        refreshCustomizationState();
                        updateWindowTitle();
                        break;
                    case SDLK_DOWN:
                        settings_.draw.width /= kSqrt2;
                        refreshCustomizationState();
                        updateWindowTitle();
                        break;
                    case SDLK_c:
                        clearScreen();
                        break;
                    case SDLK_s:
                        savePolysToPostScript("dynadraw.ps", polys_);
                        break;
                    case SDLK_f:
                        settings_.draw.fixed_angle = !settings_.draw.fixed_angle;
                        refreshCustomizationState();
                        updateWindowTitle();
                        break;
                    case SDLK_1:
                        applyPreset(Profile::Pure);
                        break;
                    case SDLK_2:
                        applyPreset(Profile::Modern);
                        break;
                    case SDLK_p:
                        applyPreset(nextProfile(settings_.base_profile));
                        break;
                    case SDLK_r:
                        settings_.draw = makePreset(settings_.base_profile).draw;
                        refreshCustomizationState();
                        resetStrokeRuntime();
                        updateWindowTitle();
                        break;
                    case SDLK_t:
                        settings_.draw.feel.use_fixed_timestep = !settings_.draw.feel.use_fixed_timestep;
                        refreshCustomizationState();
                        updateWindowTitle();
                        break;
                    case SDLK_LEFTBRACKET:
                        settings_.draw.feel.input_smoothing = std::clamp(settings_.draw.feel.input_smoothing - 0.05f, 0.0f, 0.95f);
                        refreshCustomizationState();
                        updateWindowTitle();
                        break;
                    case SDLK_RIGHTBRACKET:
                        settings_.draw.feel.input_smoothing = std::clamp(settings_.draw.feel.input_smoothing + 0.05f, 0.0f, 0.95f);
                        refreshCustomizationState();
                        updateWindowTitle();
                        break;
                    case SDLK_COMMA:
                        settings_.draw.feel.adaptive_distance_scale = std::clamp(settings_.draw.feel.adaptive_distance_scale - 20.0f, 20.0f, 1000.0f);
                        refreshCustomizationState();
                        updateWindowTitle();
                        break;
                    case SDLK_PERIOD:
                        settings_.draw.feel.adaptive_distance_scale = std::clamp(settings_.draw.feel.adaptive_distance_scale + 20.0f, 20.0f, 1000.0f);
                        refreshCustomizationState();
                        updateWindowTitle();
                        break;
                    case SDLK_n:
                        settings_.draw.feel.max_substeps = std::clamp(settings_.draw.feel.max_substeps - 1, 1, 64);
                        refreshCustomizationState();
                        updateWindowTitle();
                        break;
                    case SDLK_m:
                        settings_.draw.feel.max_substeps = std::clamp(settings_.draw.feel.max_substeps + 1, 1, 64);
                        refreshCustomizationState();
                        updateWindowTitle();
                        break;
                    case SDLK_MINUS:
                        settings_.draw.feel.velocity_width_scale = std::clamp(settings_.draw.feel.velocity_width_scale - 0.05f, 0.2f, 2.0f);
                        refreshCustomizationState();
                        updateWindowTitle();
                        break;
                    case SDLK_EQUALS:
                    case SDLK_PLUS:
                        settings_.draw.feel.velocity_width_scale = std::clamp(settings_.draw.feel.velocity_width_scale + 0.05f, 0.2f, 2.0f);
                        refreshCustomizationState();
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

void App::updateStroke(double frame_seconds) {
    if (!left_pressed_) {
        resetStrokeRuntime();
        return;
    }

    if (left_mode_ == LeftMode::MassSlider) {
        const float p = parameterFromMouseX(mouse_x_);
        if (std::fabs(p - settings_.draw.mass) > 0.00001f) {
            settings_.draw.mass = p;
            refreshCustomizationState();
            updateWindowTitle();
        }
        resetStrokeRuntime();
        return;
    }

    if (left_mode_ == LeftMode::DragSlider) {
        const float p = parameterFromMouseX(mouse_x_);
        if (std::fabs(p - settings_.draw.drag) > 0.00001f) {
            settings_.draw.drag = p;
            refreshCustomizationState();
            updateWindowTitle();
        }
        resetStrokeRuntime();
        return;
    }

    if (left_mode_ != LeftMode::Drawing) {
        resetStrokeRuntime();
        return;
    }

    const Vec2 raw_target = mouseToWorld(mouse_x_, mouse_y_);
    if (!has_smoothed_target_) {
        smoothed_target_ = raw_target;
        has_smoothed_target_ = true;
    } else {
        const float smoothing = std::clamp(settings_.draw.feel.input_smoothing, 0.0f, 0.95f);
        const float alpha = 1.0f - smoothing;
        smoothed_target_.x += (raw_target.x - smoothed_target_.x) * alpha;
        smoothed_target_.y += (raw_target.y - smoothed_target_.y) * alpha;
    }

    if (settings_.draw.feel.use_fixed_timestep) {
        const double dt = std::max(0.0005, settings_.draw.feel.fixed_timestep_seconds);
        draw_accumulator_seconds_ += frame_seconds;

        int safety_counter = 0;
        while (draw_accumulator_seconds_ >= dt && safety_counter < 128) {
            appendStrokeStep(smoothed_target_);
            draw_accumulator_seconds_ -= dt;
            ++safety_counter;
        }

        if (safety_counter == 128) {
            draw_accumulator_seconds_ = 0.0;
        }
        return;
    }

    draw_accumulator_seconds_ = 0.0;
    const Vec2 current = stroke_model_.currentPosition();
    const float dx = smoothed_target_.x - current.x;
    const float dy = smoothed_target_.y - current.y;
    const float dist = std::sqrt((dx * dx) + (dy * dy));

    const int max_steps = std::max(1, settings_.draw.feel.max_substeps);
    const int substeps = std::clamp(static_cast<int>(dist * settings_.draw.feel.adaptive_distance_scale), 1, max_steps);
    for (int i = 0; i < substeps; ++i) {
        appendStrokeStep(smoothed_target_);
    }
}

void App::render() {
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
    const int mass_x_raw = kSliderLeft + static_cast<int>(settings_.draw.mass * static_cast<float>(slider_range));
    const int drag_x_raw = kSliderLeft + static_cast<int>(settings_.draw.drag * static_cast<float>(slider_range));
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

void App::updateWindowTitle() {
    char title[512];
    std::snprintf(
        title,
        sizeof(title),
        "dynadraw-modern | %s%s | %s | mass %.3f drag %.3f width %.3f | smooth %.2f sub %d scale %.0f wvel %.2f | angle %s",
        profileName(settings_.base_profile),
        settings_.customized ? "+custom" : "",
        settings_.draw.feel.use_fixed_timestep ? "fixed-step" : "adaptive",
        settings_.draw.mass,
        settings_.draw.drag,
        settings_.draw.width,
        settings_.draw.feel.input_smoothing,
        settings_.draw.feel.max_substeps,
        settings_.draw.feel.adaptive_distance_scale,
        settings_.draw.feel.velocity_width_scale,
        settings_.draw.fixed_angle ? "fixed" : "velocity"
    );
    const std::size_t len = std::strlen(title);
    std::snprintf(
        title + len,
        sizeof(title) - len,
        " | undo %zu redo %zu",
        stroke_lengths_.size(),
        redo_strokes_.size()
    );
    SDL_SetWindowTitle(window_, title);
}

}  // namespace dynadraw
