module;

#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

export module models;

import json;
import config;

export namespace charoite::models {

    struct ModelInfo {
        std::string id;
        std::string name;
        std::string provider;
        std::string protocol;
        std::string auth;
        std::string base_url;
        std::string api_key;
        bool text{false};
        bool vision{false};
        bool image_gen{false};
        bool main{false};
        std::size_t context_window{131072};
        std::size_t max_input_tokens{0};
        std::size_t max_output_tokens{65536};
        std::vector<std::string> effort_levels{"off"};
        std::string default_effort{"off"};
        std::string system_prompt_update{"leading-only"};
        double price_input{0.0};
        double price_cache_hit{0.0};
        double price_output{0.0};
        double price_per_call{0.0};
    };

    struct Catalog {
        std::vector<ModelInfo> models;
    };

    Catalog from_config(const config::Config &config);
    const ModelInfo *find(const Catalog &catalog, const std::string &id);
    std::vector<const ModelInfo *> text_models(const Catalog &catalog, bool main_only);
    std::vector<const ModelInfo *> image_models(const Catalog &catalog);
    json::json_type catalog_json(const Catalog &catalog);
    json::json_type model_json(const ModelInfo &model);

}

namespace charoite::models {

    Catalog from_config(const config::Config &config) {
        Catalog catalog;
        for (const auto &model: config.models) {
            ModelInfo info;
            info.id = model.id;
            info.name = model.name;
            info.provider = model.provider;
            info.protocol = model.protocol;
            info.auth = model.auth;
            info.base_url = model.base_url;
            info.api_key = model.key;
            info.text = model.text;
            info.vision = model.vision;
            info.image_gen = model.image_gen;
            info.main = model.main;
            info.context_window = static_cast<std::size_t>(model.context_window);
            info.max_input_tokens = static_cast<std::size_t>(model.max_input_tokens);
            info.max_output_tokens = static_cast<std::size_t>(model.max_output_tokens);
            info.effort_levels = model.effort_levels;
            info.default_effort = model.default_effort;
            info.system_prompt_update = model.system_prompt_update;
            info.price_input = model.price_input;
            info.price_cache_hit = model.price_cache_hit;
            info.price_output = model.price_output;
            info.price_per_call = model.price_per_call;
            catalog.models.push_back(std::move(info));
        }
        return catalog;
    }

    const ModelInfo *find(const Catalog &catalog, const std::string &id) {
        for (const auto &model: catalog.models) {
            if (model.id == id) return &model;
        }
        return nullptr;
    }

    std::vector<const ModelInfo *> text_models(const Catalog &catalog, const bool main_only) {
        std::vector<const ModelInfo *> result;
        for (const auto &model: catalog.models) {
            if (!model.text) continue;
            if (main_only && !model.main) continue;
            result.push_back(&model);
        }
        return result;
    }

    std::vector<const ModelInfo *> image_models(const Catalog &catalog) {
        std::vector<const ModelInfo *> result;
        for (const auto &model: catalog.models) {
            if (model.image_gen) result.push_back(&model);
        }
        return result;
    }

    json::json_type model_json(const ModelInfo &model) {
        return {
            {"id", model.id},
            {"name", model.name},
            {"provider", model.provider},
            {"protocol", model.protocol},
            {"text", model.text},
            {"vision", model.vision},
            {"image_gen", model.image_gen},
            {"main", model.main},
            {"context_window", model.context_window},
            {"max_input_tokens", model.max_input_tokens},
            {"max_output_tokens", model.max_output_tokens},
            {"effort", {
                {"supported_levels", model.effort_levels},
                {"default_level", model.default_effort},
            }},
            {"pricing", {
                {"currency", "CNY"},
                {"unit", "per_million_tokens"},
                {"input", model.price_input},
                {"cache_hit", model.price_cache_hit},
                {"output", model.price_output},
                {"per_call", model.price_per_call},
            }},
        };
    }

    json::json_type catalog_json(const Catalog &catalog) {
        json::json_type list = json::json_type::array();
        for (const auto &model: catalog.models) list.push_back(model_json(model));
        return {{"models", std::move(list)}};
    }

}
