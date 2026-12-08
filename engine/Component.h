#pragma once
#include <cstddef>
#include <vector>

#include <cstddef>
#include <vector>

namespace ECSEngine {

// Stores all components of one type. Removed slots are retained in mFreeList
// so a later component can reuse their storage without growing the vectors.
template <typename T>
class ComponentStorage {
public:
    std::vector<T> mStorage;
    std::vector<bool> mValid;       // Quickly track if a component is valid
    std::vector<size_t> mFreeList;  // Avoid scanning for free slots
};

}  // namespace ECSEngine
