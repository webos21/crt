/* The libc copy of demand commit; see <private/crt_windows_demand.h>. */
#define CRT_DEMAND_API
#include "demand_commit_impl.h"

struct crt_demand_exception_record {
  unsigned long ExceptionCode;
  unsigned long ExceptionFlags;
  void* ExceptionRecord;
  void* ExceptionAddress;
  unsigned long NumberParameters;
  uintptr_t ExceptionInformation[15];
};

struct crt_demand_exception_pointers {
  struct crt_demand_exception_record* ExceptionRecord;
  void* ContextRecord;
};

__declspec(dllimport) void* __stdcall AddVectoredExceptionHandler(
    unsigned long, long(__stdcall*)(struct crt_demand_exception_pointers*));

static long __stdcall crt_demand_handler(struct crt_demand_exception_pointers* info) {
  struct crt_demand_exception_record* record = info->ExceptionRecord;

  if (record->ExceptionCode == 0xC0000005UL && record->NumberParameters >= 2 &&
      crt_demand_fault(record->ExceptionInformation[1], record->ExceptionInformation[0])) {
    return -1; /* EXCEPTION_CONTINUE_EXECUTION */
  }
  return 0;
}

/* For a process without the CRT startup's safety net, which also handles these faults. */
void __crt_windows_demand_install(void) {
  static unsigned long installed_in; /* by process: a fork() child inherits the value, not the handler */
  unsigned long pid = GetCurrentProcessId();

  if (__atomic_exchange_n(&installed_in, pid, __ATOMIC_SEQ_CST) != pid) {
    AddVectoredExceptionHandler(1, crt_demand_handler);
  }
}
