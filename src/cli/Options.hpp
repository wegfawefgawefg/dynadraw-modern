#pragma once

#include "core/Model.hpp"

namespace dynadraw {

enum class ParseResult {
    Ok,
    Help,
    Error,
};

struct LaunchOptions {
    int width = kInitialWindowWidth;
    int height = kInitialWindowHeight;
    bool floating = false;
    bool fullscreen = false;
    bool resizable = true;
    Profile profile = Profile::Pure;
};

void printUsage(const char* argv0);
ParseResult parseArgs(int argc, char** argv, LaunchOptions* options);

}  // namespace dynadraw
