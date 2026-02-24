#pragma once

#include <array>
#include <cstddef>

namespace dynadraw {

constexpr int kInitialWindowWidth = 1000;
constexpr int kInitialWindowHeight = 700;
constexpr int kSliderHeight = 15;
constexpr int kSliderLeft = 200;
constexpr std::size_t kMaxPolygons = 50000;
constexpr float kCanvasXMax = 1.25f;
constexpr float kCanvasYMax = 1.0f;
constexpr float kMinEpsilon = 0.000001f;
constexpr float kSqrt2 = 1.41421356237f;
constexpr double kOriginalTimeSliceSeconds = 0.005;

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct Quad {
    std::array<Vec2, 4> vertices{};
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
};

enum class Profile {
    Pure,
    Modern,
};

struct FeelSettings {
    bool use_fixed_timestep = true;
    double fixed_timestep_seconds = kOriginalTimeSliceSeconds;
    int max_substeps = 8;
    float adaptive_distance_scale = 180.0f;
    float input_smoothing = 0.0f;
    float velocity_width_scale = 1.0f;
};

struct DrawSettings {
    float mass = 0.5f;
    float drag = 0.15f;
    float width = 1.5f;
    bool fixed_angle = true;
    FeelSettings feel{};
};

struct SettingsState {
    DrawSettings draw{};
    Profile base_profile = Profile::Pure;
    bool customized = false;
};

SettingsState makePreset(Profile profile);
Profile nextProfile(Profile profile);
const char* profileName(Profile profile);
bool parseProfileName(const char* text, Profile* out_profile);

float clamp01(float value);

class StrokeModel {
public:
    void beginStroke(const Vec2& start);
    bool step(const Vec2& target, const DrawSettings& settings, Quad* out_quad);
    Vec2 currentPosition() const;

private:
    bool applyFilter(const Vec2& target, const DrawSettings& settings);
    bool buildSegment(const DrawSettings& settings, Quad* out_quad);

    Filter filter_{};
    float old_delx_ = 0.0f;
    float old_dely_ = 0.0f;
};

}  // namespace dynadraw
