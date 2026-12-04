#pragma once

#include <cstddef>
#include <new>
#include <vector>
#include <atomic>

template <typename T, std::size_t Capacity>
class SpscRingQueue {
  static_assert((Capacity & (Capacity - 1)) == 0,
                "Capacity must be a power of 2");
  static_assert(Capacity >= 2, "Capacity must be at least 2");

#ifdef __cpp_lib_hardware_interference_size
  static constexpr std::size_t kCacheLineSize{
      std::hardware_destructive_interference_size};
#else
  static constexpr std::size_t kCacheLineSize{64};
#endif
public:
  SpscRingQueue() : buffer_(Capacity) {}

  bool try_push(const T& item) noexcept(std::is_nothrow_copy_assignable_v<T>) {
    const std::size_t head{head_.load(std::memory_order_relaxed)};
    const std::size_t next_head{(head + 1) & kMask};
    if (next_head == tail_.load(std::memory_order_acquire)) {
      return false; // Full
    }
    buffer_[head] = item;
    head_.store(next_head, std::memory_order_release);
    return true;
  }

  bool try_push(T&& item) noexcept(std::is_nothrow_move_assignable_v<T>) {
    const std::size_t head{head_.load(std::memory_order_relaxed)};
    const std::size_t next_head{(head + 1) & kMask};
    if (next_head == tail_.load(std::memory_order_acquire)) {
      return false; // Full
    }
    buffer_[head] = std::move(item);
    head_.store(next_head, std::memory_order_release);
    return true;
  }

  bool try_pop(T& out) noexcept(std::is_nothrow_move_assignable_v<T>) {
    const std::size_t tail{tail_.load(std::memory_order_relaxed)};
    if (tail == head_.load(std::memory_order_acquire)) {
      return false; // Empty
    }
    out = std::move(buffer_[tail]);
    tail_.store((tail + 1) & kMask, std::memory_order_release);
    return true;
  }

private:
  static constexpr std::size_t kMask{Capacity - 1};
  std::vector<T> buffer_;

  alignas(kCacheLineSize) std::atomic<std::size_t> head_{0};
  alignas(kCacheLineSize) std::atomic<std::size_t> tail_{0};
};
