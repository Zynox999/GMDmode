#pragma once

#include <string>

namespace geode {

struct ModInfo {
    std::string id;
    std::string name;
    std::string version;
    std::string description;
    std::string directory;
    bool enabled{false};
};

} // namespace geode
