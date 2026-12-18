module;

#include <nlohmann/json.hpp>

export module json;

export namespace charoite::json {
    using json_type = nlohmann::json;
}