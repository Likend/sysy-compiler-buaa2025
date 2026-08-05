#pragma once

#include <cstddef>
#include <iterator>
#include <type_traits>
#include <utility>

template <typename IteratorT>
class iterator_range {
    IteratorT begin_it, end_it;

   public:
    using iterator   = IteratorT;
    using value_type = typename std::iterator_traits<iterator>::value_type;

    iterator_range(IteratorT begin_it, IteratorT end_it)
        : begin_it(std::move(begin_it)), end_it(std::move(end_it)) {}

    template <typename RangeT>
    iterator_range(RangeT& range)
        : iterator_range(range.begin(), range.end()) {}

    IteratorT begin() const { return begin_it; }
    IteratorT end() const { return end_it; }
    bool      empty() const { return begin_it == end_it; }

    template <
        typename I            = IteratorT,
        std::enable_if_t<std::is_base_of_v<std::random_access_iterator_tag,
                                           typename std::iterator_traits<
                                               I>::iterator_category>,
                         int> = 0>
    std::size_t size() const {
        return static_cast<std::size_t>(end_it - begin_it);
    }

    template <
        typename I            = IteratorT,
        std::enable_if_t<std::is_base_of_v<std::random_access_iterator_tag,
                                           typename std::iterator_traits<
                                               I>::iterator_category>,
                         int> = 0>
    decltype(auto) operator[](std::size_t index) const {
        return *(begin_it + static_cast<std::ptrdiff_t>(index));
    }
};
