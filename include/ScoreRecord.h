#pragma once
#include <filesystem>

class ScoreRecord {
public:
    void open(std::filesystem::path path);
    bool update(int score);
    int best() const { return high; }

private:
    std::filesystem::path file;
    int high=0;
};
