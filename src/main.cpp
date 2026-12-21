#include <iostream>

#include "geode/version.hpp"

int main() {
    std::cout << "Geode - custom Geometry Dash mod loader project\n";
    std::cout << "Version: "
              << geode::version_major << '.'
              << geode::version_minor << '.'
              << geode::version_patch << '\n';
    std::cout << "\n";
    std::cout << "Development scaffold is running.\n";
    std::cout << "The mod-loading system has not been implemented yet.\n";

    return 0;
}
