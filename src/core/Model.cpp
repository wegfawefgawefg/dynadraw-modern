#include "core/Model.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace dynadraw {
namespace {

float flerp(float f0, float f1, float p) {
    return (f0 * (1.0f - p)) + (f1 * p);
}

}  // namespace

float clamp01(float value) {
    return std::clamp(value, 0.0f, 1.0f);
}

SettingsState makePreset(Profile profile) {
    SettingsState state{};
    state.base_profile = profile;
    state.customized = false;

    if (profile == Profile::Pure) {
        state.draw.mass = 0.5f;
        state.draw.drag = 0.15f;
        state.draw.width = 1.5f;
        state.draw.fixed_angle = true;
        state.draw.feel.use_fixed_timestep = true;
        state.draw.feel.fixed_timestep_seconds = kOriginalTimeSliceSeconds;
        state.draw.feel.max_substeps = 8;
        state.draw.feel.adaptive_distance_scale = 180.0f;
        state.draw.feel.input_smoothing = 0.0f;
        state.draw.feel.velocity_width_scale = 1.0f;
        return state;
    }

    state.draw.mass = 0.5f;
    state.draw.drag = 0.15f;
    state.draw.width = 1.5f;
    state.draw.fixed_angle = true;
    state.draw.feel.use_fixed_timestep = false;
    state.draw.feel.fixed_timestep_seconds = kOriginalTimeSliceSeconds;
    state.draw.feel.max_substeps = 10;
    state.draw.feel.adaptive_distance_scale = 220.0f;
    state.draw.feel.input_smoothing = 0.35f;
    state.draw.feel.velocity_width_scale = 0.75f;
    return state;
}

Profile nextProfile(Profile profile) {
    return (profile == Profile::Pure) ? Profile::Modern : Profile::Pure;
}

const char* profileName(Profile profile) {
    return (profile == Profile::Pure) ? "pure" : "modern";
}

bool parseProfileName(const char* text, Profile* out_profile) {
    if (text == nullptr || out_profile == nullptr) {
        return false;
    }

    if (std::strcmp(text, "pure") == 0) {
        *out_profile = Profile::Pure;
        return true;
    }
    if (std::strcmp(text, "modern") == 0) {
        *out_profile = Profile::Modern;
        return true;
    }
    return false;
}

void StrokeModel::beginStroke(const Vec2& start) {
    filter_.curx = start.x;
    filter_.cury = start.y;
    filter_.lastx = start.x;
    filter_.lasty = start.y;
    filter_.velx = 0.0f;
    filter_.vely = 0.0f;
    filter_.vel = 0.0f;
    filter_.accx = 0.0f;
    filter_.accy = 0.0f;
    filter_.acc = 0.0f;
    old_delx_ = 0.0f;
    old_dely_ = 0.0f;
}

bool StrokeModel::step(const Vec2& target, const DrawSettings& settings, Quad* out_quad) {
    if (out_quad == nullptr) {
        return false;
    }
    if (!applyFilter(target, settings)) {
        return false;
    }
    return buildSegment(settings, out_quad);
}

Vec2 StrokeModel::currentPosition() const {
    return {filter_.curx, filter_.cury};
}

bool StrokeModel::applyFilter(const Vec2& target, const DrawSettings& settings) {
    const float mass = flerp(1.0f, 160.0f, clamp01(settings.mass));
    const float drag = flerp(0.0f, 0.5f, settings.drag * settings.drag);

    const float fx = target.x - filter_.curx;
    const float fy = target.y - filter_.cury;
    filter_.acc = std::sqrt((fx * fx) + (fy * fy));
    if (filter_.acc < kMinEpsilon) {
        return false;
    }

    filter_.accx = fx / mass;
    filter_.accy = fy / mass;

    filter_.velx += filter_.accx;
    filter_.vely += filter_.accy;
    filter_.vel = std::sqrt((filter_.velx * filter_.velx) + (filter_.vely * filter_.vely));

    filter_.angx = -filter_.vely;
    filter_.angy = filter_.velx;
    if (filter_.vel < kMinEpsilon) {
        return false;
    }

    filter_.angx /= filter_.vel;
    filter_.angy /= filter_.vel;
    if (settings.fixed_angle) {
        filter_.angx = 0.6f;
        filter_.angy = 0.2f;
    }

    filter_.velx *= (1.0f - drag);
    filter_.vely *= (1.0f - drag);

    filter_.lastx = filter_.curx;
    filter_.lasty = filter_.cury;
    filter_.curx += filter_.velx;
    filter_.cury += filter_.vely;

    return true;
}

bool StrokeModel::buildSegment(const DrawSettings& settings, Quad* out_quad) {
    float wid = (0.04f - (filter_.vel * settings.feel.velocity_width_scale)) * settings.width;
    if (wid < 0.00001f) {
        wid = 0.00001f;
    }

    const float delx = filter_.angx * wid;
    const float dely = filter_.angy * wid;

    const float px = filter_.lastx;
    const float py = filter_.lasty;
    const float nx = filter_.curx;
    const float ny = filter_.cury;

    out_quad->vertices[0] = {px + old_delx_, py + old_dely_};
    out_quad->vertices[1] = {px - old_delx_, py - old_dely_};
    out_quad->vertices[2] = {nx - delx, ny - dely};
    out_quad->vertices[3] = {nx + delx, ny + dely};

    old_delx_ = delx;
    old_dely_ = dely;
    return true;
}

}  // namespace dynadraw
