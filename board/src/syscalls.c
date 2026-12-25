/* The few functions that newlib expects from the system. Only the heap is real:
 * printf-like functions use it for floating point numbers. */
#include <errno.h>
#include <stddef.h>
#include <sys/stat.h>

#include "fatal.h"

/* From the linker script. */
extern char _heap_start[];
extern char _heap_end[];

void *_sbrk(ptrdiff_t increment)
{
    static char *top = _heap_start;
    if (increment > _heap_end - top || increment < _heap_start - top) {
        errno = ENOMEM;
        return (void *)-1;
    }
    char *previous = top;
    top += increment;
    return previous;
}

_Noreturn void _exit(int status)
{
    (void)status;
    fatal();
}

int _kill(int process, int signal)
{
    (void)process;
    (void)signal;
    errno = EINVAL;
    return -1;
}

int _getpid(void)
{
    return 1;
}

int _write(int file, const char *data, int size)
{
    (void)file;
    (void)data;
    return size;
}

int _read(int file, char *data, int size)
{
    (void)file;
    (void)data;
    (void)size;
    return 0;
}

int _close(int file)
{
    (void)file;
    return -1;
}

int _fstat(int file, struct stat *status)
{
    (void)file;
    status->st_mode = S_IFCHR;
    return 0;
}

int _isatty(int file)
{
    (void)file;
    return 1;
}

int _lseek(int file, int offset, int whence)
{
    (void)file;
    (void)offset;
    (void)whence;
    return 0;
}

/* Called around the constructors of C++, which this program does not have. */
void _init(void)
{
}

void _fini(void)
{
}
