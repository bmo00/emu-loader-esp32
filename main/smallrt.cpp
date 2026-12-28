// The few things the loader needs from the support code of C++, in place of the ones of its library: 12 KB less of
// flash. The loader is built without exceptions, so an error of the library already ended in abort(), with the
// text of the exception never shown; here it does so without the code that built that exception. No header: the
// linker takes these instead of the ones in libstdc++.
#include <new>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace std {
void __throw_bad_alloc() { abort(); }
void __throw_bad_function_call() { abort(); }
void __throw_length_error(const char *) { abort(); }
void __throw_logic_error(const char *) { abort(); }
void __throw_out_of_range(const char *) { abort(); }
void __throw_out_of_range_fmt(const char *, ...) { abort(); }
void __throw_invalid_argument(const char *) { abort(); }
void __throw_system_error(int) { abort(); }
void __throw_bad_cast() { abort(); }
}  // namespace std

// As the ones of the library: memory that is not there stops the loader (who can do without asks with malloc or
// with nothrow). Not at once: without PSRAM a TLS connection takes nearly all of it for some seconds, and gives it back
void * operator new(size_t n) {
  void * p = malloc(n ? n : 1);
  for (int i = 0; !p && i < 100 && xTaskGetSchedulerState() == taskSCHEDULER_RUNNING; ++i) {
    vTaskDelay(pdMS_TO_TICKS(50));
    p = malloc(n ? n : 1);
  }
  if (!p) abort();
  return p;
}
void * operator new[](size_t n) { return operator new(n); }
void * operator new(size_t n, std::nothrow_t const &) noexcept { return malloc(n ? n : 1); }
void * operator new[](size_t n, std::nothrow_t const &) noexcept { return malloc(n ? n : 1); }
void operator delete(void * p) noexcept { free(p); }
void operator delete[](void * p) noexcept { free(p); }
void operator delete(void * p, size_t) noexcept { free(p); }
void operator delete[](void * p, size_t) noexcept { free(p); }
