#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest.h>
#include <sanitizer.h>

#include <algorithm>
#include <vector>

using san::LockOrderGraph;
using san::MutexId;

namespace
{

  // Проверяет, что замкнутый список цикла корректен: первый и последний элементы
  // совпадают и в цикле присутствуют все ожидаемые вершины.
  bool CycleContains(const std::vector<MutexId> &cycle,
                     const std::vector<MutexId> &expected)
  {
    if (cycle.size() < 2)
    {
      return false;
    }
    if (cycle.front() != cycle.back())
    {
      return false;
    }
    for (MutexId v : expected)
    {
      if (std::find(cycle.begin(), cycle.end(), v) == cycle.end())
      {
        return false;
      }
    }
    return true;
  }

}

TEST_CASE("empty_graph_has_no_cycle")
{
  LockOrderGraph g;
  std::vector<MutexId> cycle;
  CHECK_FALSE(g.HasCycle(cycle));
  CHECK(g.VertexCount() == 0);
  CHECK(g.EdgeCount() == 0);
}

TEST_CASE("single_edge_no_cycle")
{
  LockOrderGraph g;
  std::vector<MutexId> cycle;
  CHECK_FALSE(g.AddEdge(1, 2, cycle));
  CHECK(g.HasEdge(1, 2));
  CHECK_FALSE(g.HasEdge(2, 1));
  CHECK(g.VertexCount() == 2);
  CHECK(g.EdgeCount() == 1);
  CHECK_FALSE(g.HasCycle(cycle));
}

TEST_CASE("consistent_order_chain_has_no_cycle")
{
  // A->B, B->C, A->C - один и тот же порядок, цикла нет
  LockOrderGraph g;
  std::vector<MutexId> cycle;
  CHECK_FALSE(g.AddEdge(1, 2, cycle));
  CHECK_FALSE(g.AddEdge(2, 3, cycle));
  CHECK_FALSE(g.AddEdge(1, 3, cycle));
  CHECK_FALSE(g.HasCycle(cycle));
  CHECK(g.VertexCount() == 3);
  CHECK(g.EdgeCount() == 3);
}

TEST_CASE("two_mutex_inversion_is_a_cycle")
{
  // A->B, B->A
  LockOrderGraph g;
  std::vector<MutexId> cycle;
  CHECK_FALSE(g.AddEdge(100, 200, cycle));
  CHECK(g.AddEdge(200, 100, cycle));
  CHECK(CycleContains(cycle, {100, 200}));
  CHECK(cycle.front() == 200);
}

TEST_CASE("three_mutex_cycle")
{
  // A->B, B->C, C->A
  LockOrderGraph g;
  std::vector<MutexId> cycle;
  CHECK_FALSE(g.AddEdge(1, 2, cycle));
  CHECK_FALSE(g.AddEdge(2, 3, cycle));
  CHECK(g.AddEdge(3, 1, cycle));
  CHECK(CycleContains(cycle, {1, 2, 3}));
  CHECK(cycle.front() == 3);
}

TEST_CASE("self_loop_is_not_a_cycle")
{
  // Повторный захват одного и того же мьютекса (рекурсивный)
  LockOrderGraph g;
  std::vector<MutexId> cycle;
  CHECK_FALSE(g.AddEdge(42, 42, cycle));
  CHECK_FALSE(g.HasCycle(cycle));
  CHECK(g.EdgeCount() == 0);
}

TEST_CASE("duplicate_edge_is_not_added_twice")
{
  LockOrderGraph g;
  std::vector<MutexId> cycle;
  CHECK_FALSE(g.AddEdge(1, 2, cycle));
  CHECK_FALSE(g.AddEdge(1, 2, cycle));
  CHECK(g.EdgeCount() == 1);
}

TEST_CASE("duplicate_closing_edge_reported_only_once")
{
  LockOrderGraph g;
  std::vector<MutexId> cycle;
  CHECK_FALSE(g.AddEdge(1, 2, cycle));
  CHECK(g.AddEdge(2, 1, cycle));
  CHECK_FALSE(g.AddEdge(2, 1, cycle));
  CHECK(g.EdgeCount() == 2);
}

TEST_CASE("has_cycle_finds_cycle_in_prebuilt_graph")
{
  LockOrderGraph g;
  std::vector<MutexId> ignore;
  g.AddEdge(10, 20, ignore);
  g.AddEdge(20, 30, ignore);
  g.AddEdge(30, 40, ignore);
  g.AddEdge(40, 20, ignore);

  std::vector<MutexId> cycle;
  REQUIRE(g.HasCycle(cycle));
  CHECK(cycle.front() == cycle.back());
  CHECK(CycleContains(cycle, {20, 30, 40}));
}

TEST_CASE("clear_resets_graph")
{
  LockOrderGraph g;
  std::vector<MutexId> cycle;
  g.AddEdge(1, 2, cycle);
  g.AddEdge(2, 1, cycle);
  g.Clear();
  CHECK(g.VertexCount() == 0);
  CHECK(g.EdgeCount() == 0);
  CHECK_FALSE(g.HasCycle(cycle));
  CHECK_FALSE(g.HasEdge(1, 2));
}

TEST_CASE("disjoint_components_one_acyclic_one_cyclic")
{
  LockOrderGraph g;
  std::vector<MutexId> cycle;
  g.AddEdge(1, 2, cycle);
  g.AddEdge(2, 3, cycle);
  g.AddEdge(7, 8, cycle);
  CHECK(g.AddEdge(8, 7, cycle));
  CHECK(CycleContains(cycle, {7, 8}));
  std::vector<MutexId> any_cycle;
  CHECK(g.HasCycle(any_cycle));
}
