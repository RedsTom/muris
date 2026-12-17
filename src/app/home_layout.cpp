#include "home_layout.hpp"

#include "json_helpers.hpp"

#include <algorithm>

namespace app {

const std::vector<const char*>& home_widget_types() {
    static const std::vector<const char*> types = {
        "clock", "weather", "scenes", "lights", "sensors", "energy", "alerts"
    };
    return types;
}

bool is_known_home_widget(const std::string& type) {
    const auto& types = home_widget_types();
    return std::find(types.begin(), types.end(), type) != types.end();
}

HomeLayout default_home_layout() {
    HomeLayout l;
    for (const char* type : home_widget_types()) {
        HomeWidgetConfig w;
        w.type = type;
        w.enabled = (std::string(type) == "clock" || std::string(type) == "weather");
        l.widgets.push_back(std::move(w));
    }
    return l;
}

HomeLayout parse_home_layout(const std::string& json_text) {
    if (json_text.empty()) return default_home_layout();
    util::JsonPtr root(cJSON_Parse(json_text.c_str()));
    if (!root || !cJSON_IsObject(root.get())) return default_home_layout();
    const cJSON* ver = cJSON_GetObjectItemCaseSensitive(root.get(), "v");
    if (!cJSON_IsNumber(ver) || ver->valueint != 1) return default_home_layout();

    HomeLayout out;
    cJSON* arr = cJSON_GetObjectItemCaseSensitive(root.get(), "widgets");
    if (!cJSON_IsArray(arr)) return default_home_layout();
    cJSON* item = nullptr;
    cJSON_ArrayForEach(item, arr) {
        if (!cJSON_IsObject(item)) continue;
        HomeWidgetConfig w;
        w.type = util::json_str(item, "type");
        if (!is_known_home_widget(w.type)) continue;
        if (std::any_of(out.widgets.begin(), out.widgets.end(),
                        [&](const HomeWidgetConfig& e) { return e.type == w.type; })) {
            continue;
        }
        w.enabled = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(item, "enabled"));
        w.option = static_cast<int>(util::json_num(item, "option", 0.0));
        if (const cJSON* ents = cJSON_GetObjectItemCaseSensitive(item, "entities"); cJSON_IsArray(ents)) {
            const cJSON* e = nullptr;
            cJSON_ArrayForEach(e, ents) {
                if (w.entities.size() >= kMaxWidgetEntities) break;
                if (cJSON_IsString(e) && e->valuestring && e->valuestring[0]) {
                    w.entities.emplace_back(e->valuestring);
                }
            }
        }
        out.widgets.push_back(std::move(w));
        if (out.widgets.size() >= kMaxHomeWidgets) break;
    }
    if (out.widgets.empty()) return default_home_layout();
    bool selected = false;
    for (auto& w : out.widgets) {
        if (w.type == "clock") { w.enabled = true; continue; }
        if (w.enabled && !selected) selected = true;
        else if (w.enabled) w.enabled = false;
    }
    return out;
}

std::string selected_home_widget(const HomeLayout& layout) {
    for (const auto& w : layout.widgets) {
        if (w.type != "clock" && w.enabled) return w.type;
    }
    return {};
}

void set_home_widget_type(HomeLayout& layout, const std::string& type) {
    for (auto& w : layout.widgets) {
        if (w.type == "clock") { w.enabled = true; continue; }
        w.enabled = (w.type == type);
    }
}

std::string serialize_home_layout(const HomeLayout& layout) {
    util::JsonPtr root(cJSON_CreateObject());
    cJSON_AddNumberToObject(root.get(), "v", 1);
    cJSON* arr = cJSON_AddArrayToObject(root.get(), "widgets");
    for (const auto& w : layout.widgets) {
        if (!is_known_home_widget(w.type) || arr == nullptr) continue;
        if (cJSON_GetArraySize(arr) >= static_cast<int>(kMaxHomeWidgets)) break;
        cJSON* o = cJSON_CreateObject();
        cJSON_AddStringToObject(o, "type", w.type.c_str());
        cJSON_AddBoolToObject(o, "enabled", w.enabled);
        cJSON_AddNumberToObject(o, "option", w.option);
        cJSON* ents = cJSON_AddArrayToObject(o, "entities");
        for (std::size_t i = 0; i < w.entities.size() && i < kMaxWidgetEntities; ++i) {
            cJSON_AddItemToArray(ents, cJSON_CreateString(w.entities[i].c_str()));
        }
        cJSON_AddItemToArray(arr, o);
    }
    return util::json_dump(root.get());
}

} // namespace app
