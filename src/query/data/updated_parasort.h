
//  Sort an array using in parallel using multiple threads
//  Updated to support std::vector<std::pair<Table::KeyType, std::vector<Table::ValueType>>>
//  Sorted by KeyType (std::string). C++20 compatible.

#include <cstdlib>      // rand
#include <cstring>      // memcpy
#include <vector>       // std::vector
#include <algorithm>    // std::sort
#include <thread>       // std::thread
#include <string>       // std::string
#include <utility>      // std::pair
#include <execution>    // std::execution::par

//------------------------------------------------------------------------------
// Sort an array using std::sort or parallel execution policy
// sz: length of array
// list: array pointer
template <typename T> static void _sort (size_t sz, T* list) {
    std::sort(list, list + sz);
}

// Specialization for vector<pair<KeyType, ValueType>>
template <typename KeyType, typename ValueType>
static void _sort(size_t sz, std::pair<KeyType, ValueType>* list) {
    std::sort(list, list + sz, [](const auto& lhs, const auto& rhs) {
        return lhs.first < rhs.first;
    });
}

//------------------------------------------------------------------------------
// Count the number of elements in each bucket
// sz: length of array
// list: array pointer
// np: number of processors (threads)
// range: range of buckets
// bucket: number of items in each bucket (return value)
template <typename T> static void _count (size_t sz, const T* list,
    unsigned np, const T* range, size_t* bucket) {
    std::fill(bucket, bucket + np, 0);
    for (size_t i = 0; i < sz; i++) {
        unsigned n = 0;
        for (; n < np - 1 && !((list[i]).first < (range[n + 1]).first); n++);
        bucket[n]++;
    }
}

//------------------------------------------------------------------------------
// Parallel Sort function
// size: size of array
// list: array pointer
// np: number of threads
// sf: sampling factor
template <typename T>
void parasort(size_t size, T* list, unsigned np, unsigned sf) {
    if (size <= 1 || np < 2) {
        _sort(size, list);
        return;
    }

    // Sampling
    std::vector<T> samples(np * sf);
    for (unsigned i = 0; i < np * sf; i++) {
        samples[i] = list[(size_t)rand() % size];
    }
    _sort(samples.size(), samples);

    // Choosing ranges
    std::vector<T> range(np);
    for (unsigned i = 1; i < np; i++) {
        range[i - 1] = samples[(i * sf)];
    }
    range[np - 1] = list[size - 1];

    // Counting elements in each bucket
    std::vector<size_t> bucket(np);
    _count(size, list, np, &range, &bucket);

    // Prepare bucket ranges
    std::vector<size_t> offset(np);
    offset[0] = 0;
    for (unsigned i = 1; i < np; i++) {
        offset[i] = offset[i - 1] + bucket[i - 1];
    }

    // Distribute elements into buckets
    std::vector<T> buffer(size);
    for (size_t i = 0; i < size; i++) {
        unsigned n = 0;
        for (; n < np - 1 && !((list[i]).first < (range[n + 1]).first); n++);
        buffer[offset[n]++] = list[i];
    }

    // Sort each bucket in parallel
    std::vector<std::thread> threads;
    offset[0] = 0;
    for (unsigned i = 1; i < np; i++) {
        offset[i] = offset[i - 1] + bucket[i - 1];
    }
    for (unsigned i = 0; i < np; i++) {
        threads.emplace_back([&, i]() {
            _sort(bucket[i], &buffer[offset[i]]);
        });
    }
    for (auto& t : threads) {
        t.join();
    }

    // Merge back to original list
    std::copy(buffer.begin(), buffer.end(), list);
}
