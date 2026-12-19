#ifndef ARRAY_H
#define ARRAY_H

#include <cassert>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <type_traits>
#include <utility>

template<typename T>
class Array final {
    static_assert(alignof(T) <= alignof(std::max_align_t),
                  "malloc cannot guarantee extended alignment");

    int capacity_ = 0;
    int size_ = 0;
    T* data_ = nullptr;

    static T* allocate(int count) {
        if (count < 0 || static_cast<std::size_t>(count) >
                             SIZE_MAX / sizeof(T))
            throw std::bad_array_new_length();
        if (count == 0)
            return nullptr;
        void* block = std::malloc(count * sizeof(T));
        if (!block)
            throw std::bad_alloc();
        return static_cast<T*>(block);
    }

    static void destroy(T* first, int count) noexcept {
        for (int i = count - 1; i >= 0; --i)
            first[i].~T();
    }

    void swap(Array& other) noexcept {
        std::swap(capacity_, other.capacity_);
        std::swap(size_, other.size_);
        std::swap(data_, other.data_);
    }

    static void moveOrCopy(T* destination, T& source) {
        if constexpr (std::is_move_constructible_v<T>)
            ::new (destination) T(std::move(source));
        else
            ::new (destination) T(source);
    }

    void grow() {
        if (capacity_ > INT_MAX / 2)
            throw std::bad_array_new_length();
        Array larger(capacity_ == 0 ? 1 : capacity_ * 2);
        for (; larger.size_ < size_; ++larger.size_)
            moveOrCopy(larger.data_ + larger.size_, data_[larger.size_]);
        swap(larger);
    }

public:
    Array() : Array(8) {}
    explicit Array(int capacity) : capacity_(capacity), data_(allocate(capacity)) {}

    ~Array() {
        destroy(data_, size_);
        std::free(data_);
    }

    Array(const Array& other) : Array(other.capacity_) {
        for (; size_ < other.size_; ++size_)
            ::new (data_ + size_) T(other[size_]);
    }

    Array(Array&& other) noexcept {
        swap(other);
    }

    Array& operator=(const Array& other) {
        if (this != &other) {
            Array copy(other);
            swap(copy);
        }
        return *this;
    }

    Array& operator=(Array&& other) noexcept {
        Array moved(std::move(other));
        swap(moved);
        return *this;
    }

    int size() const { return size_; }

    T& operator[](int index) {
        assert(index >= 0 && index < size_);
        return data_[index];
    }

    const T& operator[](int index) const {
        assert(index >= 0 && index < size_);
        return data_[index];
    }

    int insert(const T& value) { return insert(size_, value); }

    int insert(int index, const T& value) {
        assert(index >= 0 && index <= size_);
        if (index == size_ && size_ < capacity_) {
            ::new (data_ + size_) T(value);
        } else {
            T saved(value);
            if (size_ == capacity_)
                grow();

            int hole = size_;
            try {
                for (; hole > index; --hole) {
                    moveOrCopy(data_ + hole, data_[hole - 1]);
                    data_[hole - 1].~T();
                }
                moveOrCopy(data_ + index, saved);
            } catch (...) {
                destroy(data_ + hole + 1, size_ - hole);
                size_ = hole;
                throw;
            }
        }
        ++size_;
        return index;
    }

    void remove(int index) {
        assert(index >= 0 && index < size_);
        data_[index].~T();
        int hole = index;
        try {
            for (; hole < size_ - 1; ++hole) {
                moveOrCopy(data_ + hole, data_[hole + 1]);
                data_[hole + 1].~T();
            }
        } catch (...) {
            destroy(data_ + hole + 1, size_ - hole - 1);
            size_ = hole;
            throw;
        }
        --size_;
    }

    template<bool IsConst>
    class BasicIterator {
        using Owner = std::conditional_t<IsConst, const Array, Array>;
        using Reference = std::conditional_t<IsConst, const T&, T&>;

        Owner* owner_;
        int index_;
        int step_;

    public:
        BasicIterator(Owner* owner, int index, int step)
            : owner_(owner), index_(index), step_(step) {}

        bool hasNext() const {
            return index_ >= 0 && index_ < owner_->size_;
        }

        const T& get() const {
            assert(hasNext());
            return owner_->data_[index_];
        }

        template<bool C = IsConst, std::enable_if_t<!C && !IsConst, int> = 0>
        void set(const T& value) {
            assert(hasNext());
            (*owner_)[index_] = value;
        }

        void next() {
            assert(hasNext());
            index_ += step_;
        }

        Reference operator*() const {
            assert(hasNext());
            return (*owner_)[index_];
        }

        BasicIterator& operator++() {
            next();
            return *this;
        }

        BasicIterator operator++(int) {
            auto old = *this;
            next();
            return old;
        }
    };

    using Iterator = BasicIterator<false>;
    using ConstIterator = BasicIterator<true>;

    Iterator iterator() { return {this, 0, 1}; }
    ConstIterator iterator() const { return {this, 0, 1}; }

    Iterator reverseIterator() {
        return {this, size_ - 1, -1};
    }

    ConstIterator reverseIterator() const {
        return {this, size_ - 1, -1};
    }

    T* begin() { return data_; }
    T* end() { return data_ + size_; }
    const T* begin() const { return data_; }
    const T* end() const { return data_ + size_; }
    const T* cbegin() const { return begin(); }
    const T* cend() const { return end(); }
};

#endif
