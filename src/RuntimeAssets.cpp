#include "RuntimeAssets.h"

#include <allegro5/allegro.h>
#include <allegro5/allegro_image.h>
#include <iostream>
#include <memory>

bool RuntimeAssets::init() {
    const std::unique_ptr<ALLEGRO_PATH, decltype(&al_destroy_path)> executablePath(
        al_get_standard_path(ALLEGRO_EXENAME_PATH), al_destroy_path);
    const char* name = executablePath
        ? al_path_cstr(executablePath.get(), ALLEGRO_NATIVE_PATH_SEP) : nullptr;
    if (!name || !*name) {
        std::cerr << "Unable to resolve the running executable path.\n";
        return false;
    }
    const auto executable = std::filesystem::u8path(name);
    root = executable.parent_path();
    dataRoot = root;
#ifdef __APPLE__
    const auto contents = root.parent_path();
    if (root.filename()=="MacOS" && contents.filename()=="Contents" &&
        contents.parent_path().extension()==".app") {
        root = contents / "Resources";
        const std::unique_ptr<ALLEGRO_PATH, decltype(&al_destroy_path)> home(
            al_get_standard_path(ALLEGRO_USER_HOME_PATH), al_destroy_path);
        const char* userHome = home ? al_path_cstr(home.get(), ALLEGRO_NATIVE_PATH_SEP) : nullptr;
        if (!userHome || !*userHome) {
            std::cerr << "Unable to locate the user home directory.\n";
            return false;
        }
        dataRoot = std::filesystem::u8path(userHome) / "Library" / "Application Support" / "High Noon";
        std::error_code error;
        std::filesystem::create_directories(dataRoot, error);
        if (error) {
            std::cerr << "Unable to create " << dataRoot << ": " << error.message() << '\n';
            return false;
        }
    }
#endif
    logFile.open(dataPath("asset_log.txt"), std::ios::trunc);
    if (!logFile) std::cerr << "Unable to write " << dataPath("asset_log.txt") << '\n';
    log() << std::unitbuf << "High Noon | resource diagnostics\n"
          << "Build: " << __DATE__ << ' ' << __TIME__ << '\n'
          << "Executable: " << executable.u8string() << '\n'
          << "Asset root: " << root.u8string() << '\n';
    std::error_code error;
    const auto cwd = std::filesystem::current_path(error);
    log() << "Working directory: " << (error ? error.message() : cwd.u8string()) << '\n';
    return true;
}

std::ostream& RuntimeAssets::log() {
    if (logFile) return logFile;
    return std::cerr;
}

std::filesystem::path RuntimeAssets::resolve(const std::filesystem::path& relative) const {
    return root / relative;
}

std::filesystem::path RuntimeAssets::dataPath(const std::filesystem::path& relative) const {
    return dataRoot / relative;
}

ALLEGRO_BITMAP* RuntimeAssets::bitmap(const std::filesystem::path& relative) {
    const auto path = resolve(relative);
    const auto name = path.u8string();
    if (auto* cached = images.find(name)) return cached;
    const double started=al_get_time();
    auto* bitmap = images.get(name);
    log() << "Image " << name << ": ";
    if (bitmap) {
        log() << "LOADED " << al_get_bitmap_width(bitmap) << 'x'
              << al_get_bitmap_height(bitmap) << " load_ms=" << (al_get_time()-started)*1000 << '\n';
    } else {
        std::error_code error;
        const bool exists = std::filesystem::is_regular_file(path, error);
        log() << (exists ? "DECODE FAILED" : "UNAVAILABLE")
              << (error ? " (" + error.message() + ")" : "") << '\n';
    }
    return bitmap;
}

RuntimeAssets::Texture RuntimeAssets::characterTexture(const std::filesystem::path& relative) {
    const auto path=resolve(relative);
    auto found=characterImages.find(path);
    if (found!=characterImages.end())
        if (auto existing=found->second.lock()) return existing;
    auto* bitmap=al_load_bitmap(path.u8string().c_str());
    if (!bitmap) {
        log()<<"Character texture unavailable: "<<relative.u8string()<<'\n';
        return {};
    }
    const int width=al_get_bitmap_width(bitmap), height=al_get_bitmap_height(bitmap);
    const auto bytes=std::size_t(width)*height*4;
    liveCharacterBytes+=bytes;
    // 圖集持有 shared_ptr。快取只留 weak_ptr，釋放角色外觀時就能回收貼圖。
    auto texture=Texture(bitmap,[this,path,bytes](ALLEGRO_BITMAP* owned) {
        al_destroy_bitmap(owned);
        characterImages.erase(path);
        liveCharacterBytes-=bytes;
    });
    characterImages[path]=texture;
    log()<<"Character texture "<<relative.u8string()<<" LOADED "<<width<<'x'<<height
         <<" live_rgba="<<liveCharacterBytes<<'\n';
    return texture;
}
