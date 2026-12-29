#pragma once
#include "world/storage.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace world::test {
inline std::filesystem::path directory() {
    return std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() / "theaters/florida";
}
inline bool ci() {
#ifdef _MSC_VER
    char* text = nullptr;
    std::size_t size = 0;
    const auto ok = _dupenv_s(&text, &size, "CI");
    std::free(text);
    return ok == 0 && size != 0;
#else
    return std::getenv("CI") != nullptr;
#endif
}

// An explicit LFS pointer is allowed for local development without map assets.
// Corrupt, missing or partly downloaded tiles always fail. CI needs every byte.
inline bool available() {
    unsigned pointers = 0;
    for (const auto& tile : storage::catalog()) {
        const auto path = directory() / tile.filename();
        if (std::filesystem::file_size(path) == tile.bytes) continue;
        std::ifstream file(path);
        std::string line;
        std::getline(file, line);
        if (line != "version https://git-lfs.github.com/spec/v1") throw std::runtime_error("Invalid " + tile.filename());
        ++pointers;
    }
    if (!pointers) return true;
    if (ci() || pointers != storage::catalog().size()) throw std::runtime_error("Fetch all terrain tiles with Git LFS");
    std::cout << "SKIP terrain payloads. Fetch with git lfs pull --include='theaters/florida/*.tile'\n";
    return false;
}
} // namespace world::test
