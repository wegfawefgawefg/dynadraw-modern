#include "cli/Options.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

namespace dynadraw {
namespace {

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

}  // namespace

void printUsage(const char* argv0) {
    std::cerr << "Usage: " << argv0 << " [options]\n";
    std::cerr << "  --size WxH         Set initial window size (example: 1280x720)\n";
    std::cerr << "  --width N          Set initial window width\n";
    std::cerr << "  --height N         Set initial window height\n";
    std::cerr << "  --profile NAME     Initial preset: pure | modern\n";
    std::cerr << "  --fullscreen       Start fullscreen desktop mode\n";
    std::cerr << "  --windowed         Force windowed mode\n";
    std::cerr << "  --floating         Keep window always on top\n";
    std::cerr << "  --no-resize        Disable resizing\n";
    std::cerr << "  -h, --help         Show this help\n";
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
        if (arg.rfind("--profile=", 0) == 0) {
            if (!parseProfileName(arg.substr(10).c_str(), &options->profile)) {
                std::cerr << "invalid value for --profile: " << arg.substr(10) << " (expected pure|modern)\n";
                return ParseResult::Error;
            }
            continue;
        }
        if (arg == "--profile") {
            if (i + 1 >= argc || !parseProfileName(argv[i + 1], &options->profile)) {
                std::cerr << "missing/invalid value for --profile (expected pure|modern)\n";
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

}  // namespace dynadraw
