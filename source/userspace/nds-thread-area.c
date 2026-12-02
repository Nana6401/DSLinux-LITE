/* DS ARM946E-S musl thread area setup. */
#include <stdint.h>

extern uintptr_t __a_gettp_ptr __attribute__((visibility("hidden")));
extern uintptr_t __a_cas_ptr __attribute__((visibility("hidden")));
extern uintptr_t __a_barrier_ptr __attribute__((visibility("hidden")));

static void __attribute__((naked)) nds_get_tp(void)
{
	/* __aeabi_read_tp must preserve r1-r3 as well as callee-saved registers. */
	__asm__ volatile ("push {r7}\n"
			  "ldr r7, =0x000f0006\n"
			  "svc 0\n"
			  "pop {r7}\n"
			  "bx lr");
}

int __set_thread_area(void *thread_pointer)
{
	register long r0 __asm__("r0") = (long)thread_pointer;
	register long r7 __asm__("r7") = 0x000f0005;

	__a_gettp_ptr = (uintptr_t)nds_get_tp;
	__a_cas_ptr = 0x00000fc0;
	__a_barrier_ptr = 0x00000fa0;
	__asm__ volatile ("svc 0" : "+r"(r0) : "r"(r7) : "memory", "cc");
	return r0;
}

