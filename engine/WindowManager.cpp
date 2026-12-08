#include "WindowManager.h"
#include <utility>
#include <algorithm>
#include <cstdint>
#include <stdexcept>

#include <algorithm>
#include <cstdint>

namespace ECSEngine {


WindowManager::WindowManager(std::shared_ptr<sf::RenderWindow> window)
    : mWindow(std::move(window)), mWorldCenter(0.0f, 0.0f), mWorldUnitsPerPixel(1.0f) {
        if (!mWindow) {
            throw std::invalid_argument("Window pointer cannot be null");
        }

        const auto bounds = GetWindowBounds();
        mWorldCenter = {bounds.width / 2.0f, bounds.height / 2.0f};
}

WindowManager::WindowManager(unsigned int width, unsigned int height, const std::string& title)
    : mWindow(std::make_shared<sf::RenderWindow>(sf::VideoMode({width, height}), title)),
      mWorldCenter(static_cast<float>(width) / 2.0f, static_cast<float>(height) / 2.0f),
      mWorldUnitsPerPixel(1.0f) {
        mWindow->setFramerateLimit(60);
        // AI-assisted: keep drawing in the original game coordinates as the window resizes.
        mWindow->setView(sf::View(sf::FloatRect{
            {0.0f, 0.0f}, {static_cast<float>(width), static_cast<float>(height)}}));
        UpdateViewport();
      }

std::shared_ptr<sf::RenderWindow> WindowManager::GetWindow() const { return mWindow; }

Rect WindowManager::GetWindowBounds() const {
    const auto size = mWindow->getView().getSize();
    return {{0.0f, 0.0f}, size.x, size.y};
}

// AI-assisted: fit the game view inside the window without stretching it.
void WindowManager::UpdateViewport() {
    const auto windowSize = mWindow->getSize();
    if (windowSize.x == 0 || windowSize.y == 0) {
        return;
    }

    auto view = mWindow->getView();
    const auto viewSize = view.getSize();
    const float windowAspect = static_cast<float>(windowSize.x) / windowSize.y;
    const float viewAspect = viewSize.x / viewSize.y;
    sf::FloatRect viewport{{0.0f, 0.0f}, {1.0f, 1.0f}};
    if (windowAspect > viewAspect) {
        viewport.size.x = viewAspect / windowAspect;
        viewport.position.x = (1.0f - viewport.size.x) / 2.0f;
    } else {
        viewport.size.y = windowAspect / viewAspect;
        viewport.position.y = (1.0f - viewport.size.y) / 2.0f;
    }
    view.setViewport(viewport);
    mWindow->setView(view);
}

void WindowManager::DebugDrawRect(const Rect& r, int red, int green, int blue, int alpha) {
    const auto screen = WorldToWindow(r);
    sf::RectangleShape shape({screen.width, screen.height});
    shape.setPosition({screen.topLeft.x, screen.topLeft.y});
    shape.setFillColor(sf::Color(static_cast<std::uint8_t>(red), static_cast<std::uint8_t>(green),
                                static_cast<std::uint8_t>(blue), static_cast<std::uint8_t>(alpha)));
    mWindow->draw(shape);
}

void WindowManager::DebugFrameRect(const Rect& r, int red, int green, int blue, int alpha) {
    const auto screen = WorldToWindow(r);
    sf::RectangleShape shape({screen.width, screen.height});
    shape.setPosition({screen.topLeft.x, screen.topLeft.y});
    shape.setFillColor(sf::Color::Transparent);
    shape.setOutlineThickness(1.0f);
    shape.setOutlineColor(sf::Color(static_cast<std::uint8_t>(red), static_cast<std::uint8_t>(green),
                                   static_cast<std::uint8_t>(blue), static_cast<std::uint8_t>(alpha)));
    mWindow->draw(shape);
}

Rect WindowManager::WindowToWorld(const Rect& rect) const {
    return {
        WindowToWorld(rect.topLeft),
        WindowToWorld(rect.width),
        WindowToWorld(rect.height)
    };
}

Point2D WindowManager::WindowToWorld(const Point2D& pt) const {
    const auto bounds = GetWindowBounds();

    return {
        (pt.x - bounds.width / 2.0f) * mWorldUnitsPerPixel + mWorldCenter.x,
        (pt.y - bounds.height / 2.0f) * mWorldUnitsPerPixel + mWorldCenter.y
    };
}

Rect WindowManager::WorldToWindow(const Rect& rect) const {
    return {
        WorldToWindow(rect.topLeft),
        WorldToWindow(rect.width),
        WorldToWindow(rect.height)
    };
}

Point2D WindowManager::WorldToWindow(const Point2D& pt) const {
    const auto bounds = GetWindowBounds();

    return {
        (pt.x - mWorldCenter.x) / mWorldUnitsPerPixel + bounds.width / 2.0f,
        (pt.y - mWorldCenter.y) / mWorldUnitsPerPixel + bounds.height / 2.0f
    };
}

void WindowManager::SetCamera(const Point2D& worldPt, const Point2D& screenPt) {
    const auto bounds = GetWindowBounds();
    mWorldCenter = {
        worldPt.x - (screenPt.x - bounds.width / 2.0f) * mWorldUnitsPerPixel,
        worldPt.y - (screenPt.y - bounds.height / 2.0f) * mWorldUnitsPerPixel
    };
}

Point2D WindowManager::GetWorldCenter() const { return mWorldCenter; }

float WindowManager::GetWorldScale() const { return mWorldUnitsPerPixel; }

void WindowManager::SetWorldCenter(const Point2D& worldCenter) {
    mWorldCenter = worldCenter;
}

void WindowManager::SetWorldScale(float worldUnitsPerPixel) {
    if (worldUnitsPerPixel <= 0) {
        throw std::invalid_argument("World units per pixel must be positive.");
    }
    mWorldUnitsPerPixel = worldUnitsPerPixel;
}

void WindowManager::SetWorldRect(const Rect& worldCameraRect) {
    if (worldCameraRect.width <= 0.0f || worldCameraRect.height <= 0.0f) {
        throw std::invalid_argument("Camera rectangle dimensions must be positive.");
    }
    const auto bounds = GetWindowBounds();
    SetWorldScale(std::max(worldCameraRect.width / bounds.width,
                           worldCameraRect.height / bounds.height));
    SetWorldCenter({worldCameraRect.topLeft.x + worldCameraRect.width / 2.0f,
                    worldCameraRect.topLeft.y + worldCameraRect.height / 2.0f});
}

float WindowManager::WindowToWorld(float x) const { return x * mWorldUnitsPerPixel; }

float WindowManager::WorldToWindow(float x) const { return x / mWorldUnitsPerPixel; }

}  // namespace ECSEngine
