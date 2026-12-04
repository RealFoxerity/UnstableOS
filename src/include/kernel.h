#ifndef KERNEL_H
#define KERNEL_H
#include <stdint.h>
#include <stdio.h>
#include <UnstableOS/devs.h>
#include <limits.h>

#define KERNEL_TIMER_RESOLUTION_MSEC 4
#define RTC_TIMER_RESOLUTION_HZ 1024
#define RTC_TIME_RESOLUTION_USEC (1000000 / RTC_TIMER_RESOLUTION_HZ)

#define KERNEL_NAME "UnstableOS"
#define KERNEL_VERSION "0.01"
#define KERNEL_FULL_NAME KERNEL_NAME" "KERNEL_VERSION
#define DEFAULT_HOSTNAME "UnstableOS"

#define EINTR_NORESTART 256

#include "kernel_spinlock.h"
extern rw_spinlock_t hostname_lock;
extern char hostname[HOST_NAME_MAX]; // Warning: might not be null terminated!
extern size_t hostname_len;
extern const char * kernel_cmdline;

#define __STR_INNER(x) #x
#define STR(x) __STR_INNER(x)

#define kabort() {asm volatile ("mov %0, %%eax; int $" STR(SYSCALL_INTERR) :: "r"(SYSCALL_ABORT)); asm volatile ("1:; hlt; jmp 1b");} // hlt loop if interrupts were disabled and thus syscall wouldn't fire

// do {...} while (0); to work in if something; else something;

// most probably it doesn't matter anyway, so just kill the kernel at that point...
#define kassert(cond) do {\
    if (!(cond)) {\
        char errmsg[128];\
        sprintf(errmsg, "Kernel assertion `%s` failed in %s()! [%s:%d]\n", #cond, __func__, __FILE__, __LINE__);\
        panic(errmsg);\
    }\
} while (0)
#define UNLINK_DOUBLE_LINKED_LIST(item, list) do {  \
    if ((item)->next != NULL)                       \
        (item)->next->prev = (item)->prev;          \
    else                                            \
        (list)->prev = (item)->prev;                \
    if ((item) != (list))                           \
        (item)->prev->next = (item)->next;          \
    else                                            \
        (list) = (item)->next;                      \
} while (0);

#define APPEND_DOUBLE_LINKED_LIST(item, list) do {  \
    (item)->next = NULL;                            \
    if ((list) == NULL) {                           \
        (list) = item;                              \
    } else {                                        \
        (item)->prev = (list)->prev;                \
        (list)->prev->next = item;                  \
    }                                               \
    (list)->prev = item;                            \
} while (0);


// lowlevel.c, __builtin_ffs works on signed ints
// returns 1 + the index, or 0
__attribute__((pure, regparm(1), no_caller_saved_registers)) unsigned int bsf(unsigned int x);

#include <UnstableOS/syscalls.h>

extern char KERNEL_START[];
extern char KERNEL_END[];
extern char KERNEL_SECT_TEXT_START[];
extern char KERNEL_SECT_TEXT_END[];
extern char KERNEL_SECT_RODATA_START[];
extern char KERNEL_SECT_RODATA_END[];
extern char KERNEL_SECT_DATA_START[];
extern char KERNEL_SECT_DATA_END[];
extern char KERNEL_SECT_BSS_START[];
extern char KERNEL_SECT_BSS_END[];

extern unsigned long _kernel_stack_top, boot_mem_top;
extern volatile time_t system_time_sec, uptime_clicks;

void __attribute__((format(printf, 1, 2))) kprintf(const char *format, ...);

void __attribute__((noreturn)) panic(char * reason);

void kernel_reset_system(); // kernel_ps2.c
int sys_halt(int how);

dev_t dev_get_ephemeral();

/****** feature macros ******/
#define HEAP_POISONING // fills freed chunks with 0x41 and allocated with 0x62

/*
numerous reasons to reschedule:
avoid kernel starvation by a syscall spamming thread
make signals to a *process* forced

since we are already in ring 0, the penalty for calling reschedule is almost zero

however, in a thread that uses syscall very frequently (e.g. writing to a framebuffer)
this would make it extremely slow
if not selected, reschedule only happens on cleanup and non-running thread states (sleep)
*/
//#define SYSCALLS_RESCHEDULE

// most devices start at sc2 and need lookup tables to convert to sc1
// some devices allow to directly set them as sc1, meaning we can skip the conversion
// additionally, some devices might do scancode translation in the bios, especially in emulation
// which makes the setting break keyboard input
//#define PS2_TRY_TO_NEGOTIATE_SC1
#define PS2_MOUSE_PACKET_SPEED 40 // per second; can be 10, 20, 40, 80, 100, 200
//#define PS2_MOUSE_LINUX_COMPAT // makes the psaux device work as it does on linux - 3 bytes; no scroll wheel/5 buttons

// assuming the monitor and gpu is from at least 1994, it should support DDC/EDID
// in cases it doesn't, we can either give up and use 640x480,
// or assume it's a virtual monitor/gpu that doesn't implement DDC/EDID
// e.g. QEMU qxl vga device
//#define VBE_EDID_ASSUME_VIRTUAL_ON_FAILURE

// upper limit for the BGA resolution so we don't set something like 16000x12000
#define BGA_MAX_ALLOWABLE_XRES 5120
#define BGA_MAX_ALLOWABLE_YRES 2700
#define BGA_MAX_AUTOSET_XRES 1920
#define BGA_MAX_AUTOSET_YRES 1080

/* POSIX wants EINVAL on invalid request of any kind, and
 * ENOTTY for non-STREAMS based devices
 *
 * Linux does EINVAL on completely invalid requests,
 * ENOTTY for requests that are normally valid, but not for this kind of device, and
 * ENOTTY for non-STREAMS based devices
 */
//#define POSIX_LIKE_IOCTL_ERRORS

// linux and similar just truncate the read/write size to 0x7ffff000
// we can either do the same, or return -E2BIG on such ints
//#define E2BIG_ON_2G

/* almost all implementations of [p]poll and [p]select do the bare minimum
 * that is, completely ignore SA_RESTART and throw EINTR
 * that includes sortix's os-test and their signal-poll interaction tests
 * as I understand the posix description, SA_RESTART *should* be taken into account
 * so, the following define
 * if set, doesn't follow SA_RESTART at all (except SIGSTOP/SIGTSTP) like linux for example
 * if not set, actually follows SA_RESTART semantics for all signals
 */
#define PPOLL_NO_SA_RESTART
#endif
