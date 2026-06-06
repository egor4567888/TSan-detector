#include <pthread.h>

#include <cstdio>

static pthread_mutex_t a = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t b = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t c = PTHREAD_MUTEX_INITIALIZER;

static void lock_pair(pthread_mutex_t *first, pthread_mutex_t *second)
{
  pthread_mutex_lock(first);
  pthread_mutex_lock(second);
  pthread_mutex_unlock(second);
  pthread_mutex_unlock(first);
}

static void *ab(void *)
{
  lock_pair(&a, &b);
  return nullptr;
}
static void *bc(void *)
{
  lock_pair(&b, &c);
  return nullptr;
}
static void *ca(void *)
{
  lock_pair(&c, &a);
  return nullptr;
}

int main()
{
  std::printf("03_three_mutex_deadlock: A@%p B@%p C@%p\n",
              static_cast<void *>(&a), static_cast<void *>(&b),
              static_cast<void *>(&c));

  pthread_t t;
  pthread_create(&t, nullptr, ab, nullptr);
  pthread_join(t, nullptr);
  pthread_create(&t, nullptr, bc, nullptr);
  pthread_join(t, nullptr);
  pthread_create(&t, nullptr, ca, nullptr);
  pthread_join(t, nullptr);

  std::printf("03_three_mutex_deadlock: завершено\n");
  return 0;
}
