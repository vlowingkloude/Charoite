#include <algorithm>
#include <atomic>
#include <charconv>
#include <csignal>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unistd.h>
#include <utility>

import server;
import files;
import config;
import models;
import pricing;

#ifndef CHAROITE_DEFAULT_STATIC_DIRECTORY
#define CHAROITE_DEFAULT_STATIC_DIRECTORY "frontend/dist"
#endif

namespace {
    struct Args {
        std::filesystem::path path;
        std::string host{"127.0.0.1"};
        std::uint16_t port{13000};
        std::filesystem::path static_directory{CHAROITE_DEFAULT_STATIC_DIRECTORY};
        std::string model;
        std::string effort;
    };

    std::atomic_bool stopping{false};

    void stop(int) {
        stopping.store(true, std::memory_order_relaxed);
    }

    void print_usage() {
        std::cerr << "Usage: charoite [PLAYGROUND] [--host HOST] [--port PORT] [--static-dir DIR]\n"
                     "                [--model ID] [--effort LEVEL]\n";
    }

    Args parse_arguments(int argc, char **argv) {
        Args result;
        for (int index = 1; index < argc; ++index) {
            std::string argument(argv[index]);
            const auto equals = argument.find('=');
            const auto name = argument.substr(0, equals);
            const bool inline_value = equals != std::string::npos;
            auto value = inline_value ? argument.substr(equals + 1) : std::string{};
            if (name == "-h" || name == "--help") {
                print_usage();
                std::exit(0);
            }
            if (name == "--host" || name == "--port" || name == "--static-dir" ||
                name == "--model" || name == "--effort") {
                if (!inline_value) {
                    if (++index >= argc) throw std::runtime_error(name + " requires a value");
                    value = argv[index];
                }
                if (name == "--host") {
                    result.host = value;
                } else if (name == "--static-dir") {
                    result.static_directory = value;
                } else if (name == "--model") {
                    result.model = value;
                } else if (name == "--effort") {
                    result.effort = value;
                } else {
                    unsigned int parsed = 0;
                    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), parsed);
                    if (error != std::errc{} || end != value.data() + value.size() ||
                        parsed == 0 || parsed > 65535) {
                        throw std::runtime_error("invalid port: " + value);
                    }
                    result.port = static_cast<std::uint16_t>(parsed);
                }
                continue;
            }
            if (!argument.empty() && argument.front() == '-') {
                throw std::runtime_error("unknown option: " + argument);
            }
            if (!result.path.empty()) throw std::runtime_error("only one playground can be opened");
            result.path = argument;
        }
        return result;
    }
}

int main(int argc, char **argv) {
    try {
        const auto args = parse_arguments(argc, argv);
        const auto playground_path = args.path.empty() ? std::filesystem::current_path() : args.path;
        auto playground = charoite::files::open_workspace(playground_path);
        if (playground.kind != "folder") {
            throw std::runtime_error("playground must be a directory: " + playground_path.string());
        }

        const auto home = charoite::config::home_directory() / ".charoite";
        charoite::config::ensure_home(home);
        const auto config_path = charoite::config::default_config_path(home);
        if (!std::filesystem::is_regular_file(config_path)) {
            charoite::config::write_example(config_path);
            throw std::runtime_error("created " + config_path.string() +
                                     "; add your API keys to the model sections and start again");
        }
        auto cfg = charoite::config::load(home);
        if (!args.model.empty()) cfg.model = args.model;
        if (!args.effort.empty()) cfg.effort = args.effort;

        auto catalog = charoite::models::from_config(cfg);
        const auto *selected = charoite::models::find(catalog, cfg.model);
        if (selected == nullptr || !selected->text || selected->protocol != "anthropic") {
            throw std::runtime_error("model is not a configured chat model: " + cfg.model);
        }
        if (cfg.effort != "off" &&
            std::find(selected->effort_levels.begin(), selected->effort_levels.end(), cfg.effort) ==
                selected->effort_levels.end()) {
            cfg.effort = selected->default_effort;
        }

        charoite::pricing::configure(catalog, cfg.web.search_price, cfg.web.fetch_price);

        std::signal(SIGINT, stop);
        std::signal(SIGTERM, stop);
        std::signal(SIGPIPE, SIG_IGN);
        std::clog << "Charoite is available at http://" << args.host << ':' << args.port
                  << " (playground: " << playground.root << ", home: " << home << ")\n";

        charoite::server::Server server(std::move(playground), args.static_directory, std::move(cfg),
                                        std::move(catalog));
        server.run(args.host, args.port, stopping);
        return 0;
    } catch (const std::exception &caught) {
        std::cerr << caught.what() << '\n';
        print_usage();
        return 2;
    }
}
