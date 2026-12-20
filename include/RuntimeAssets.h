#pragma once

#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include "data/ImageCenter.h"

class RuntimeAssets {
public:
    bool init();
    std::ostream& log();
    std::filesystem::path resolve(const std::filesystem::path& relative) const;
    std::filesystem::path dataPath(const std::filesystem::path& relative) const;
    ALLEGRO_BITMAP* bitmap(const std::filesystem::path& relative);
    using Texture = std::shared_ptr<ALLEGRO_BITMAP>;
    Texture characterTexture(const std::filesystem::path& relative);
    std::size_t characterBytes() const { return liveCharacterBytes; }

private:
    std::filesystem::path root;
    std::filesystem::path dataRoot;
    std::ofstream logFile;
    ImageCenter images;
    std::map<std::filesystem::path,std::weak_ptr<ALLEGRO_BITMAP>> characterImages;
    std::size_t liveCharacterBytes=0;
};
