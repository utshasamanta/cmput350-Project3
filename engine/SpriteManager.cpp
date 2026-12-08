#include "SpriteManager.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <sstream>
#include <stdexcept>

namespace ECSEngine {

SpriteID SpriteManager::RegisterTexture(const std::string& texturePath, const Rect& sourceRect,
                                        unsigned int maxPackedDimension) {
    if (mFinalized) {
        throw std::logic_error("Cannot register sprites after finalizing the atlas");
    }

    const sf::IntRect inputRect(
        {static_cast<int>(sourceRect.topLeft.x), static_cast<int>(sourceRect.topLeft.y)},
        {static_cast<int>(sourceRect.width), static_cast<int>(sourceRect.height)});
    if (maxPackedDimension == 0 || inputRect.position.x < 0 || inputRect.position.y < 0 ||
        inputRect.size.x <= 0 || inputRect.size.y <= 0) {
        throw std::invalid_argument("Sprite rectangle and packed dimensions must be positive");
    }

    std::ostringstream key;
    key << texturePath << ':' << inputRect.position.x << ':' << inputRect.position.y << ':'
        << inputRect.size.x << ':' << inputRect.size.y << ':' << maxPackedDimension;
    const auto existing = mRegisteredRegions.find(key.str());
    if (existing != mRegisteredRegions.end()) {
        return existing->second;
    }

    auto [source, inserted] = mSourceImages.try_emplace(texturePath);
    if (inserted && !source->second.loadFromFile(texturePath)) {
        mSourceImages.erase(source);
        throw std::runtime_error("Failed to load sprite image: " + texturePath);
    }
    const auto sourceSize = source->second.getSize();
    if (static_cast<unsigned int>(inputRect.position.x + inputRect.size.x) > sourceSize.x ||
        static_cast<unsigned int>(inputRect.position.y + inputRect.size.y) > sourceSize.y) {
        throw std::out_of_range("Sprite source rectangle exceeds image: " + texturePath);
    }

    if (mAtlasLimit == 0) {
        const auto maximum = std::min(sf::Texture::getMaximumSize(), 4096U);
        mAtlasLimit = std::bit_floor(maximum);
        if (mAtlasLimit < 256U) {
            throw std::runtime_error("Graphics hardware supports textures smaller than 256 pixels");
        }
        mAtlasImage.resize({mAtlasLimit, mAtlasLimit}, sf::Color::Transparent);
    }

    constexpr unsigned int padding = 2;
    const unsigned int maxSpriteDimension = std::min(maxPackedDimension, mAtlasLimit / 4U);
    const float scale = std::min(
        1.0f, std::min(static_cast<float>(maxSpriteDimension) / inputRect.size.x,
                       static_cast<float>(maxSpriteDimension) / inputRect.size.y));
    const unsigned int packedWidth =
        std::max(1U, static_cast<unsigned int>(std::floor(inputRect.size.x * scale)));
    const unsigned int packedHeight =
        std::max(1U, static_cast<unsigned int>(std::floor(inputRect.size.y * scale)));

    const unsigned int outerWidth = packedWidth + padding * 2;
    const unsigned int outerHeight = packedHeight + padding * 2;
    if (mPackX + outerWidth > mAtlasLimit) {
        mPackX = padding;
        mPackY += mRowHeight;
        mRowHeight = 0;
    }
    if (mPackY + outerHeight > mAtlasLimit) {
        throw std::runtime_error("Sprite atlas capacity exceeded while adding: " + texturePath);
    }

    sf::Image packedImage({packedWidth, packedHeight}, sf::Color::Transparent);
    for (unsigned int y = 0; y < packedHeight; ++y) {
        const auto sourceY = static_cast<unsigned int>(inputRect.position.y) +
                             y * static_cast<unsigned int>(inputRect.size.y) / packedHeight;
        for (unsigned int x = 0; x < packedWidth; ++x) {
            const auto sourceX = static_cast<unsigned int>(inputRect.position.x) +
                                 x * static_cast<unsigned int>(inputRect.size.x) / packedWidth;
            packedImage.setPixel({x, y}, source->second.getPixel({sourceX, sourceY}));
        }
    }

    for (int y = -static_cast<int>(padding);
         y < static_cast<int>(packedHeight + padding); ++y) {
        for (int x = -static_cast<int>(padding);
             x < static_cast<int>(packedWidth + padding); ++x) {
            const auto sourceX = static_cast<unsigned int>(
                std::clamp(x, 0, static_cast<int>(packedWidth) - 1));
            const auto sourceY = static_cast<unsigned int>(
                std::clamp(y, 0, static_cast<int>(packedHeight) - 1));
            const auto atlasX = static_cast<unsigned int>(
                static_cast<int>(mPackX + padding) + x);
            const auto atlasY = static_cast<unsigned int>(
                static_cast<int>(mPackY + padding) + y);
            mAtlasImage.setPixel({atlasX, atlasY}, packedImage.getPixel({sourceX, sourceY}));
        }
    }

    const SpriteID id = mTextureRects.size();
    mTextureRects.emplace_back(
        sf::Vector2i(static_cast<int>(mPackX + padding), static_cast<int>(mPackY + padding)),
        sf::Vector2i(static_cast<int>(packedWidth), static_cast<int>(packedHeight)));
    mRegisteredRegions.emplace(key.str(), id);
    mPackX += outerWidth;
    mRowHeight = std::max(mRowHeight, outerHeight);
    mUsedWidth = std::max(mUsedWidth, mPackX);
    mUsedHeight = std::max(mUsedHeight, mPackY + mRowHeight);
    return id;
}

void SpriteManager::Finalize() {
    if (mFinalized) {
        return;
    }
    if (mTextureRects.empty()) {
        throw std::logic_error("Cannot finalize an empty sprite atlas");
    }

    const auto atlasWidth = std::bit_ceil(mUsedWidth);
    const auto atlasHeight = std::bit_ceil(mUsedHeight);
    sf::Image compactAtlas({atlasWidth, atlasHeight}, sf::Color::Transparent);
    const sf::IntRect usedRegion({0, 0},
                                 {static_cast<int>(mUsedWidth), static_cast<int>(mUsedHeight)});
    if (!compactAtlas.copy(mAtlasImage, {0, 0}, usedRegion)) {
        throw std::runtime_error("Failed to compact the sprite atlas");
    }
    if (!mAtlasTexture.loadFromImage(compactAtlas)) {
        throw std::runtime_error("Failed to upload the sprite atlas to the graphics device");
    }
    mAtlasTexture.setSmooth(false);

    mSprites.reserve(mTextureRects.size());
    for (const auto& textureRect : mTextureRects) {
        sf::Sprite sprite(mAtlasTexture);
        sprite.setTextureRect(textureRect);
        mSprites.push_back(std::move(sprite));
    }
    mAtlasImage = sf::Image{};
    mFinalized = true;
}

sf::Sprite& SpriteManager::GetSprite(SpriteID id) {
    if (!mFinalized || id >= mSprites.size()) {
        throw std::out_of_range("Invalid SpriteID");
    }
    return mSprites[id];
}

const sf::Texture& SpriteManager::GetTexture(SpriteID id) const {
    if (!mFinalized || id >= mTextureRects.size()) {
        throw std::out_of_range("Invalid SpriteID");
    }
    return mAtlasTexture;
}

const sf::IntRect& SpriteManager::GetTextureRect(SpriteID id) const {
    if (id >= mTextureRects.size()) {
        throw std::out_of_range("Invalid SpriteID");
    }
    return mTextureRects[id];
}

}  // namespace ECSEngine
