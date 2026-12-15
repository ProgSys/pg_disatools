#pragma once

#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <Util/Debug/PG_DebugOut.h>
#include <Util/PG_Type.h>

namespace PG_JsonUtil {
    /// A missing field keeps the target. For a std::optional a null unsets it.
    static inline void readFromJson(auto& j, const std::string& field, auto& target, unsigned int max = 128u) {
        if (auto it = j.find(field); it != j.end()) {
            using Target = std::remove_cvref_t<decltype(target)>;
            if constexpr (PG_Meta::containerType_v<Target> == PG_Meta::PG_ContainerType_Optional) {
                if (it->is_null()) target.reset();
                else target = it->template get<typename PG_Meta::container<Target>::Element>();
            }
            else {
                it->get_to(target);
                if constexpr (std::is_same_v<decltype(target), std::string>)
                    target.resize(std::min(target.size(), max));
            }
        }
    }

    static inline bool readFromJsonMandatory(auto& j, const std::string& field, auto& target, unsigned int max = 128u) {
        readFromJson(j, field, target, max);

        if constexpr (std::is_same_v<decltype(target), std::string&>) {
            if (target.empty()) {
                OUT_ERROR("'Json is missing the mandatory field '" << field << "'!");
                return false;
            }
        }

        return true;
    }

}
