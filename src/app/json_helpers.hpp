#pragma once

/**
 * @file json_helpers.hpp
 * @brief Portable cJSON RAII wrappers, string/number parsing, and local time helpers.
 */

#if __has_include(<cjson/cJSON.h>)
#include <cjson/cJSON.h>
#else
#include <cJSON.h>
#endif

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#if !defined(_WIN32)
#include <unistd.h>
#endif

namespace app::util {

/** @brief RAII deleter for cJSON trees. */
struct CJsonDeleter {
    void operator()(cJSON* p) const {
        if (p) cJSON_Delete(p);
    }
};

using JsonPtr = std::unique_ptr<cJSON, CJsonDeleter>;

/** @brief Read a string field from a cJSON object, returning fallback if missing or non-string. */
inline std::string json_str(const cJSON* obj, const char* key, const char* fallback = "") {
    const cJSON* it = cJSON_GetObjectItemCaseSensitive(obj, key);
    return (cJSON_IsString(it) && it->valuestring) ? std::string(it->valuestring) : std::string(fallback);
}

/** @brief Read a numeric field from a cJSON object, returning fallback if missing or non-number. */
inline double json_num(const cJSON* obj, const char* key, double fallback = 0.0) {
    const cJSON* it = cJSON_GetObjectItemCaseSensitive(obj, key);
    return cJSON_IsNumber(it) ? it->valuedouble : fallback;
}

/** @brief Read an optional float field from a cJSON object. */
inline std::optional<float> json_opt_float(const cJSON* obj, const char* key) {
    const cJSON* it = cJSON_GetObjectItemCaseSensitive(obj, key);
    if (cJSON_IsNumber(it)) return static_cast<float>(it->valuedouble);
    return std::nullopt;
}

/** @brief Serialize a cJSON object to a compact std::string and free the cJSON buffer. */
inline std::string json_dump(const cJSON* obj) {
    if (!obj) return "{}";
    char* raw = cJSON_PrintUnformatted(obj);
    if (!raw) return "{}";
    std::string out(raw);
    cJSON_free(raw);
    return out;
}

/** @brief Build a one-key JSON object with an integer value. */
inline std::string json_kv_int(const char* key, int val) {
    cJSON* obj = cJSON_CreateObject();
    cJSON_AddNumberToObject(obj, key, val);
    std::string out = json_dump(obj);
    cJSON_Delete(obj);
    return out;
}

/** @brief Build a one-key JSON object with a float value rounded to 0.1. */
inline std::string json_kv_float(const char* key, float val) {
    cJSON* obj = cJSON_CreateObject();
    cJSON_AddNumberToObject(obj, key, std::round(val * 10.0) / 10.0);
    std::string out = json_dump(obj);
    cJSON_Delete(obj);
    return out;
}

/** @brief Build a one-key JSON object with a string value. */
inline std::string json_kv_str(const char* key, const std::string& val) {
    cJSON* obj = cJSON_CreateObject();
    cJSON_AddStringToObject(obj, key, val.c_str());
    std::string out = json_dump(obj);
    cJSON_Delete(obj);
    return out;
}

/**
 * @brief Strictly parse a finite floating-point number (rejects NaN, Inf, and trailing garbage).
 */
inline bool parse_float_strict(const std::string& s, float& out) {
    if (s.empty()) return false;
    char* end_ptr = nullptr;
    const float val = std::strtof(s.c_str(), &end_ptr);
    if (end_ptr == s.c_str() || !std::isfinite(val)) return false;
    while (*end_ptr == ' ' || *end_ptr == '\t') ++end_ptr;
    if (*end_ptr != '\0') return false;
    out = val;
    return true;
}

/** @brief Trim leading and trailing ASCII whitespace. */
inline std::string trim_ws(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) {
        s.pop_back();
    }
    std::size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.substr(i);
}

/**
 * @brief Replace UTF-8 superscript cube (³) with ASCII '3' because the trimmed
 * Outfit font glyph set does not embed '³'.
 */
inline std::string sanitize_unit(std::string u) {
    for (std::size_t pos = u.find("\xC2\xB3"); pos != std::string::npos; pos = u.find("\xC2\xB3", pos + 1)) {
        u.replace(pos, 2, "3");
    }
    return u;
}

/** @brief Thread-safe conversion of a time_t timestamp to local std::tm. */
inline std::tm to_local_tm(std::time_t t) {
    std::tm tm_val{};
#ifdef _WIN32
    localtime_s(&tm_val, &t);
#else
    localtime_r(&t, &tm_val);
#endif
    return tm_val;
}

/** @brief Return the current local wall-clock time as std::tm. */
inline std::tm local_time_now() {
    return to_local_tm(std::time(nullptr));
}

/** @brief Extract the Home Assistant domain prefix before the first '.'. */
inline std::string_view entity_domain(std::string_view entity_id) {
    const auto dot = entity_id.find('.');
    return (dot == std::string_view::npos) ? std::string_view{} : entity_id.substr(0, dot);
}

/** @brief Atomically write content to a file using a temporary file and rename. */
inline bool write_file_atomic(const std::string& path, const std::string& content) {
    const std::string tmp_path = path + ".tmp";
    bool write_ok = false;
    {
        std::FILE* f = std::fopen(tmp_path.c_str(), "wb");
        if (f) {
            const std::size_t written = std::fwrite(content.data(), 1, content.size(), f);
            const bool flushed = (std::fflush(f) == 0);
#if !defined(_WIN32)
            const bool synced = (fsync(fileno(f)) == 0);
#else
            const bool synced = true;
#endif
            const int closed = std::fclose(f);
            write_ok = (written == content.size()) && flushed && synced && (closed == 0);
        }
    }
    if (!write_ok) {
        std::remove(tmp_path.c_str());
        return false;
    }
#if defined(_WIN32)
    // Windows std::rename fails when the target exists: remove it first.
    std::remove(path.c_str());
#endif
    if (std::rename(tmp_path.c_str(), path.c_str()) != 0) {
        std::remove(tmp_path.c_str());
        return false;
    }
    return true;
}

} // namespace app::util
