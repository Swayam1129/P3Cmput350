#include "SpriteManager.h"

#include <cassert>
#include <iostream>
#include <sstream>

namespace ECSEngine {

SpriteManager::SpriteManager() : mSheetImage({kSheetSize, kSheetSize}, sf::Color::Transparent) {
    // id 0 is a 1x1 transparent sprite, returned when something goes wrong
    mSheetRects.push_back(sf::FloatRect({0.0f, 0.0f}, {1.0f, 1.0f}));
    mSprites.emplace_back(mTexture, sf::IntRect({0, 0}, {1, 1}));
    mColMinX = 1 + kPadding;
    mRowMaxY = 1;
}

SpriteID SpriteManager::RegisterTexture(const std::string& texturePath, const Rect& sourceRect) {
    return Register(texturePath, sourceRect, nullptr);
}

SpriteID SpriteManager::RegisterTexture(const std::string& texturePath, const Rect& sourceRect,
                                        const sf::Color& transparentColor) {
    return Register(texturePath, sourceRect, &transparentColor);
}

SpriteID SpriteManager::Register(const std::string& texturePath, const Rect& sourceRect,
                                 const sf::Color* transparentColor) {
    std::ostringstream key;
    key << texturePath << '|' << sourceRect.topLeft.x << '|' << sourceRect.topLeft.y << '|'
        << sourceRect.width << '|' << sourceRect.height << '|'
        << (transparentColor ? transparentColor->toInteger() : 0u) << (transparentColor ? "m" : "");
    auto found = mSpriteMap.find(key.str());
    if (found != mSpriteMap.end()) return found->second;

    // Load each file only once.
    auto it = mImages.find(texturePath);
    if (it == mImages.end()) {
        sf::Image image;
        if (!image.loadFromFile(texturePath)) {
            std::cerr << "SpriteManager: failed to load " << texturePath << "\n";
            return 0;
        }
        it = mImages.emplace(texturePath, std::move(image)).first;
    }
    const sf::Image& source = it->second;

    unsigned w = static_cast<unsigned>(sourceRect.width);
    unsigned h = static_cast<unsigned>(sourceRect.height);
    unsigned sx = static_cast<unsigned>(sourceRect.topLeft.x);
    unsigned sy = static_cast<unsigned>(sourceRect.topLeft.y);
    if (sx + w > source.getSize().x || sy + h > source.getSize().y) {
        std::cerr << "SpriteManager: rect is outside " << texturePath << "\n";
        return 0;
    }

    // Shelf packing: next spot in this row, or start a new row under the tallest sprite.
    if (mColMinX + w + kPadding > kSheetSize) {
        mRowMinY = mRowMaxY + kPadding;
        mColMinX = 0;
    }
    if (mRowMinY + h + kPadding > kSheetSize) {
        std::cerr << "SpriteManager: sprite sheet is full, cannot add " << texturePath << "\n";
        return 0;
    }
    unsigned dx = mColMinX, dy = mRowMinY;
    mColMinX += w + kPadding;
    if (dy + h > mRowMaxY) mRowMaxY = dy + h;

    for (unsigned y = 0; y < h; ++y) {
        for (unsigned x = 0; x < w; ++x) {
            sf::Color c = source.getPixel({sx + x, sy + y});
            if (transparentColor && c.r == transparentColor->r && c.g == transparentColor->g &&
                c.b == transparentColor->b)
                c = sf::Color::Transparent;
            mSheetImage.setPixel({dx + x, dy + y}, c);
        }
    }
    mDirty = true;

    SpriteID id = mSheetRects.size();
    mSheetRects.push_back(sf::FloatRect({static_cast<float>(dx), static_cast<float>(dy)},
                                        {static_cast<float>(w), static_cast<float>(h)}));
    mSprites.emplace_back(mTexture, sf::IntRect({static_cast<int>(dx), static_cast<int>(dy)},
                                                {static_cast<int>(w), static_cast<int>(h)}));
    mSpriteMap[key.str()] = id;
    return id;
}

sf::Sprite& SpriteManager::GetSprite(SpriteID id) {
    assert(id < mSprites.size());
    GetTexture();  // make sure the sheet is uploaded before the sprite is drawn
    return mSprites[id];
}

const sf::FloatRect& SpriteManager::GetSheetRect(SpriteID id) const {
    assert(id < mSheetRects.size());
    return mSheetRects[id];
}

sf::Texture& SpriteManager::GetTexture() {
    if (mDirty) {
        if (!mTexture.loadFromImage(mSheetImage))
            std::cerr << "SpriteManager: could not create the sprite sheet texture\n";
        mDirty = false;
    }
    return mTexture;
}

}  // namespace ECSEngine
