#include "data/ImageCenter.h"
#include <allegro5/bitmap_io.h>

ImageCenter::~ImageCenter() {
	for(auto &[path, bitmap] : bitmaps) {
		al_destroy_bitmap(bitmap);
	}
}

/**
 * @brief The getter function searches if a bitmap is loaded and return the bitmap. If not loaded, it will try to load the image and return.
 * @details Failed loads return nullptr so callers can report or recover.
 * @param path the image path.
 * @return The corresponding loaded ALLEGRO_BITMAP* instance.
 */
ALLEGRO_BITMAP*
ImageCenter::get(const std::string &path) {
	if (auto* cached = find(path)) return cached;
	auto* bitmap = al_load_bitmap(path.c_str());
	if (bitmap) bitmaps.emplace(path, bitmap);
	return bitmap;
}

ALLEGRO_BITMAP* ImageCenter::find(const std::string& path) const {
	const auto it = bitmaps.find(path);
	return it == bitmaps.end() ? nullptr : it->second;
}
