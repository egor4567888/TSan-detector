#include <pthread.h>

#include <cstdio>

static pthread_mutex_t a = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t b = PTHREAD_MUTEX_INITIALIZER;

static void *order_ab(void *)
{
  pthread_mutex_lock(&a);
  pthread_mutex_lock(&b);
  pthread_mutex_unlock(&b);
  pthread_mutex_unlock(&a);
  return nullptr;
}

static void *order_ba(void *)
{
  pthread_mutex_lock(&b);
  pthread_mutex_lock(&a);
  pthread_mutex_unlock(&a);
  pthread_mutex_unlock(&b);
  return nullptr;
}

int main()
{
  std::printf("02_two_mutex_deadlock: A@%p B@%p\n",
              static_cast<void *>(&a), static_cast<void *>(&b));

  pthread_t t1;
  pthread_create(&t1, nullptr, order_ab, nullptr);
  pthread_join(t1, nullptr);

  pthread_t t2;
  pthread_create(&t2, nullptr, order_ba, nullptr);
  pthread_join(t2, nullptr);

  std::printf("02_two_mutex_deadlock: завершено\n");
  return 0;
}
