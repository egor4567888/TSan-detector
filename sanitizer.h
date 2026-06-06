#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace san
{

  // Идентификатор мьютекса
  using MutexId = std::uintptr_t;

  // lock-order graph

  class LockOrderGraph
  {
  public:
    bool AddEdge(MutexId from, MutexId to, std::vector<MutexId> &cycle);

    bool HasCycle(std::vector<MutexId> &cycle) const;

    bool HasEdge(MutexId from, MutexId to) const;

    std::size_t VertexCount() const;
    std::size_t EdgeCount() const;

    void Clear();

  private:
    bool PathDfs(MutexId cur, MutexId target,
                 std::unordered_set<MutexId> &visited,
                 std::vector<MutexId> &path) const;

    bool CycleDfs(MutexId u, std::unordered_map<MutexId, int> &color,
                  std::vector<MutexId> &stack,
                  std::vector<MutexId> &cycle) const;

    std::unordered_map<MutexId, std::vector<MutexId>> adj_;
    std::unordered_set<MutexId> vertices_;
    std::size_t edge_count_ = 0;
  };

}
