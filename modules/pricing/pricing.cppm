module;

#include <cstddef>
#include <map>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

export module pricing;

import llm;
import models;

export namespace charoite::pricing {

    // All amounts are in CNY (人民币).
    struct ModelPrices {
        double input{0.0};     // cache miss, CNY per million tokens
        double cache_hit{0.0}; // CNY per million tokens
        double output{0.0};    // CNY per million tokens
        double per_call{0.0};  // CNY per image / fixed call
    };

    struct Quote {
        double cny{0.0};
        bool known{false};
        std::string model;
        std::string version;
    };

    struct Settings {
        std::map<std::string, ModelPrices> models;
        double web_search_price{0.0};
        double web_fetch_price{0.0};
        std::string version{"config"};
    };

    void configure(const models::Catalog &catalog, double web_search_price = 0.0,
                   double web_fetch_price = 0.0);
    Quote quote(const llm::Usage &usage, const std::string &model);
    Quote call_quote(const std::string &model, int count = 1);
    double budget_cost(int input_tokens, int output_tokens, const std::string &model);
    double web_search_cost(int count = 1);
    double web_fetch_cost(int count = 1);
    bool known(const std::string &model);
    std::string prices_version();

}

namespace charoite::pricing {

    Settings &settings() {
        static Settings value;
        return value;
    }

    std::mutex &settings_mutex() {
        static std::mutex value;
        return value;
    }

}

export namespace charoite::pricing {

    void configure(const models::Catalog &catalog, const double web_search_price,
                   const double web_fetch_price) {
        std::lock_guard lock(settings_mutex());
        auto &value = settings();
        value.models.clear();
        for (const auto &model: catalog.models) {
            value.models[model.id] = ModelPrices{
                model.price_input,
                model.price_cache_hit,
                model.price_output,
                model.price_per_call,
            };
        }
        value.web_search_price = web_search_price;
        value.web_fetch_price = web_fetch_price;
        value.version = "config";
    }

    Quote quote(const llm::Usage &usage, const std::string &model) {
        std::lock_guard lock(settings_mutex());
        const auto &value = settings();
        const auto found = value.models.find(model);
        if (found == value.models.end()) {
            return {.cny = 0.0, .known = false, .model = model, .version = value.version};
        }
        const auto &prices = found->second;
        const bool has_prices = prices.input > 0.0 || prices.cache_hit > 0.0 || prices.output > 0.0;
        const auto cny = (
            static_cast<double>(usage.cache_read) * prices.cache_hit +
            static_cast<double>(usage.cache_creation + usage.input_tokens) * prices.input +
            static_cast<double>(usage.output_tokens) * prices.output
        ) / 1'000'000.0;
        return {.cny = cny, .known = has_prices, .model = model, .version = value.version};
    }

    Quote call_quote(const std::string &model, const int count) {
        std::lock_guard lock(settings_mutex());
        const auto &value = settings();
        const auto found = value.models.find(model);
        if (found == value.models.end()) {
            return {.cny = 0.0, .known = false, .model = model, .version = value.version};
        }
        const auto cny = found->second.per_call * static_cast<double>(std::max(0, count));
        return {.cny = cny, .known = found->second.per_call > 0.0, .model = model, .version = value.version};
    }

    double budget_cost(const int input_tokens, const int output_tokens, const std::string &model) {
        std::lock_guard lock(settings_mutex());
        const auto &value = settings();
        const auto found = value.models.find(model);
        if (found == value.models.end()) return 0.0;
        const auto &prices = found->second;
        return (
            static_cast<double>(std::max(0, input_tokens)) * prices.input +
            static_cast<double>(std::max(0, output_tokens)) * prices.output
        ) / 1'000'000.0;
    }

    double web_search_cost(const int count) {
        std::lock_guard lock(settings_mutex());
        return settings().web_search_price * static_cast<double>(std::max(0, count));
    }

    double web_fetch_cost(const int count) {
        std::lock_guard lock(settings_mutex());
        return settings().web_fetch_price * static_cast<double>(std::max(0, count));
    }

    bool known(const std::string &model) {
        std::lock_guard lock(settings_mutex());
        const auto &value = settings();
        const auto found = value.models.find(model);
        if (found == value.models.end()) return false;
        const auto &prices = found->second;
        return prices.input > 0.0 || prices.output > 0.0 || prices.per_call > 0.0;
    }

    std::string prices_version() {
        std::lock_guard lock(settings_mutex());
        return settings().version;
    }

}
