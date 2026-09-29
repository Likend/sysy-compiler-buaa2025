#pragma once

#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <memory>

template <typename T>
class ConstArray {
   private:
    std::size_t          theSize;
    std::unique_ptr<T[]> data;

   public:
    ConstArray(std::unique_ptr<T[]> data, std::size_t size)
        : theSize(size), data(std::move(data)) {}

    ConstArray(std::size_t size)
        : ConstArray(std::make_unique<T[]>(size), size) {}

    template <typename I>
    ConstArray(I itBegin, I itEnd)
        : ConstArray(static_cast<std::size_t>(itEnd - itBegin)) {
        std::copy(itBegin, itEnd, begin());
    }

    ConstArray(std::initializer_list<T> inits)
        : ConstArray(inits.begin(), inits.end()) {}

    ConstArray(const ConstArray& other) : ConstArray(other.theSize) {
        std::memcpy(data.get(), other.data.get(), theSize * sizeof(T));
    }
    ConstArray& operator=(const ConstArray& other) {
        if (&other == this) return *this;
        theSize = other.theSize;
        data    = std::make_unique<T[]>(theSize);
        std::memcpy(data.get(), other.data.get(), theSize * sizeof(T));
        return *this;
    }

    ConstArray(ConstArray&&)            = default;
    ConstArray& operator=(ConstArray&&) = default;

    bool operator==(const ConstArray& other) const {
        if (theSize != other.theSize) return false;
        return std::memcmp(data.get(), other.data.get(),
                           theSize * sizeof(int)) == 0;
    }

    T& operator[](std::size_t i) const { return data[i]; }

    using iterator = T*;
    iterator begin() const { return &data[0]; }
    iterator end() const { return &data[size()]; }

    std::size_t size() const { return theSize; }
    bool        empty() const { return size() == 0; }
};
