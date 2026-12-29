// printf and scanf without numbers with decimals: 17 KB less of flash. ESP-IDF always asks the C library for the
// two functions that read and write them ("%f", "%g"), used or not. Nothing in the loader or in what it is built
// with prints or reads one (FabGL read the clock of a video mode so: patches/fabgl-without-float-modeline.patch).
// With these, such a format writes nothing and reads nothing.
struct _reent;
struct _prt_data_t;
struct _scan_data_t;
struct __sFILE;

int _printf_float(struct _reent * r, struct _prt_data_t * data, struct __sFILE * f, void * put, void * args) {
  (void)r, (void)data, (void)f, (void)put, (void)args;
  return -1;
}

int _scanf_float(struct _reent * r, struct _scan_data_t * data, struct __sFILE * f, void * args) {
  (void)r, (void)data, (void)f, (void)args;
  return 0;
}

// The texts of the errors of the C library ("No such file or directory"...), 3 KB of flash: only two messages of
// ESP-IDF about a connection lost asked for them, and the log of the loader gives the number of an error (the
// build sends strerror here: main/CMakeLists.txt)
char * __wrap_strerror(int error) {
  static char number[12];
  char * at = number + sizeof(number) - 1;
  unsigned value = error < 0 ? 0u - (unsigned)error : (unsigned)error;
  do {
    *--at = (char)('0' + value % 10);
    value /= 10;
  } while (value);
  if (error < 0) *--at = '-';
  return at;
}
