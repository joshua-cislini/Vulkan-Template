/**
 * @file main.cpp
 * @brief Application entry point and CLI argument parser (Pragmatic C++23).
 *
 * Notice how the Makefile automatically excludes `MAIN_SRC` (`src/main.cpp`)
 * when building tests (`make test`) or libraries (`PROJECT_TYPE=static|shared`),
 * so keep `main.cpp` focused purely on CLI parsing, configuration, and invoking
 * `VulkanApp::run()`.
 */
#include "vulkan_app.hpp"

#include <charconv>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <iostream>
#include <string_view>
#include <utility>

// Injected by the Makefile from config.mk; fallbacks keep standalone builds happy.
#ifndef PROJECT_NAME
#define PROJECT_NAME "Vulkan Triangle"
#endif

#ifndef PROJECT_VERSION
#define PROJECT_VERSION "0.1.0"
#endif

namespace {

void printUsage(std::string_view programName) {
	std::cout << std::format("Usage: {} [options]\n\n"
							 "Options:\n"
							 "  -h, --help            Show this help message and exit\n"
							 "  -v, --version         Show version information and exit\n"
							 "      --width <N>       Set initial window width (default: 800)\n"
							 "      --height <N>      Set initial window height (default: 600)\n"
							 "      --validation      Force-enable Vulkan validation layers\n"
							 "      --no-validation   Disable Vulkan validation layers\n",
							 programName);
}

bool parsePositiveUInt(std::string_view text, uint32_t &outValue) {
	uint32_t parsed = 0;
	const char *begin = text.data();
	const char *end = begin + text.size();
	const auto [ptr, ec] = std::from_chars(begin, end, parsed);
	if(ec != std::errc{} || ptr != end || parsed == 0) {
		return false;
	}
	outValue = parsed;
	return true;
}

std::filesystem::path resolveExecutableDir(const char *argv0) {
	if(argv0 == nullptr || argv0[0] == '\0') {
		return {};
	}
	std::error_code ec;
	const std::filesystem::path exePath =
		std::filesystem::weakly_canonical(std::filesystem::path(argv0), ec);
	if(!ec && exePath.has_parent_path()) {
		return exePath.parent_path();
	}
	return std::filesystem::path(argv0).parent_path();
}

} // namespace

int main(int argc, char *argv[]) {
	AppConfig config{
		.width = 800,
		.height = 600,
		.title = PROJECT_NAME,
		.executableDir = resolveExecutableDir(argc > 0 ? argv[0] : nullptr),
	};

	for(int i = 1; i < argc; ++i) {
		const std::string_view arg = argv[i];

		if(arg == "-h" || arg == "--help") {
			printUsage(argv[0]);
			return EXIT_SUCCESS;
		}
		if(arg == "-v" || arg == "--version") {
			std::cout << std::format("{} {}\n", PROJECT_NAME, PROJECT_VERSION);
			return EXIT_SUCCESS;
		}
		if(arg == "--validation") {
			config.enableValidationLayers = true;
		} else if(arg == "--no-validation") {
			config.enableValidationLayers = false;
		} else if(arg == "--width" && i + 1 < argc) {
			if(!parsePositiveUInt(argv[++i], config.width)) {
				std::cerr << std::format("error: invalid --width value '{}'\n", argv[i]);
				return EXIT_FAILURE;
			}
		} else if(arg == "--height" && i + 1 < argc) {
			if(!parsePositiveUInt(argv[++i], config.height)) {
				std::cerr << std::format("error: invalid --height value '{}'\n", argv[i]);
				return EXIT_FAILURE;
			}
		} else {
			std::cerr << std::format("error: unknown or incomplete option '{}'\n", arg);
			printUsage(argv[0]);
			return EXIT_FAILURE;
		}
	}

	VulkanApp app(std::move(config));

	// Matches vulkan-tutorial.com's top-level exception boundary: any fatal
	// Vulkan or GLFW error prints cleanly to stderr, while ~VulkanApp() still
	// frees all partially initialized resources before exiting.
	try {
		app.run();
	} catch(const std::exception &e) {
		std::cerr << std::format("error: {}\n", e.what());
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
