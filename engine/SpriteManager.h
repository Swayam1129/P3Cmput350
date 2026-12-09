#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "MathUtil.h"
#include <SFML/Graphics/Color.hpp>
#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Texture.hpp>

namespace ECSEngine {

using SpriteID = size_t;

// Owns every sprite used by the game, packed into ONE sprite sheet (texture atlas).
//
// RegisterTexture() copies the requested part of an image file into the next free spot of a
// single kSheetSize x kSheetSize image ("shelf" packing: sprites are placed left to right in
// rows; a new row starts below the tallest sprite of the current row). Because every sprite is
// in the same texture, SpriteSystem can draw all of them with one vertex array per shader.
//
// Lifetime rules:
//   - A SpriteID stays valid for the whole life of the SpriteManager (the engine's lifetime).
//   - GetTexture() returns a reference to a member, valid for the life of the SpriteManager.
//   - GetSprite() returns a reference into a vector: it is invalidated by the next
//     RegisterTexture() call. Keep the SpriteID, not the reference.
class SpriteManager {
public:
    static constexpr unsigned kSheetSize = 2048;  // sprite sheet is kSheetSize x kSheetSize
    static constexpr unsigned kPadding = 2;       // empty pixels around each sprite

    SpriteManager();
    ~SpriteManager() = default;
    SpriteManager(const SpriteManager&) = delete;
    SpriteManager& operator=(const SpriteManager&) = delete;

    // Copies sourceRect of the image at texturePath into the sprite sheet and returns its id.
    // Registering the same file + rect twice returns the same id (it is only copied once).
    // Each image file is read from disk once. If the sheet is full, an error is printed and
    // the id of an empty sprite is returned.
    [[nodiscard]] SpriteID RegisterTexture(const std::string& texturePath, const Rect& sourceRect);

    // Same, but pixels of exactly transparentColor become fully transparent
    // (the background sheet uses solid black where there should be nothing).
    [[nodiscard]] SpriteID RegisterTexture(const std::string& texturePath, const Rect& sourceRect,
                                           const sf::Color& transparentColor);

    // An sf::Sprite showing this sprite's part of the sheet (see lifetime rules above).
    sf::Sprite& GetSprite(SpriteID id);

    // Where the sprite is inside the sprite sheet, in pixels (texture coordinates).
    const sf::FloatRect& GetSheetRect(SpriteID id) const;

    // The sprite sheet texture. Any sprites registered since the last call are uploaded first.
    sf::Texture& GetTexture();

private:
    SpriteID Register(const std::string& texturePath, const Rect& sourceRect,
                      const sf::Color* transparentColor);

    sf::Image mSheetImage;  // CPU copy of the sheet (sprites are copied in here)
    sf::Texture mTexture;   // GPU copy of the sheet; uploaded from mSheetImage when dirty
    bool mDirty = true;

    unsigned mRowMinY = 0;  // top of the current shelf
    unsigned mRowMaxY = 0;  // bottom of the tallest sprite in the current shelf
    unsigned mColMinX = 0;  // first free x in the current shelf

    std::unordered_map<std::string, sf::Image> mImages;       // loaded files, by path
    std::unordered_map<std::string, SpriteID> mSpriteMap;    // "path|x|y|w|h|mask" -> id
    std::vector<sf::FloatRect> mSheetRects;                   // id -> place in the sheet
    std::vector<sf::Sprite> mSprites;                         // id -> sprite using mTexture
};

}  // namespace ECSEngine
