#include "thread_pool.hpp"

#include <utility>

namespace logstat {

ThreadPool::ThreadPool(std::size_t workers) {
  workers_.reserve(workers);
  for (std::size_t i = 0; i < workers; ++i) {
    workers_.emplace_back([this, i] { worker_loop(i); });
  }
}

ThreadPool::~ThreadPool() {
  {
    const std::lock_guard lock(mutex_);
    stopping_ = true;
  }
  work_cv_.notify_all();
  workers_.clear();  // jthread::~jthread joint
}

void ThreadPool::submit(Task task) {
  {
    const std::lock_guard lock(mutex_);
    queue_.push(std::move(task));
    ++pending_;
  }
  work_cv_.notify_one();
}

void ThreadPool::wait_idle() {
  std::unique_lock lock(mutex_);
  idle_cv_.wait(lock, [this] { return pending_ == 0; });
}

void ThreadPool::worker_loop(std::size_t index) {
  for (;;) {
    Task task;
    {
      std::unique_lock lock(mutex_);
      work_cv_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
      if (queue_.empty()) return;  // arrêt demandé et plus rien à faire
      task = std::move(queue_.front());
      queue_.pop();
    }
    task(index);
    {
      const std::lock_guard lock(mutex_);
      if (--pending_ == 0) idle_cv_.notify_all();
    }
  }
}

}  // namespace logstat
