#include <pthread.h>

#include <cstdio>

static pthread_mutex_t a = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t b = PTHREAD_MUTEX_INITIALIZER;

static void *worker(void *)
{
  for (int i = 0; i < 1000; ++i)
  {
    pthread_mutex_lock(&a);
    pthread_mutex_lock(&b);
    pthread_mutex_unlock(&b);
    pthread_mutex_unlock(&a);
  }
  return nullptr;
}

int main()
{
  pthread_t t1;
  pthread_t t2;
  pthread_create(&t1, nullptr, worker, nullptr);
  pthread_create(&t2, nullptr, worker, nullptr);
  pthread_join(t1, nullptr);
  pthread_join(t2, nullptr);
  std::printf("01_no_deadlock: завершено без инверсий порядка блокировок\n");
  return 0;
}
