/* Linux/aarch64 native thread TLS when the initial thread pointer is not 64-byte aligned.
 *
 * The dynamic loader aligns the thread pointer only as the loaded modules' PT_TLS segments ask, so
 * its remainder modulo the 64 bytes thread_tls.c works in depends on the binary and the loader. A
 * new thread has to keep each block at the same offset from its thread pointer, and so needs a
 * pointer with the same remainder, whatever that is.
 *
 * The loader's choice cannot be requested, so this fixture makes it: it moves the initial thread to
 * a copy of its own thread area at each 16-byte remainder, makes thread_tls.c (which it owns) redo
 * the setup there, and creates threads. */
#if defined(CRT_TARGET_OS_LINUX) && defined(__aarch64__)
#include "../src/arch/linux/common/thread_tls.c"
#include <pthread.h>
#include <stdio.h>

#define REMAINDER_STEP 16
#define THREADS 3

/* No stricter than REMAINDER_STEP, so that every remainder below is one a loader could choose. */
static __thread __attribute__((aligned(16))) int data_value = 41;
static __thread __attribute__((aligned(16))) int bss_value;

struct report {
  uintptr_t tp;
  uintptr_t data_address;
  ptrdiff_t data_offset;
  ptrdiff_t bss_offset;
  int data_initial;
  int bss_initial;
};

static __attribute__((aligned(4096))) unsigned char moved_area[0x10000];

static __attribute__((noinline)) void describe_thread(struct report* report) {
  report->tp = current_thread_pointer();
  report->data_address = (uintptr_t)&data_value;
  report->data_offset = (ptrdiff_t)((uintptr_t)&data_value - report->tp);
  report->bss_offset = (ptrdiff_t)((uintptr_t)&bss_value - report->tp);
  report->data_initial = data_value;
  report->bss_initial = bss_value;
}

static void* worker(void* argument) {
  describe_thread(argument);
  data_value = 100;
  bss_value = 200;
  return 0;
}

/* Runs with the thread pointer on the moved copy. */
static __attribute__((noinline)) int check_threads(size_t remainder) {
  struct report creator;
  struct report reports[THREADS];
  pthread_t thread;
  int i;

  data_value = 7;
  bss_value = 8;
  describe_thread(&creator);
  /* As if no setup had been tried yet, with this thread pointer the initial one. */
  tls_state = 0;
  tls_module_count = 0;
  tls_static_size = 0;
  tls_pre_size = 0;
  tls_align = CRT_TLS_ALIGN;
  if (__crt_linux_thread_tls_size() == 0) {
    fprintf(stderr, "pthread_tls_tp_align_test: remainder %zu: setup declined (tp=%#lx)\n",
            remainder, (unsigned long)creator.tp);
    return 1;
  }
  for (i = 0; i < THREADS; ++i) {
    memset(&reports[i], 0, sizeof(reports[i]));
    if (pthread_create(&thread, 0, worker, &reports[i]) != 0 || pthread_join(thread, 0) != 0) {
      fprintf(stderr, "pthread_tls_tp_align_test: remainder %zu: create/join failed\n", remainder);
      return 1;
    }
    if (reports[i].tp == creator.tp || reports[i].data_address == creator.data_address) {
      fprintf(stderr, "pthread_tls_tp_align_test: remainder %zu: thread shares the creator's TLS\n",
              remainder);
      return 1;
    }
    if (reports[i].data_offset != creator.data_offset ||
        reports[i].bss_offset != creator.bss_offset ||
        (reports[i].tp & (tls_align - 1)) != (creator.tp & (tls_align - 1))) {
      fprintf(stderr, "pthread_tls_tp_align_test: remainder %zu: layout differs (tp=%#lx/%#lx)\n",
              remainder, (unsigned long)reports[i].tp, (unsigned long)creator.tp);
      return 1;
    }
    if (reports[i].data_initial != 41 || reports[i].bss_initial != 0 || data_value != 7 ||
        bss_value != 8) {
      fprintf(stderr, "pthread_tls_tp_align_test: remainder %zu: values %d/%d, creator %d/%d\n",
              remainder, reports[i].data_initial, reports[i].bss_initial, data_value, bss_value);
      return 1;
    }
  }
  return 0;
}

/* Copies this thread's area so that the copy's thread pointer has `remainder` modulo
 * CRT_TLS_ALIGN. The live contents are copied, not the initial images: it is the same thread. */
static uintptr_t copy_thread_area(uintptr_t tp0, size_t remainder) {
  size_t below = mapped_bytes_below(tp0, CRT_TLS_PRE_TCB_MAX) & ~(size_t)15;
  size_t above = round_up(tls_static_size, 16);
  uintptr_t tp = round_up((uintptr_t)moved_area + below, 4096) + remainder;
  const crt_dtv_t* dtv0 = thread_dtv(tp0);
  crt_dtv_t* dtv = (crt_dtv_t*)(tp + above + sizeof(crt_dtv_t));
  size_t slots = dtv0[-1].counter;
  size_t i;

  if (below < CRT_TLS_PRE_TCB_MIN ||
      tp + above + (slots + 2) * sizeof(crt_dtv_t) > (uintptr_t)moved_area + sizeof(moved_area)) {
    return 0;
  }
  memset(moved_area, 0, sizeof(moved_area));
  memcpy((void*)(tp - below), (const void*)(tp0 - below), below + above);
  dtv[-1].counter = slots;
  dtv[0] = dtv0[0];
  for (i = 1; i <= slots; ++i) {
    dtv[i] = dtv0[i];
    if (i <= tls_module_count) {
      dtv[i].pointer.val = (void*)(tp + tls_modules[i - 1].distance);
    }
  }
  *(void**)tp = (void*)dtv;
  return tp;
}

static void set_thread_pointer(uintptr_t tp) {
  __asm__ volatile("msr tpidr_el0, %0" : : "r"(tp) : "memory");
}

int main(void) {
  uintptr_t tp0 = current_thread_pointer();
  size_t remainder;
  int failures = 0;

  /* Records the modules even if it declines for this binary's own thread pointer. */
  (void)__crt_linux_thread_tls_size();
  if (tls_module_count == 0) {
    fprintf(stderr, "pthread_tls_tp_align_test: no TLS module was found\n");
    return 1;
  }
  for (remainder = 0; remainder < CRT_TLS_ALIGN; remainder += REMAINDER_STEP) {
    uintptr_t tp;

    /* The setup fills the table again, and the copy needs it. */
    tls_state = 0;
    tls_module_count = 0;
    tls_static_size = 0;
    tls_align = CRT_TLS_ALIGN;
    (void)__crt_linux_thread_tls_size();
    tp = copy_thread_area(tp0, remainder);
    if (tp == 0) {
      fprintf(stderr, "pthread_tls_tp_align_test: cannot copy the thread area\n");
      return 1;
    }
    set_thread_pointer(tp);
    failures += check_threads(remainder);
    set_thread_pointer(tp0);
  }
  if (failures != 0) {
    return 1;
  }
  puts("pthread_tls_tp_align_test: ok");
  return 0;
}
#else
#include <stdio.h>

int main(void) {
  puts("pthread_tls_tp_align_test: skipped (Linux/aarch64 thread pointer layout)");
  return 0;
}
#endif
