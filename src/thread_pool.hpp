#pragma once
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace logstat {

// Pool de threads avec file de tâches (modèle D-02 option 3).
// Une tâche reçoit l'indice du worker qui l'exécute : un worker exécute une tâche à la fois,
// donc un état « par worker » (indexé par cet indice) n'est jamais accédé en parallèle.
class ThreadPool {
 public:
  using Task = std::function<void(std::size_t worker)>;

  explicit ThreadPool(std::size_t workers);
  ThreadPool(const ThreadPool&) = delete;
  ThreadPool& operator=(const ThreadPool&) = delete;
  ~ThreadPool();  // termine les tâches déjà en file puis joint les threads

  void submit(Task task);
  // Bloque jusqu'à ce que toutes les tâches soumises soient terminées.
  void wait_idle();

 private:
  void worker_loop(std::size_t index);

  // mutex_ protège : queue_, pending_ et stopping_ (et uniquement cela).
  std::mutex mutex_;
  std::condition_variable work_cv_;  // signale : tâche disponible ou arrêt
  std::condition_variable idle_cv_;  // signale : pending_ == 0
  std::queue<Task> queue_;
  std::size_t pending_ = 0;  // tâches en file + en cours
  bool stopping_ = false;
  std::vector<std::jthread> workers_;  // déclaré en dernier : détruit (joint) en premier
};

}  // namespace logstat
