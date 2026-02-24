#pragma once

#include <SDL.h>

#include <cstddef>
#include <vector>

#include "cli/Options.hpp"
#include "core/Model.hpp"

namespace dynadraw {

enum class LeftMode {
    None,
    MassSlider,
    DragSlider,
    Drawing,
};

class App {
public:
    explicit App(const LaunchOptions& options);

    bool init();
    void run();
    void shutdown();

private:
    void processEvents();
    void updateStroke(double frame_seconds);
    void render();

    void clearScreen();
    void startStroke();
    void finalizeStroke();
    void resetStrokeRuntime();
    bool appendStrokeStep(const Vec2& target);
    void undoLastStroke();
    void redoLastStroke();

    void applyPreset(Profile profile);
    void refreshCustomizationState();
    void updateWindowTitle();

    float parameterFromMouseX(int x) const;
    float mouseBottomY(int y_top) const;
    Vec2 mouseToWorld(int x_top, int y_top) const;
    SDL_FPoint worldToScreen(const Vec2& point) const;

    LaunchOptions launch_options_{};
    SettingsState settings_{};

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;

    int width_px_ = kInitialWindowWidth;
    int height_px_ = kInitialWindowHeight;

    bool running_ = true;
    bool left_pressed_ = false;
    LeftMode left_mode_ = LeftMode::None;

    int mouse_x_ = 0;
    int mouse_y_ = 0;

    std::vector<Quad> polys_;
    bool warned_out_of_polys_ = false;
    std::vector<std::size_t> stroke_lengths_;
    std::vector<std::vector<Quad>> redo_strokes_;
    std::size_t active_stroke_start_ = 0;
    bool active_stroke_open_ = false;

    StrokeModel stroke_model_{};
    double draw_accumulator_seconds_ = 0.0;
    Vec2 smoothed_target_{};
    bool has_smoothed_target_ = false;
};

}  // namespace dynadraw
