#include "app/App.hpp"
#include "cli/Options.hpp"

int main(int argc, char** argv) {
    dynadraw::LaunchOptions options;
    const dynadraw::ParseResult parse_result = dynadraw::parseArgs(argc, argv, &options);
    if (parse_result == dynadraw::ParseResult::Help) {
        return 0;
    }
    if (parse_result == dynadraw::ParseResult::Error) {
        return 1;
    }

    dynadraw::App app(options);
    if (!app.init()) {
        app.shutdown();
        return 1;
    }

    app.run();
    app.shutdown();
    return 0;
}
