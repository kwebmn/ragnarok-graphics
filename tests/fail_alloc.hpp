#pragma once

namespace t {

// While one lives, allocations fail: after `allowed` more of them, every one throws std::bad_alloc - a test sees what
// a structure is left with when memory runs out half-way (0.5.2 review 2). The test program's operator new - every
// form of it - is malloc, failing on request, and its operator delete is free (fail_alloc.cpp).
class FailAllocations {
public:
    explicit FailAllocations(int allowed);
    ~FailAllocations();
    FailAllocations(const FailAllocations&) = delete;
    FailAllocations& operator=(const FailAllocations&) = delete;
};

// 3.0.29-beta.43: while one lives, a request of more than `most` bytes at once throws std::bad_alloc - what a damaged
// file's sizes ask for (4 GB from a file of 100 bytes) must be refused before it is asked of the memory
class LimitAllocations {
public:
    explicit LimitAllocations(unsigned long long most);
    ~LimitAllocations();
    LimitAllocations(const LimitAllocations&) = delete;
    LimitAllocations& operator=(const LimitAllocations&) = delete;
};

}  // namespace t
