#include <libc/syscall.h>
#include <time.h>

clock_t clock(void)
{
    /// @todo clock() is not quite right since its supposed to be time consumed by the program not just time since
    // program start.
    clock_t time;
    syscall0(SYS_PROGRAM_CLOCK, &time);
    return time;
}
