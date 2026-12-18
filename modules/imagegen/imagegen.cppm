module;

#include <stddef.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

export module imagegen;

import json;
import http;

export namespace charoite::imagegen {

    using json_type = json::json_type;

    struct Request {
        std::string endpoint;
        std::string api_key;
        std::string auth{"bearer"};
        std::string model;
        std::string prompt;
        std::vector<std::string> reference_urls;
    };

    struct Result {
        std::string url;
        std::string bytes;
        std::string media_type{"image/png"};
        int width{0};
        int height{0};
        long long seed{0};
        int tokens{0};
    };

    // Synchronous Hunyuan image generation (text2image / image2image), followed
    // by downloading the generated image into memory.
    Result generate(const Request &request, http::Cancel *cancel = nullptr);

}

namespace charoite::imagegen {

    std::string string_field(const json_type &value, const std::string &key) {
        if (!value.is_object()) return {};
        const auto found = value.find(key);
        if (found == value.end()) return {};
        if (found->is_string()) return found->get<std::string>();
        if (found->is_number_integer()) return std::to_string(found->get<long long>());
        if (found->is_number_unsigned()) return std::to_string(found->get<unsigned long long>());
        if (found->is_number_float()) return std::to_string(found->get<double>());
        return {};
    }

    std::string lowercase(std::string value) {
        for (auto &character: value) {
            if (character >= 'A' && character <= 'Z') character = static_cast<char>(character - 'A' + 'a');
        }
        return value;
    }

    std::string media_type_for(const std::string &content_type, const std::string &url) {
        const auto lowered = lowercase(content_type);
        if (lowered.starts_with("image/png")) return "image/png";
        if (lowered.starts_with("image/jpeg") || lowered.starts_with("image/jpg")) return "image/jpeg";
        if (lowered.starts_with("image/webp")) return "image/webp";
        const auto lowered_url = lowercase(url);
        const auto clean = lowered_url.substr(0, lowered_url.find('?'));
        if (clean.ends_with(".png")) return "image/png";
        if (clean.ends_with(".webp")) return "image/webp";
        return "image/jpeg";
    }

}

export namespace charoite::imagegen {

    Result generate(const Request &request, http::Cancel *cancel) {
        if (request.endpoint.empty()) throw std::runtime_error("image model endpoint is missing");
        if (request.api_key.empty()) throw std::runtime_error("image model API key is missing");

        json_type content = json_type::array();
        content.push_back({{"type", "text"}, {"text", request.prompt}});
        for (const auto &url: request.reference_urls) {
            content.push_back({{"type", "image_url"}, {"image_url", {{"url", url}}}});
        }
        const json_type body = {
            {"model", request.model},
            {"task_type", request.reference_urls.empty() ? "text2image" : "image2image"},
            {"messages", json_type::array({
                {{"role", "user"}, {"content", std::move(content)}},
            })},
        };

        http::Headers headers = {
            {"content-type", "application/json"},
            {"accept", "application/json"},
        };
        if (request.auth == "x-api-key") {
            headers.push_back({"x-api-key", request.api_key});
        } else {
            headers.push_back({"authorization", "Bearer " + request.api_key});
        }

        const auto response = http::post(http::parse_url(request.endpoint), headers, body.dump(), cancel);
        if (response.status >= 400) {
            std::string message = "image generation failed: HTTP " + std::to_string(response.status);
            try {
                const auto payload = json_type::parse(response.body);
                if (payload.contains("error") && payload["error"].is_object()) {
                    const auto detail = string_field(payload["error"], "message");
                    if (!detail.empty()) message += ": " + detail;
                }
            } catch (...) {
            }
            if (message.find(": ") == std::string::npos && !response.body.empty()) {
                message += ": " + response.body.substr(0, 400);
            }
            throw std::runtime_error(message);
        }

        json_type payload;
        try {
            payload = json_type::parse(response.body);
        } catch (const std::exception &error) {
            throw std::runtime_error(std::string("image generation returned invalid JSON: ") + error.what());
        }
        if (payload.contains("error") && !payload["error"].is_null()) {
            const auto detail = payload["error"].is_object()
                                    ? string_field(payload["error"], "message")
                                    : payload["error"].dump();
            throw std::runtime_error("image generation error: " + (detail.empty() ? payload["error"].dump() : detail));
        }

        Result result;
        if (payload.contains("choices") && payload["choices"].is_array() && !payload["choices"].empty()) {
            const auto &choice = payload["choices"][0];
            if (choice.contains("delta") && choice["delta"].is_object()) {
                const auto &delta = choice["delta"];
                if (delta.contains("image") && delta["image"].is_object()) {
                    const auto &image = delta["image"];
                    result.url = string_field(image, "url");
                    result.width = std::stoi(string_field(image, "width").empty() ? "0" : string_field(image, "width"));
                    result.height = std::stoi(string_field(image, "height").empty() ? "0" : string_field(image, "height"));
                    const auto seed = string_field(image, "seed");
                    if (!seed.empty()) {
                        try {
                            result.seed = std::stoll(seed);
                        } catch (...) {
                        }
                    }
                }
            }
        }
        if (result.url.empty()) {
            throw std::runtime_error("image generation response did not contain an image URL");
        }
        if (payload.contains("tokenhub_usage") && payload["tokenhub_usage"].is_object()) {
            const auto total = string_field(payload["tokenhub_usage"], "total_tokens");
            if (!total.empty()) {
                try {
                    result.tokens = std::stoi(total);
                } catch (...) {
                }
            }
        }
        const auto downloaded = http::get(http::parse_url(result.url), {}, cancel);
        if (downloaded.status >= 400) {
            throw std::runtime_error("image download failed: HTTP " + std::to_string(downloaded.status));
        }
        if (downloaded.body.empty()) throw std::runtime_error("image download returned an empty body");
        result.bytes = downloaded.body;
        std::string content_type;
        if (const auto found = downloaded.headers.find("content-type"); found != downloaded.headers.end()) {
            content_type = found->second;
        }
        result.media_type = media_type_for(content_type, result.url);
        return result;
    }

}
