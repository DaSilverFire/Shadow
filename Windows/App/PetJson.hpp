#pragma once
#include "PetMesh.hpp"
#include "../ThirdParty/nlohmann/json.hpp"
#include <string_view>

namespace win::exchange {
using Json = nlohmann::json;
using std::string;
// Limit work on tiny nested values as well as bytes in large base64 fields.
inline Json parse(std::string_view bytes) {
    size_t nodes = 0;
    size_t budget = 400000;
    try {
        return Json::parse(bytes.begin(), bytes.end(), [&](int depth, Json::parse_event_t event, Json &item) {
            // Each of 240,000 local drawing points emits six parser events.
            // Keep the original ceiling for files without a drawing timeline.
            if (event == Json::parse_event_t::key && depth <= 3 && item == "expressions")
                budget = 2700000;
            require(depth <= 64 && ++nodes <= budget, large);
            return true;
        });
    } catch (const Json::exception &) {
        throw std::runtime_error("This file contains invalid JSON.");
    }
}
inline bool has(const Json &j, const char *key) {
    return j.contains(key) && !j.at(key).is_null();
}
inline const Json &list(const Json &j, const char *key) {
    const auto &a = j.at(key);
    require(a.is_array());
    return a;
}
inline const Json &element(const Json &a, int i) {
    require(a.is_array() && i >= 0 && size_t(i) < a.size());
    return a[size_t(i)];
}
inline double numberOf(const Json &v) {
    require(v.is_number() && std::isfinite(v.get<double>()), profile);
    return v.get<double>();
}
inline int integer(const Json &v, int maximum = INT_MAX) {
    const double n = numberOf(v);
    require(n >= 0 && n <= maximum && n == std::floor(n));
    return int(n);
}
inline int field(const Json &j, const char *key, int fallback) {
    return has(j, key) ? integer(j.at(key)) : fallback;
}
inline string word(const Json &v, size_t limitBytes = 512) {
    require(v.is_string(), profile);
    const auto &s = v.get_ref<const string &>();
    require(s.size() <= limitBytes && s.find('\0') == string::npos, profile);
    return s;
}
} // namespace win::exchange
