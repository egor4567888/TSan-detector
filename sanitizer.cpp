
#include "sanitizer.h"

#include <dlfcn.h>
#include <execinfo.h>
#include <pthread.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <mutex>
#include <vector>

namespace san
{

  bool LockOrderGraph::HasEdge(MutexId from, MutexId to) const
  {
    auto it = adj_.find(from);
    if (it == adj_.end())
    {
      return false;
    }
    for (MutexId next : it->second)
    {
      if (next == to)
      {
        return true;
      }
    }
    return false;
  }

  bool LockOrderGraph::PathDfs(MutexId cur, MutexId target,
                               std::unordered_set<MutexId> &visited,
                               std::vector<MutexId> &path) const
  {
    path.push_back(cur);
    if (cur == target)
    {
      return true;
    }
    visited.insert(cur);
    auto it = adj_.find(cur);
    if (it != adj_.end())
    {
      for (MutexId next : it->second)
      {
        if (visited.find(next) == visited.end())
        {
          if (PathDfs(next, target, visited, path))
          {
            return true;
          }
        }
      }
    }
    path.pop_back();
    return false;
  }

  bool LockOrderGraph::AddEdge(MutexId from, MutexId to,
                               std::vector<MutexId> &cycle)
  {
    if (from == to)
    {
      return false;
    }

    vertices_.insert(from);
    vertices_.insert(to);

    if (HasEdge(from, to))
    {
      return false;
    }

    std::unordered_set<MutexId> visited;
    std::vector<MutexId> path;
    bool closes_cycle = PathDfs(to, from, visited, path);

    adj_[from].push_back(to);
    ++edge_count_;

    if (closes_cycle)
    {
      cycle.clear();
      cycle.push_back(from);
      for (MutexId v : path)
      {
        cycle.push_back(v);
      }
      return true;
    }
    return false;
  }

  bool LockOrderGraph::CycleDfs(MutexId u,
                                std::unordered_map<MutexId, int> &color,
                                std::vector<MutexId> &stack,
                                std::vector<MutexId> &cycle) const
  {
    enum
    {
      kGray = 1,
      kBlack = 2
    };
    color[u] = kGray;
    stack.push_back(u);

    auto it = adj_.find(u);
    if (it != adj_.end())
    {
      for (MutexId next : it->second)
      {
        int c = color[next];
        if (c == kGray)
        {
          cycle.clear();
          auto start = std::find(stack.begin(), stack.end(), next);
          for (auto sit = start; sit != stack.end(); ++sit)
          {
            cycle.push_back(*sit);
          }
          cycle.push_back(next);
          return true;
        }
        if (c == 0 && CycleDfs(next, color, stack, cycle))
        {
          return true;
        }
      }
    }

    color[u] = kBlack;
    stack.pop_back();
    return false;
  }

  bool LockOrderGraph::HasCycle(std::vector<MutexId> &cycle) const
  {
    std::unordered_map<MutexId, int> color;
    std::vector<MutexId> stack;
    for (MutexId v : vertices_)
    {
      if (color[v] == 0)
      {
        if (CycleDfs(v, color, stack, cycle))
        {
          return true;
        }
      }
    }
    return false;
  }

  std::size_t LockOrderGraph::VertexCount() const { return vertices_.size(); }

  std::size_t LockOrderGraph::EdgeCount() const { return edge_count_; }

  void LockOrderGraph::Clear()
  {
    adj_.clear();
    vertices_.clear();
    edge_count_ = 0;
  }

}

namespace
{

  using MutexFn = int (*)(pthread_mutex_t *);

  template <typename Fn>
  Fn LoadNext(const char *name)
  {
    void *sym = dlsym(RTLD_NEXT, name);
    Fn fn = nullptr;
    std::memcpy(&fn, &sym, sizeof(fn));
    return fn;
  }

  MutexFn RealLock()
  {
    static MutexFn fn = LoadNext<MutexFn>("pthread_mutex_lock");
    return fn;
  }

  MutexFn RealTryLock()
  {
    static MutexFn fn = LoadNext<MutexFn>("pthread_mutex_trylock");
    return fn;
  }

  MutexFn RealUnlock()
  {
    static MutexFn fn = LoadNext<MutexFn>("pthread_mutex_unlock");
    return fn;
  }

  san::LockOrderGraph &Graph()
  {
    static san::LockOrderGraph graph;
    return graph;
  }

  std::mutex &GraphMutex()
  {
    static std::mutex m;
    return m;
  }

  constexpr int kMaxFrames = 64;
  using Backtrace = std::vector<void *>;

  std::map<std::pair<san::MutexId, san::MutexId>, Backtrace> &EdgeStacks()
  {
    static std::map<std::pair<san::MutexId, san::MutexId>, Backtrace> stacks;
    return stacks;
  }

  thread_local std::vector<san::MutexId> t_held;

  thread_local int t_in_hook = 0;

  struct HookGuard
  {
    HookGuard() { ++t_in_hook; }
    ~HookGuard() { --t_in_hook; }
    HookGuard(const HookGuard &) = delete;
    HookGuard &operator=(const HookGuard &) = delete;
  };

  unsigned long ThreadId()
  {
    return static_cast<unsigned long>(pthread_self());
  }

  Backtrace CaptureBacktrace()
  {
    void *frames[kMaxFrames];
    int n = backtrace(frames, kMaxFrames);
    return Backtrace(frames, frames + n);
  }

  void PrintBacktrace(const Backtrace &bt)
  {
    if (bt.empty())
    {
      std::fprintf(stderr, "      <стек недоступен>\n");
      return;
    }
    char **symbols = backtrace_symbols(bt.data(), static_cast<int>(bt.size()));
    if (symbols == nullptr)
    {
      for (std::size_t i = 0; i < bt.size(); ++i)
      {
        std::fprintf(stderr, "      #%zu %p\n", i, bt[i]);
      }
      return;
    }
    for (std::size_t i = 0; i < bt.size(); ++i)
    {
      std::fprintf(stderr, "      #%zu %s\n", i, symbols[i]);
    }
    std::free(symbols);
  }

  void ReportDeadlock(const std::vector<san::MutexId> &cycle)
  {
    std::fprintf(
        stderr,
        "\n==================== SANITIZER: ПОТЕНЦИАЛЬНЫЙ DEADLOCK "
        "====================\n");
    std::fprintf(stderr,
                 "Обнаружена инверсия порядка блокировок (цикл в графе захвата "
                 "мьютексов).\n");
    std::fprintf(stderr, "Поток-инициатор: 0x%lx\n", ThreadId());

    std::size_t distinct = cycle.size() > 0 ? cycle.size() - 1 : 0;
    std::fprintf(stderr, "Цикл из %zu мьютексов:\n  ", distinct);
    for (std::size_t i = 0; i < cycle.size(); ++i)
    {
      std::fprintf(stderr, "mutex@0x%lx",
                   static_cast<unsigned long>(cycle[i]));
      if (i + 1 < cycle.size())
      {
        std::fprintf(stderr, " -> ");
      }
    }
    std::fprintf(stderr, "\n");

    for (std::size_t i = 0; i + 1 < cycle.size(); ++i)
    {
      san::MutexId from = cycle[i];
      san::MutexId to = cycle[i + 1];
      std::fprintf(stderr,
                   "\n  Порядок mutex@0x%lx -> mutex@0x%lx установлен здесь:\n",
                   static_cast<unsigned long>(from),
                   static_cast<unsigned long>(to));
      auto it = EdgeStacks().find({from, to});
      if (it != EdgeStacks().end())
      {
        PrintBacktrace(it->second);
      }
      else
      {
        std::fprintf(stderr, "      <стек недоступен>\n");
      }
    }
    std::fprintf(stderr,
                 "============================================================="
                 "=======\n\n");
  }

  void OnAcquire(san::MutexId id)
  {
    std::lock_guard<std::mutex> lock(GraphMutex());
    for (san::MutexId held : t_held)
    {
      if (held == id)
      {
        continue;
      }
      if (Graph().HasEdge(held, id))
      {
        continue;
      }
      EdgeStacks()[std::make_pair(held, id)] = CaptureBacktrace();
      std::vector<san::MutexId> cycle;
      if (Graph().AddEdge(held, id, cycle))
      {
        ReportDeadlock(cycle);
      }
    }
    t_held.push_back(id);
  }

  void OnRelease(san::MutexId id)
  {
    for (auto it = t_held.rbegin(); it != t_held.rend(); ++it)
    {
      if (*it == id)
      {
        t_held.erase(std::next(it).base());
        return;
      }
    }
  }

}

extern "C"
{

  int pthread_mutex_lock(pthread_mutex_t *mutex)
  {
    MutexFn real = RealLock();
    if (real == nullptr)
    {
      return 0;
    }
    if (t_in_hook == 0)
    {
      HookGuard guard;
      OnAcquire(reinterpret_cast<san::MutexId>(mutex));
    }
    return real(mutex);
  }

  int pthread_mutex_trylock(pthread_mutex_t *mutex)
  {
    MutexFn real = RealTryLock();
    if (real == nullptr)
    {
      return 0;
    }
    int result = real(mutex);
    if (result == 0 && t_in_hook == 0)
    {
      HookGuard guard;
      OnAcquire(reinterpret_cast<san::MutexId>(mutex));
    }
    return result;
  }

  int pthread_mutex_unlock(pthread_mutex_t *mutex)
  {
    MutexFn real = RealUnlock();
    if (real == nullptr)
    {
      return 0;
    }
    if (t_in_hook == 0)
    {
      HookGuard guard;
      OnRelease(reinterpret_cast<san::MutexId>(mutex));
    }
    return real(mutex);
  }
}
