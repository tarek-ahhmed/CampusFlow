#pragma once
#include <algorithm>
#include <cstddef>
#include <functional>
#include <unordered_map>
#include <utility>
#include <vector>

// The heap stores IDs. Its position index makes arbitrary removal possible.
class TaskHeap {
    std::vector<int> ids_;
    std::unordered_map<int, std::size_t> position_;
    std::function<bool(int, int)> before_;

    void swapNodes(std::size_t first, std::size_t second) {
        std::swap(ids_[first], ids_[second]);
        position_.at(ids_[first]) = first;
        position_.at(ids_[second]) = second;
    }

    void siftUp(std::size_t index) {
        while (index > 0) {
            const std::size_t parent = (index - 1) / 2;
            if (!before_(ids_[index], ids_[parent])) break;
            swapNodes(index, parent);
            index = parent;
        }
    }

    void siftDown(std::size_t index) {
        while (index < ids_.size() / 2) {
            std::size_t child = 2 * index + 1;
            if (child + 1 < ids_.size() && before_(ids_[child + 1], ids_[child]))
                ++child;
            if (!before_(ids_[child], ids_[index])) break;
            swapNodes(index, child);
            index = child;
        }
    }

public:
    explicit TaskHeap(std::function<bool(int, int)> before) : before_(std::move(before)) {}

    void build(std::vector<int> ids) {
        ids_ = std::move(ids);
        position_.clear();
        position_.reserve(ids_.size());
        for (std::size_t i = 0; i < ids_.size(); ++i) position_.emplace(ids_[i], i);
        for (std::size_t i = ids_.size() / 2; i > 0; --i) siftDown(i - 1);
    }

    void insert(int id) {
        position_.emplace(id, ids_.size());
        ids_.push_back(id);
        siftUp(ids_.size() - 1);
    }

    void erase(int id) {
        const auto entry = position_.find(id);
        if (entry == position_.end()) return;
        const std::size_t index = entry->second;
        swapNodes(index, ids_.size() - 1);
        ids_.pop_back();
        position_.erase(entry);
        if (index == ids_.size()) return;
        if (index > 0 && before_(ids_[index], ids_[(index - 1) / 2]))
            siftUp(index);
        else
            siftDown(index);
    }

    std::vector<int> rankedIds() const {
        auto remaining = *this;
        std::vector<int> result;
        result.reserve(ids_.size());
        while (const int id = remaining.top()) {
            result.push_back(id);
            remaining.erase(id);
        }
        return result;
    }

    int top() const { return ids_.empty() ? 0 : ids_.front(); }
};

template <typename Before>
void mergeSort(std::vector<int>& ids, Before before) {
    std::vector<int> buffer(ids.size());
    const auto sort = [&](auto&& self, std::size_t first, std::size_t last) -> void {
        if (last - first < 2) return;
        const std::size_t middle = first + (last - first) / 2;
        self(self, first, middle);
        self(self, middle, last);
        std::size_t left = first;
        std::size_t right = middle;
        for (std::size_t i = first; i < last; ++i) {
            if (right == last || (left < middle && !before(ids[right], ids[left])))
                buffer[i] = ids[left++];
            else
                buffer[i] = ids[right++];
        }
        for (std::size_t i = first; i < last; ++i) ids[i] = buffer[i];
    };
    sort(sort, 0, ids.size());
}

