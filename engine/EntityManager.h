#pragma once

#include <array>
#include <cassert>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "Component.h"
#include "Entity.h"

namespace ECSEngine {

template <typename... Components>
class EntityManager {
public:
    static constexpr size_t kNullComponent = std::numeric_limits<size_t>::max();

    // Entity IDs remain stable for the lifetime of this manager. Removed IDs
    // are not reused, which keeps references between components predictable.
    [[nodiscard]] EntityID CreateEntity(const std::string& name) {
        const EntityID id = mEntities.size();

        mEntities.push_back(Entity(id, name));
        mEntityValid.push_back(true);

        ComponentIndexArray indices;
        indices.fill(kNullComponent);
        mComponentIndices.push_back(indices);

        return id;
    }

    void RemoveEntity(EntityID entity) {
        if (!IsValid(entity)) {
            return;
        }

        (RemoveComponent<Components>(entity), ...);
        mEntityValid[entity] = false;
    }

    template <typename T>
    void AddComponent(EntityID entity, T component) {
        if (!IsValid(entity)) {
            std::cerr << "Error: Invalid entity ID " << entity << std::endl;
            return;
        }

        const size_t componentIndex = GetComponentIndex<T>();
        if (componentIndex == kNullComponent) {
            std::cerr << "Error: Component type not found for entity " << entity << std::endl;
            return;
        }

        if (HasComponent<T>(entity)) {
            GetComponent<T>(entity) = std::move(component);
            return;
        }

        auto& storage = GetComponentStorage<T>();
        size_t storageIndex;

        if (storage.mFreeList.empty()) {
            storage.mStorage.push_back(std::move(component));
            storage.mValid.push_back(true);
            storageIndex = storage.mStorage.size() - 1;
        } else {
            storageIndex = storage.mFreeList.back();
            storage.mFreeList.pop_back();
            storage.mStorage[storageIndex] = std::move(component);
            storage.mValid[storageIndex] = true;
        }

        mComponentIndices[entity][componentIndex] = storageIndex;
    }

    template <typename T>
    void RemoveComponent(EntityID entity) {
        if (!IsValid(entity) || !HasComponent<T>(entity)) {
            return;
        }

        constexpr size_t componentIndex = GetComponentIndex<T>();
        static_assert(componentIndex != kNullComponent,
                      "Component type is not registered with this EntityManager");

        const size_t storageIndex = mComponentIndices[entity][componentIndex];
        mComponentIndices[entity][componentIndex] = kNullComponent;

        auto& storage = GetComponentStorage<T>();
        storage.mValid[storageIndex] = false;
        storage.mFreeList.push_back(storageIndex);
    }

    template <typename T>
    bool HasComponent(EntityID entity) const {
        if (!IsValid(entity)) {
            return false;
        }

        constexpr size_t componentIndex = GetComponentIndex<T>();
        static_assert(componentIndex != kNullComponent,
                      "Component type is not registered with this EntityManager");
        return mComponentIndices[entity][componentIndex] != kNullComponent;
    }

    template <typename T>
    T& GetComponent(EntityID entity) {
        if (!IsValid(entity)) {
            throw std::out_of_range("Invalid entity ID");
        }
        if (!HasComponent<T>(entity)) {
            throw std::runtime_error("Entity does not have the requested component");
        }

        constexpr size_t componentIndex = GetComponentIndex<T>();
        const size_t storageIndex = mComponentIndices[entity][componentIndex];
        return GetComponentStorage<T>().mStorage[storageIndex];
    }

    // AI-assisted: check which component types this manager can store.
    template <typename T>
    static constexpr bool SupportsComponent() {
        return GetComponentIndex<T>() != kNullComponent;
    }

    // AI-assisted: a missing component returns nullptr, including unregistered types.
    // A returned pointer can be invalidated by changes to that type's storage.
    template <typename T>
    T* FindComponent(EntityID entity) {
        constexpr size_t componentIndex = GetComponentIndex<T>();
        if constexpr (componentIndex == kNullComponent) {
            return nullptr;
        } else {
            if (!IsValid(entity)) {
                return nullptr;
            }

            const size_t storageIndex = mComponentIndices[entity][componentIndex];
            if (storageIndex == kNullComponent) {
                return nullptr;
            }
            return &GetComponentStorage<T>().mStorage[storageIndex];
        }
    }

    template <typename T>
    ComponentStorage<T>& GetComponentStorage() {
        return std::get<ComponentStorage<T>>(mComponentStorages);
    }

    bool IsValid(EntityID entity) const {
        return entity < mEntities.size() && mEntityValid[entity];
    }

    using EntityContainer = std::vector<Entity>;
    using const_iterator = EntityContainer::const_iterator;

    const_iterator cbegin() const { return mEntities.cbegin(); }
    const_iterator cend() const { return mEntities.cend(); }
    const_iterator begin() const { return mEntities.cbegin(); }
    const_iterator end() const { return mEntities.cend(); }

private:
    template <typename T>
    static constexpr size_t GetComponentIndex() {
        constexpr std::array<bool, sizeof...(Components)> matches{
            std::is_same_v<T, Components>...};
        for (size_t index = 0; index < matches.size(); ++index) {
            if (matches[index]) {
                return index;
            }
        }
        return kNullComponent;
    }

    using ComponentIndexArray = std::array<size_t, sizeof...(Components)>;

    EntityContainer mEntities;
    std::vector<bool> mEntityValid;
    std::tuple<ComponentStorage<Components>...> mComponentStorages;
    std::vector<ComponentIndexArray> mComponentIndices;
};

}  // namespace ECSEngine
