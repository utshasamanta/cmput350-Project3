#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

#include "MathUtil.h"
#include <SFML/Graphics/Image.hpp>
#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/Texture.hpp>

namespace ECSEngine {

using SpriteID = size_t;

class SpriteManager {
public:
    SpriteManager() = default;
    ~SpriteManager() = default;
    [[nodiscard]] SpriteID RegisterTexture(const std::string& texturePath, const Rect& sourceRect,
                                           unsigned int maxPackedDimension = 768U);
    void Finalize();
    sf::Sprite& GetSprite(SpriteID id);
    [[nodiscard]] const sf::Texture& GetTexture(SpriteID id) const;
    [[nodiscard]] const sf::IntRect& GetTextureRect(SpriteID id) const;

private:
    std::unordered_map<std::string, sf::Image> mSourceImages;
    std::unordered_map<std::string, SpriteID> mRegisteredRegions;
    sf::Image mAtlasImage;
    sf::Texture mAtlasTexture;
    std::vector<sf::IntRect> mTextureRects;
    std::vector<sf::Sprite> mSprites;
    unsigned int mAtlasLimit{0};
    unsigned int mPackX{2};
    unsigned int mPackY{2};
    unsigned int mRowHeight{0};
    unsigned int mUsedWidth{0};
    unsigned int mUsedHeight{0};
    bool mFinalized{false};
};

}  // namespace ECSEngine
