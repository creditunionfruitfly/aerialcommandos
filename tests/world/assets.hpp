#pragma once
#include "world/stream.hpp"
#include <chrono>
#include <thread>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

namespace world::test {
inline std::filesystem::path directory() {
    return std::filesystem::path(__FILE__).lexically_normal().parent_path().parent_path().parent_path() /
           "theaters/florida";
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

// Use the real decoder, verification and cache. Never proceed on a
// parent tile when the catalog promises finer local geography.
inline const storage::Spec& settle(Stream& stream, Projected p) {
    const auto deadline = std::chrono::steady_clock::now()+std::chrono::seconds(30);
    for (int ready = 0; ready < 2;) {
        stream.update(p);
        if (streaming().misses) throw std::runtime_error(streaming().lastMiss);
        if (std::chrono::steady_clock::now() > deadline) throw std::runtime_error("Chart tiles did not settle");
        ready = streaming().pending ? 0 : ready+1;
        std::this_thread::yield();
    }
    const storage::Spec* finest = nullptr;
    for (const auto& tile : storage::catalog()) {
        if (p.east < tile.west || p.east > tile.east() || p.north < tile.south() || p.north > tile.north) continue;
        if (!atlas().contains(tile)) throw std::runtime_error("Missing " + tile.filename() + " under chart pin");
        if (!finest || tile.spacing < finest->spacing) finest = &tile;
    }
    if (!finest) throw std::runtime_error("Chart pin is outside Florida");
    return *finest;
}
} // namespace world::test
