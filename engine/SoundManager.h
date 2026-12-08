#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

#include <SFML/Audio.hpp>

namespace ECSEngine {

class SoundManager {
public:
    SoundManager() = default;
    ~SoundManager() = default;
    void RegisterSound(const std::string& soundPath, const std::string& soundName);
    sf::Sound& GetSound(const std::string& soundName);

private:
    // Buffers own the decoded audio data. Sound instances reference these
    // buffers, so both collections live for the lifetime of the manager.
    std::unordered_map<std::string, sf::SoundBuffer> mSoundBuffers;
    std::unordered_map<std::string, size_t> mSounds;
    std::vector<sf::Sound> mSoundInstances;
};

}  // namespace ECSEngine
