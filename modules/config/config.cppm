module;

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <pwd.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <termios.h>
#include <unistd.h>
#include <vector>

export module config;

export namespace charoite::config {

    struct Permissions {
        std::string mode{"workspace"};
    };

    struct Tools {
        int bash_timeout_s{120};
        int tool_output_limit{32000};
    };

    struct Web {
        std::string api_base;
        int search_count{8};
        int fetch_max_chars{30000};
        double search_price{0.0}; // CNY per successful request
        double fetch_price{0.0};  // CNY per successful request
    };

    struct Images {
        int max_request_images{200};
        int max_request_bytes{20 * 1024 * 1024};
    };

    struct Compaction {
        int context_window{1'048'576};
        double threshold_ratio{0.80};
        double retain_ratio{0.16};
        int headroom_tokens{65536};
        int prune_tool_chars{8192};
        int max_summary_tokens{8192};
        bool auto_compact{true};
    };

    struct ModelConfig {
        std::string id;
        std::string name;
        std::string provider{"tencent"};
        std::string protocol{"anthropic"}; // anthropic | hunyuan-image
        std::string auth;                  // x-api-key | bearer
        std::string base_url;
        std::string key;
        bool text{false};
        bool vision{false};
        bool image_gen{false};
        bool main{false};
        int context_window{131072};
        int max_input_tokens{0};
        int max_output_tokens{65536};
        std::vector<std::string> effort_levels{"off"};
        std::string default_effort{"off"};
        std::string system_prompt_update{"leading-only"};
        // CNY per million tokens (per_call is CNY per generated image/call).
        double price_input{0.0};
        double price_cache_hit{0.0};
        double price_output{0.0};
        double price_per_call{0.0};
    };

    struct Config {
        std::string model;
        std::string effort{"high"};
        int max_output_tokens{65536};
        int max_steps{0};
        double max_turn_cost{1.0};
        int subagent_max_steps{0}; // 0 = no practical step cap (a 100-step safety cap still applies)
        double subagent_max_cost{0.0}; // CNY; 0 = only bounded by the parent turn budget
        Permissions permissions;
        Tools tools;
        Web web;
        Images images;
        Compaction compaction;
        std::filesystem::path home;
        std::filesystem::path config_path;
        std::vector<ModelConfig> models;
    };

    std::filesystem::path home_directory();
    std::filesystem::path default_config_path(const std::filesystem::path &home);
    Config load(const std::filesystem::path &home);
    void write_example(const std::filesystem::path &path);
    void ensure_home(const std::filesystem::path &home);
    std::string trim(std::string value);

}

namespace charoite::config {

    std::string lower(std::string value) {
        for (auto &character: value) {
            character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
        }
        return value;
    }

    std::string strip_quotes(std::string value) {
        if (value.size() >= 2 && ((value.front() == '"' && value.back() == '"') ||
                                  (value.front() == '\'' && value.back() == '\''))) {
            return value.substr(1, value.size() - 2);
        }
        return value;
    }

    std::string strip_inline_comment(const std::string &value) {
        bool quoted = false;
        for (std::size_t index = 0; index < value.size(); ++index) {
            const char character = value[index];
            if (character == '"' || character == '\'') quoted = !quoted;
            if (quoted) continue;
            if ((character == '#' || character == ';') && index > 0 &&
                std::isspace(static_cast<unsigned char>(value[index - 1]))) {
                return value.substr(0, index);
            }
        }
        return value;
    }

    bool parse_bool(const std::string &raw) {
        const auto value = lower(trim(raw));
        if (value == "true" || value == "1" || value == "yes" || value == "on") return true;
        if (value == "false" || value == "0" || value == "no" || value == "off") return false;
        throw std::runtime_error("invalid boolean: " + raw);
    }

    int parse_int(const std::string &raw) {
        const auto value = trim(raw);
        try {
            std::size_t consumed = 0;
            const auto parsed = std::stoll(value, &consumed);
            if (consumed != value.size()) throw std::runtime_error("trailing characters");
            return static_cast<int>(parsed);
        } catch (const std::exception &) {
            throw std::runtime_error("invalid integer: " + raw);
        }
    }

    double parse_double(const std::string &raw) {
        const auto value = trim(raw);
        try {
            std::size_t consumed = 0;
            const auto parsed = std::stod(value, &consumed);
            if (consumed != value.size()) throw std::runtime_error("trailing characters");
            return parsed;
        } catch (const std::exception &) {
            throw std::runtime_error("invalid number: " + raw);
        }
    }

    std::vector<std::string> split_list(const std::string &raw) {
        std::vector<std::string> result;
        std::string item;
        std::istringstream stream(raw);
        while (std::getline(stream, item, ',')) {
            item = trim(item);
            if (!item.empty()) result.push_back(item);
        }
        return result;
    }

    using Table = std::map<std::string, std::string>;

    std::optional<std::string> lookup(const Table &table, const std::string &key) {
        const auto found = table.find(key);
        if (found == table.end()) return std::nullopt;
        return found->second;
    }

    void apply_string(const Table &table, const std::string &key, std::string &target) {
        if (const auto value = lookup(table, key); value.has_value() && !value->empty()) target = *value;
    }

    void apply_bool(const Table &table, const std::string &key, bool &target) {
        if (const auto value = lookup(table, key); value.has_value()) target = parse_bool(*value);
    }

    void apply_int(const Table &table, const std::string &key, int &target) {
        if (const auto value = lookup(table, key); value.has_value()) target = parse_int(*value);
    }

    void apply_double(const Table &table, const std::string &key, double &target) {
        if (const auto value = lookup(table, key); value.has_value()) target = parse_double(*value);
    }

}

export namespace charoite::config {

    std::string trim(std::string value) {
        const auto first = value.find_first_not_of(" \t\r\n");
        const auto last = value.find_last_not_of(" \t\r\n");
        return first == std::string::npos ? std::string{} : value.substr(first, last - first + 1);
    }

    std::filesystem::path home_directory() {
        if (const char *home = std::getenv("HOME"); home != nullptr && *home != '\0') {
            return std::filesystem::path(home);
        }
        if (const passwd *entry = ::getpwuid(::getuid()); entry != nullptr && entry->pw_dir != nullptr) {
            return std::filesystem::path(entry->pw_dir);
        }
        return std::filesystem::current_path();
    }

    std::filesystem::path default_config_path(const std::filesystem::path &home) {
        return home / "config.ini";
    }

    Config load(const std::filesystem::path &home) {
        const auto path = default_config_path(home);
        std::ifstream input(path);
        if (!input) {
            throw std::runtime_error(
                "configuration not found: " + path.string() +
                " (run charoite once to create a template, then add your API keys)");
        }

        std::map<std::string, Table> sections;
        std::string current = "charoite";
        std::string line;
        int line_number = 0;
        while (std::getline(input, line)) {
            ++line_number;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            auto text = trim(line);
            if (text.empty() || text.front() == '#' || text.front() == ';') continue;
            if (text.front() == '[') {
                const auto close = text.find(']');
                if (close == std::string::npos) {
                    throw std::runtime_error(path.string() + ":" + std::to_string(line_number) +
                                             ": missing closing bracket");
                }
                current = trim(text.substr(1, close - 1));
                if (current.empty()) {
                    throw std::runtime_error(path.string() + ":" + std::to_string(line_number) +
                                             ": empty section name");
                }
                sections[current];
                continue;
            }
            const auto equals = text.find('=');
            if (equals == std::string::npos) {
                throw std::runtime_error(path.string() + ":" + std::to_string(line_number) +
                                         ": expected key = value");
            }
            const auto key = lower(trim(text.substr(0, equals)));
            auto value = trim(strip_inline_comment(trim(text.substr(equals + 1))));
            value = strip_quotes(value);
            sections[current][key] = value;
        }

        Config result;
        result.home = home;
        result.config_path = path;

        const auto global_it = sections.find("charoite");
        const Table global = global_it == sections.end() ? Table{} : global_it->second;

        std::string configured_model;
        if (const auto value = lookup(global, "model"); value.has_value()) configured_model = *value;
        if (const auto value = lookup(global, "default_model"); value.has_value()) configured_model = *value;
        apply_string(global, "effort", result.effort);
        apply_int(global, "max_output_tokens", result.max_output_tokens);
        apply_int(global, "max_steps", result.max_steps);
        apply_double(global, "max_turn_cost", result.max_turn_cost);
        apply_int(global, "subagent_max_steps", result.subagent_max_steps);
        apply_double(global, "subagent_max_cost", result.subagent_max_cost);
        apply_string(global, "permissions.mode", result.permissions.mode);
        apply_string(global, "permissions", result.permissions.mode);
        apply_int(global, "tools.bash_timeout_s", result.tools.bash_timeout_s);
        apply_int(global, "tools.tool_output_limit", result.tools.tool_output_limit);
        apply_string(global, "web.api_base", result.web.api_base);
        apply_int(global, "web.search_count", result.web.search_count);
        apply_int(global, "web.fetch_max_chars", result.web.fetch_max_chars);
        apply_double(global, "web.search_price", result.web.search_price);
        apply_double(global, "web.fetch_price", result.web.fetch_price);
        apply_int(global, "images.max_request_images", result.images.max_request_images);
        apply_int(global, "images.max_request_bytes", result.images.max_request_bytes);
        apply_int(global, "compaction.context_window", result.compaction.context_window);
        apply_double(global, "compaction.threshold_ratio", result.compaction.threshold_ratio);
        apply_double(global, "compaction.retain_ratio", result.compaction.retain_ratio);
        apply_int(global, "compaction.headroom_tokens", result.compaction.headroom_tokens);
        apply_int(global, "compaction.prune_tool_chars", result.compaction.prune_tool_chars);
        apply_int(global, "compaction.max_summary_tokens", result.compaction.max_summary_tokens);
        apply_bool(global, "compaction.auto", result.compaction.auto_compact);

        try {
            for (const auto &[section, table]: sections) {
                if (section == "charoite") continue;
                ModelConfig model;
                model.id = section;
                model.name = section;
                apply_string(table, "name", model.name);
                apply_string(table, "provider", model.provider);
                apply_string(table, "protocol", model.protocol);
                if (model.protocol == "hunyuan-image") {
                    model.text = false;
                    model.image_gen = true;
                } else if (model.protocol == "anthropic") {
                    model.text = true;
                } else {
                    throw std::runtime_error("model " + section + ": unknown protocol " + model.protocol);
                }
                apply_bool(table, "text", model.text);
                apply_bool(table, "vision", model.vision);
                apply_bool(table, "image_gen", model.image_gen);
                apply_string(table, "auth", model.auth);
                if (model.auth.empty()) model.auth = model.provider == "deepseek" ? "x-api-key" : "bearer";
                apply_string(table, "base_url", model.base_url);
                if (model.base_url.empty()) {
                    throw std::runtime_error("model " + section + ": base_url is required");
                }
                apply_string(table, "key", model.key);
                apply_int(table, "context_window", model.context_window);
                apply_int(table, "max_input_tokens", model.max_input_tokens);
                apply_int(table, "max_output_tokens", model.max_output_tokens);
                if (const auto value = lookup(table, "effort_levels"); value.has_value()) {
                    model.effort_levels = split_list(*value);
                    if (model.effort_levels.empty()) model.effort_levels = {"off"};
                } else if (model.provider != "deepseek") {
                    model.effort_levels = {"off"};
                } else {
                    model.effort_levels = {"low", "high", "max"};
                }
                model.default_effort = model.effort_levels.front();
                apply_string(table, "default_effort", model.default_effort);
                apply_string(table, "system_prompt_update", model.system_prompt_update);
                apply_double(table, "price_input", model.price_input);
                apply_double(table, "price_cache_hit", model.price_cache_hit);
                apply_double(table, "price_output", model.price_output);
                apply_double(table, "price_per_call", model.price_per_call);
                model.main = model.provider == "deepseek" && model.text && model.protocol == "anthropic";
                apply_bool(table, "main", model.main);
                result.models.push_back(std::move(model));
            }
        } catch (const std::exception &error) {
            throw std::runtime_error(path.string() + ": " + error.what());
        }

        if (result.models.empty()) {
            throw std::runtime_error(path.string() + ": no model sections configured");
        }

        auto find_model = [&result](const std::string &id) -> const ModelConfig * {
            for (const auto &model: result.models) {
                if (model.id == id) return &model;
            }
            return nullptr;
        };

        if (configured_model.empty()) {
            for (const auto &model: result.models) {
                if (model.main) {
                    configured_model = model.id;
                    break;
                }
            }
        }
        if (configured_model.empty()) {
            for (const auto &model: result.models) {
                if (model.text) {
                    configured_model = model.id;
                    break;
                }
            }
        }
        const auto *chosen = find_model(configured_model);
        if (chosen == nullptr || !chosen->text) {
            throw std::runtime_error(path.string() + ": default model must name a text model section");
        }
        result.model = configured_model;
        if (std::find(chosen->effort_levels.begin(), chosen->effort_levels.end(), result.effort) ==
            chosen->effort_levels.end()) {
            result.effort = chosen->default_effort;
        }

        if (result.permissions.mode != "ask" && result.permissions.mode != "auto" &&
            result.permissions.mode != "readonly" && result.permissions.mode != "workspace") {
            throw std::runtime_error("permissions.mode must be ask, workspace, auto or readonly");
        }
        if (result.max_output_tokens < 256) throw std::runtime_error("max_output_tokens is too small");
        if (result.max_steps < 0) throw std::runtime_error("max_steps must be zero or positive");
        if (result.max_turn_cost < 0.0) throw std::runtime_error("max_turn_cost must be zero or positive");
        if (result.subagent_max_steps < 0) throw std::runtime_error("subagent_max_steps must be zero or positive");
        if (result.subagent_max_cost < 0.0) throw std::runtime_error("subagent_max_cost must be zero or positive");
        if (result.tools.bash_timeout_s < 1) throw std::runtime_error("tools.bash_timeout_s must be positive");
        if (result.tools.tool_output_limit < 1024) throw std::runtime_error("tools.tool_output_limit is too small");
        if (result.compaction.threshold_ratio < 0.5 || result.compaction.threshold_ratio > 0.95) {
            throw std::runtime_error("compaction.threshold_ratio must be between 0.5 and 0.95");
        }
        if (result.compaction.retain_ratio < 0.01 ||
            result.compaction.retain_ratio >= result.compaction.threshold_ratio) {
            throw std::runtime_error("compaction.retain_ratio must be below threshold_ratio");
        }
        if (result.compaction.context_window < 4096) throw std::runtime_error("compaction.context_window is too small");
        if (result.compaction.headroom_tokens < 0) throw std::runtime_error("compaction.headroom_tokens must not be negative");
        if (result.compaction.context_window <= result.max_output_tokens + result.compaction.headroom_tokens) {
            throw std::runtime_error("compaction.context_window must exceed max_output_tokens + headroom_tokens");
        }
        if (result.compaction.prune_tool_chars < 512) throw std::runtime_error("compaction.prune_tool_chars is too small");
        if (result.compaction.max_summary_tokens < 512) throw std::runtime_error("compaction.max_summary_tokens is too small");
        if (result.web.search_count < 1 || result.web.search_count > 50) throw std::runtime_error("web.search_count must be 1..50");
        if (result.web.fetch_max_chars < 1024) throw std::runtime_error("web.fetch_max_chars is too small");
        if (result.images.max_request_images < 1 || result.images.max_request_images > 600) {
            throw std::runtime_error("images.max_request_images must be 1..600");
        }
        if (result.images.max_request_bytes < 1024 * 1024 || result.images.max_request_bytes > 48 * 1024 * 1024) {
            throw std::runtime_error("images.max_request_bytes must be 1..48 MiB");
        }
        return result;
    }

    void ensure_home(const std::filesystem::path &home) {
        for (const auto &path: {home, home / "artifacts", home / "projects"}) {
            std::error_code error;
            std::filesystem::create_directories(path, error);
            if (error) throw std::runtime_error("cannot create " + path.string());
        }
        std::error_code error;
        std::filesystem::permissions(home, std::filesystem::perms::owner_all,
                                     std::filesystem::perm_options::replace, error);
    }

    void write_example(const std::filesystem::path &path) {
        std::ofstream output(path, std::ios::trunc);
        if (!output) throw std::runtime_error("cannot write " + path.string());
        output << R"ini(# Charoite configuration. All prices are in CNY (人民币).
# Each [section] other than [charoite] is a model; put its key directly below.
# Token prices are CNY per 1 million tokens; price_per_call is CNY per call/image.
# The DeepSeek defaults are the off-peak prices converted from USD at 7.2.

[charoite]
model = deepseek-flash
effort = high
max_steps = 0
max_turn_cost = 1.0
subagent_max_steps = 0
subagent_max_cost = 0.0
permissions.mode = workspace
tools.bash_timeout_s = 120
web.api_base =
images.max_request_images = 200
compaction.auto = true

[deepseek-flash]
name = DeepSeek-V4.1-Flash
provider = deepseek
protocol = anthropic
base_url = https://api.deepseek.com/anthropic
key = sk-replace-me
text = true
vision = true
context_window = 1048576
max_output_tokens = 393216
effort_levels = low, high, max
default_effort = high
system_prompt_update = in-history
price_input = 1.08
price_cache_hit = 0.0216
price_output = 4.32

[deepseek-v4-pro]
name = DeepSeek-V4-Pro
provider = deepseek
protocol = anthropic
base_url = https://api.deepseek.com/anthropic
key = sk-replace-me
text = true
vision = false
context_window = 1048576
max_output_tokens = 393216
effort_levels = low, high, max
default_effort = high
system_prompt_update = leading-only
price_input = 4.752
price_cache_hit = 0.1584
price_output = 14.256

[hy4-flash]
name = Hy4 Flash
provider = tencent
protocol = anthropic
auth = bearer
base_url = https://tokenhub.tencentmaas.com/v1
key = sk-replace-me
text = true
vision = true
context_window = 1048576
max_input_tokens = 983040
max_output_tokens = 65536
effort_levels = off
default_effort = off
price_input = 0.5
price_cache_hit = 0.02
price_output = 2.0

[hy-image-v3.5]
name = HY-Image-3.5
provider = tencent
protocol = hunyuan-image
auth = bearer
base_url = https://tokenhub.tencentmaas.com/v1/wand/hunyuan-image/generation
key = sk-replace-me
image_gen = true
price_per_call = 0.0
)ini";
        output.close();
        std::error_code error;
        std::filesystem::permissions(path, std::filesystem::perms::owner_read |
                                           std::filesystem::perms::owner_write,
                                     std::filesystem::perm_options::replace, error);
    }

}
