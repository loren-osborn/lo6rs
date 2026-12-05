#pragma once
#include <filesystem>
#include <random>
#include <stdexcept>
#include <string>

// Independent test processes (including different compiler builds) must not
// share a fixed temporary directory or remove one another's fixtures.
class CTestDirectory {
    std::filesystem::path m_path;

public:
    explicit CTestDirectory(const std::string& prefix) {
        std::random_device random;
        for (unsigned i = 0; i < 100; ++i) {
            auto path = std::filesystem::temp_directory_path() /
                        (prefix + "-" + std::to_string(random()) + "-" + std::to_string(random()));
            if (std::filesystem::create_directory(path)) {
                m_path = std::move(path);
                return;
            }
        }
        throw std::runtime_error("cannot allocate test directory");
    }
    ~CTestDirectory() {
        std::error_code ignored;
        std::filesystem::remove_all(m_path, ignored);
    }
    CTestDirectory(const CTestDirectory&) = delete;
    CTestDirectory& operator=(const CTestDirectory&) = delete;
    const std::filesystem::path& path() const noexcept {
        return m_path;
    }
};
