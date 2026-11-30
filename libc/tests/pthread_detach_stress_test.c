/* Detached threads that end at once, against each host's real thread backend.
 *
 * pthread_create_lifetime_test and pthread_detach_lifetime_test force particular interleavings by
 * wrapping pthread.c, and skip on Windows (the first also on macOS). This test forces none and runs
 * everywhere: many creators at once start threads that are already or soon detached, and each
 * creator also keeps allocating and checks its own blocks. With the pthread.c of 97765c67, the
 * "pthread-exit" case hung on Windows/x64.
 *
 * An optional argument ("created-detached", "pthread-exit", "self-detach", "creator-detach") runs
 * one case only. */
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CREATORS 24
#define ROUNDS 600
#define BLOCKS 8

enum lifetime_case {
  CREATED_DETACHED,
  PTHREAD_EXIT,
  SELF_DETACH,
  CREATOR_DETACH,
  CASE_COUNT
};

static const char* const case_names[CASE_COUNT] = {
    "created-detached", "pthread-exit", "self-detach", "creator-detach"};

static int started;
static int finished;

static void* return_at_once(void* arg) {
  __atomic_add_fetch(&finished, 1, __ATOMIC_ACQ_REL);
  return arg;
}

static void* exit_at_once(void* arg) {
  __atomic_add_fetch(&finished, 1, __ATOMIC_ACQ_REL);
  pthread_exit(arg);
}

static void* detach_itself(void* arg) {
  int result = pthread_detach(pthread_self());

  __atomic_add_fetch(&finished, 1, __ATOMIC_ACQ_REL);
  if (result != 0) {
    fprintf(stderr, "pthread_detach_stress_test: self detach failed: %d\n", result);
    exit(1);
  }
  return arg;
}

/* Allocations in the size classes a pthread control block can be split into or merged with. */
static int use_heap(unsigned int tag) {
  unsigned char* blocks[BLOCKS];
  int i;
  size_t j;

  for (i = 0; i < BLOCKS; ++i) {
    size_t size = (size_t)64 << i;

    blocks[i] = (unsigned char*)malloc(size);
    if (blocks[i] == 0) {
      return 1;
    }
    memset(blocks[i], (int)((tag + (unsigned int)i) & 0xffU), size);
  }
  for (i = 0; i < BLOCKS; ++i) {
    size_t size = (size_t)64 << i;

    for (j = 0; j < size; ++j) {
      if (blocks[i][j] != (unsigned char)((tag + (unsigned int)i) & 0xffU)) {
        return 2;
      }
    }
    free(blocks[i]);
  }
  return 0;
}

static int create_one(enum lifetime_case which, const pthread_attr_t* detached_attr) {
  const pthread_attr_t* attr = 0;
  void* (*routine)(void*) = return_at_once;
  pthread_t thread;
  int result;

  if (which == CREATED_DETACHED || which == PTHREAD_EXIT) {
    attr = detached_attr;
  }
  if (which == PTHREAD_EXIT) {
    routine = exit_at_once;
  } else if (which == SELF_DETACH) {
    routine = detach_itself;
  }
  /* Thread creation can run short of resources while many are still ending. */
  while ((result = pthread_create(&thread, attr, routine, 0)) == EAGAIN) {
    sched_yield();
  }
  if (result != 0) {
    return 1;
  }
  __atomic_add_fetch(&started, 1, __ATOMIC_ACQ_REL);
  return which == CREATOR_DETACH && pthread_detach(thread) != 0;
}

struct creator {
  enum lifetime_case which;
  unsigned int tag;
};

static void* create_many(void* arg) {
  const struct creator* creator = (const struct creator*)arg;
  pthread_attr_t attr;
  int i;

  if (pthread_attr_init(&attr) != 0 ||
      pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED) != 0 ||
      pthread_attr_setstacksize(&attr, 128U * 1024U) != 0) {
    return (void*)1;
  }
  for (i = 0; i < ROUNDS; ++i) {
    if (create_one(creator->which, &attr) != 0 || use_heap(creator->tag + (unsigned int)i) != 0) {
      return (void*)1;
    }
  }
  pthread_attr_destroy(&attr);
  return 0;
}

static int run_case(enum lifetime_case which) {
  pthread_t threads[CREATORS];
  struct creator creators[CREATORS];
  int failed = 0;
  int i;

  for (i = 0; i < CREATORS; ++i) {
    creators[i].which = which;
    creators[i].tag = (unsigned int)i * 11U;
    if (pthread_create(&threads[i], 0, create_many, &creators[i]) != 0) {
      return 1;
    }
  }
  for (i = 0; i < CREATORS; ++i) {
    void* result = 0;

    if (pthread_join(threads[i], &result) != 0 || result != 0) {
      failed = 1;
    }
  }
  while (__atomic_load_n(&finished, __ATOMIC_ACQUIRE) != __atomic_load_n(&started, __ATOMIC_ACQUIRE)) {
    sched_yield();
  }
  return failed;
}

int main(int argc, char** argv) {
  int which;
  int ran = 0;

  for (which = 0; which < CASE_COUNT; ++which) {
    if (argc > 1 && strcmp(argv[1], case_names[which]) != 0) {
      continue;
    }
    if (run_case((enum lifetime_case)which) != 0) {
      fprintf(stderr, "pthread_detach_stress_test: %s failed (errno=%d)\n", case_names[which], errno);
      return 1;
    }
    ++ran;
  }
  if (ran == 0) {
    fprintf(stderr, "pthread_detach_stress_test: unknown case\n");
    return 1;
  }
  printf("pthread_detach_stress_test: ok\n");
  return 0;
}
