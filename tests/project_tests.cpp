#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include "a3d/project/project_document.hpp"

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (condition) std::cout << "[PASS] " << message << '\n';
    else { std::cerr << "[FAIL] " << message << '\n'; ++failures; }
}
}

int main() {
    a3d::ProjectDocument document("Robot Scene");
    check(static_cast<bool>(document.set_settings({30, 0.01F})), "Accept valid project settings");
    check(!document.set_settings({0, 1.0F}), "Reject invalid project frame rate");
    check(!document.set_name(std::string("Bad\0Name", 8)), "Reject NUL in project name");

    check(static_cast<bool>(document.add_asset(
        {1001, a3d::AssetKind::Mesh, "Assets/Models/robot.mesh"})), "Register relative mesh asset");
    check(!document.add_asset(
        {1002, a3d::AssetKind::Texture, "../outside.png"}), "Reject parent-directory traversal");
    check(!document.add_asset(
        {1003, a3d::AssetKind::Texture, "C:\\outside.png"}), "Reject Windows-style path on non-Windows host");
    check(!document.add_asset(
        {1004, static_cast<a3d::AssetKind>(99), "Assets/invalid.asset"}), "Reject unknown asset kind");
    check(!document.add_asset(
        {1001, a3d::AssetKind::Material, "Assets/Materials/robot.mat"}), "Reject duplicate asset ID");

    const auto project_file = std::filesystem::temp_directory_path() / "a3d-project-format-test.a3d";
    const std::string path = project_file.string();
    check(static_cast<bool>(a3d::ProjectArchive::save(path, document)), "Save versioned project archive");
    check(static_cast<bool>(a3d::ProjectArchive::save(path, document)),
          "Replace existing archive on supported host filesystems");

    const auto loaded = a3d::ProjectArchive::load(path);
    check(static_cast<bool>(loaded), "Load project archive");
    if (loaded) {
        check(loaded.value().name() == "Robot Scene", "Restore project name");
        check(loaded.value().settings().frames_per_second == 30, "Restore project frame rate");
        check(loaded.value().assets().size() == 1, "Restore asset catalogue");
    }

    const std::string corrupted_path = path + ".corrupt";
    {
        std::ifstream input(path, std::ios::binary);
        std::ofstream output(corrupted_path, std::ios::binary | std::ios::trunc);
        std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        if (!bytes.empty()) bytes.back() = static_cast<char>(bytes.back() ^ 0x5A);
        output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    }
    check(!a3d::ProjectArchive::load(corrupted_path), "Reject corrupted archive payload");
    check(!a3d::ProjectArchive::load(path + ".missing"), "Return a controlled error for missing project");

    std::error_code error;
    std::filesystem::remove(project_file, error);
    std::filesystem::remove(corrupted_path, error);
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
