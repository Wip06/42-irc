#pragma once

#include <cstddef>

template <typename T> class Rc {
  private:
    T* ptr;
    size_t* ref_count;

  public:
    Rc(T* p) : ptr(p), ref_count(new size_t(1)) {}

    Rc(const Rc<T>& other) : ptr(other.ptr), ref_count(other.ref_count) { ++(*ref_count); }

    Rc<T>& operator=(const Rc<T>& other) {
        if (this != &other) {
            ptr = other.ptr;
            ref_count = other.ref_count;
            ++(*ref_count);
        }
        return *this;
    }

    ~Rc() {
        --(*ref_count);
        if (*ref_count == 0) {
            delete ptr;
            delete ref_count;
        }
    }

    T& operator*() const { return *ptr; }

    T* operator->() const { return ptr; }
};
