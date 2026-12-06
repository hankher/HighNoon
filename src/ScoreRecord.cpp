#include "ScoreRecord.h"
#include <fstream>
#include <utility>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

void ScoreRecord::open(std::filesystem::path path) {
    file=std::move(path);
    std::ifstream saved(file);
    int score=0;
    high=(saved>>score) && score>=0 ? score : 0;
}

// 先把新紀錄完整寫入暫存檔，再替換舊檔，避免寫到一半破壞舊紀錄。
bool ScoreRecord::update(int score) {
    if (score<=high || file.empty()) return true;
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(),error);
    if (error) return false;
    auto temporary=file;
    temporary+=".tmp";
    {
        std::ofstream pending(temporary);
        if (!(pending<<score<<'\n')) return false;
        pending.close();
        if (!pending) return false;
    }
#ifdef _WIN32
    if (!MoveFileExW(temporary.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return false;
#else
    std::filesystem::rename(temporary,file,error);
    if (error) return false;
#endif
    high=score;
    return true;
}
