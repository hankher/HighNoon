#ifndef IMAGECENTER_H_INCLUDED
#define IMAGECENTER_H_INCLUDED

#include <map>
#include <string>
#include <allegro5/bitmap.h>

/**
 * @brief Stores and manages bitmaps.
 * @details ImageCenter loads bitmap data dynamically and persistently. That is, an image will only be loaded when demanded by getter function, and will be stored inside memory once loaded.
 * Cached bitmaps remain valid until the owning ImageCenter is destroyed.
 */
class ImageCenter
{
public:
	ImageCenter() = default;
	ImageCenter(const ImageCenter&) = delete;
	ImageCenter& operator=(const ImageCenter&) = delete;
	~ImageCenter();
	ALLEGRO_BITMAP *find(const std::string &path) const;
	ALLEGRO_BITMAP *get(const std::string &path);
private:
	/**
	 * @brief All loaded bitmaps are stored in this map container.
	 * @details The key object of this map is the image path. Make sure the path must be the same if the same image will be queried multiple times, otherwise the image will be duplicately loaded.
	 */
	std::map<std::string, ALLEGRO_BITMAP*> bitmaps;
};

#endif
