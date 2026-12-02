/* SPDX-License-Identifier: GPL-2.0-only */
static long call5(long number, long a, long b, long c, long d, long e)
{
	register long r0 asm("r0") = a;
	register long r1 asm("r1") = b;
	register long r2 asm("r2") = c;
	register long r3 asm("r3") = d;
	register long r4 asm("r4") = e;
	register long r7 asm("r7") = number;

	asm volatile("svc 0" : "+r"(r0)
		     : "r"(r1), "r"(r2), "r"(r3), "r"(r4), "r"(r7)
		     : "memory", "cc");
	return r0;
}

static long call3(long number, long a, long b, long c)
{
	return call5(number, a, b, c, 0, 0);
}

static long mount(const char *source, const char *path, const char *type,
		  long flags, const char *options)
{
	return call5(21, (long)source, (long)path, (long)type, flags, (long)options);
}

static void mount_sd(void)
{
	const long sd_flags = 2 | 4 | 16; /* MS_NOSUID | MS_NODEV | MS_SYNCHRONOUS */
	const long bind = 4096; /* MS_BIND */

	if (!mount("/dev/nds-sd", "/mnt/sd", "vfat", sd_flags,
		   "shortname=mixed,errors=remount-ro"))
		mount("/mnt/sd/linux", "/linux", 0, bind, 0);
}

static long start_shell(const char *path, const char **argv, const char **env)
{
	register long r0 asm("r0");
	register long r4 asm("r4") = (long)path;
	register long r5 asm("r5") = (long)argv;
	register long r6 asm("r6") = (long)env;

	/* The vfork child uses registers only until exec or _exit. */
	asm volatile(
		"mov r7, #190\n"
		"svc 0\n"
		"cmp r0, #0\n"
		"bne 1f\n"
		"mov r7, #66\n"           /* setsid */
		"svc 0\n"
		"mov r0, #0\n"
		"ldr r1, =0x540e\n"       /* TIOCSCTTY */
		"mov r2, #0\n"
		"mov r7, #54\n"           /* ioctl */
		"svc 0\n"
		"mov r0, r4\n"
		"mov r1, r5\n"
		"mov r2, r6\n"
		"mov r7, #11\n"           /* execve */
		"svc 0\n"
		"mov r0, #127\n"
		"mov r7, #1\n"
		"svc 0\n"
		"1:\n"
		: "=r"(r0)
		: "r"(r4), "r"(r5), "r"(r6)
		: "r1", "r2", "r7", "memory", "cc");
	return r0;
}

__attribute__((section(".text.start"), noreturn))
void _start(void)
{
	const char *argv[3], *env[5];
	int status;
	long pid;

	argv[0] = "-ash";
	argv[1] = "-i";
	argv[2] = 0;
	env[0] = "HOME=/linux/DS";
	env[1] = "PATH=/bin";
	env[2] = "TERM=dumb";
	env[3] = "PS1=ds# ";
	env[4] = 0;
	mount_sd();
	call3(12, (long)"/linux/DS", 0, 0); /* chdir */
	for (;;) {
		pid = start_shell("/bin/ash", argv, env);
		if (pid > 0) {
			status = 0;
			while (call3(114, pid, (long)&status, 0) == -4)
				;
			if (status != (127 << 8))
				continue;
		}
		call3(4, 1, (long)"Unable to start ash.\n", 21);
		for (;;)
			call3(29, 0, 0, 0);
	}
}

