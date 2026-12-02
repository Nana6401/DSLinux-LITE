// SPDX-License-Identifier: GPL-2.0-only
/* Standalone bFLT to keep fetch cheap on a 4 MiB Nintendo DS. */
typedef unsigned int u32;
typedef unsigned long long u64;

struct utsname {
	char sysname[65], hostname[65], release[65], version[65];
	char machine[65], domain[65];
};

struct sysinfo {
	long uptime;
	unsigned long loads[3], totalram, freeram, sharedram, bufferram;
	unsigned long totalswap, freeswap;
	unsigned short procs, pad;
	unsigned long totalhigh, freehigh;
	unsigned int mem_unit;
	char reserved[8];
};

struct statfs {
	unsigned long type, bsize, blocks, bfree, bavail, files, ffree;
	int fsid[2];
	unsigned long namelen, frsize, flags, spare[4];
};

static long syscall3(long number, long a, long b, long c)
{
	register long r0 asm("r0") = a;
	register long r1 asm("r1") = b;
	register long r2 asm("r2") = c;
	register long r7 asm("r7") = number;

	asm volatile("svc 0" : "+r"(r0) : "r"(r1), "r"(r2), "r"(r7)
		     : "memory", "cc");
	return r0;
}

static void print(const char *text)
{
	const char *end = text;
	while (*end)
		++end;
	syscall3(4, 1, (long)text, end - text);
}

static void number(u32 value)
{
	static const u32 places[] = {
		1000000000, 100000000, 10000000, 1000000, 100000,
		10000, 1000, 100, 10, 1,
	};
	char digits[11], *next = digits;
	unsigned int i;

	for (i = 0; i < sizeof(places) / sizeof(places[0]); ++i) {
		char digit = '0';

		while (value >= places[i]) {
			value -= places[i];
			++digit;
		}
		if (digit != '0' || next != digits || places[i] == 1)
			*next++ = digit;
	}
	*next = 0;
	print(digits);
}

static u32 kib(unsigned long count, unsigned long unit)
{
	return ((u64)count * unit) >> 10;
}

__attribute__((section(".text.start"), noreturn))
void _start(void)
{
	struct utsname uts;
	struct sysinfo info;
	struct statfs disk;

	print("DSLinux-Lite\n"
	      "Hardware    Nintendo DS / DS Lite\n"
	      "CPU         ARM946E-S (ARM9), ARM7TDMI coprocessor\n"
	      "Graphics    Nintendo DS graphics engines\n"
	      "Displays    2 x 256x192; monochrome console\n"
	      "Terminal    ttyds + touch keyboard\n"
	      "Shell       BusyBox ash\n"
	      "Home        /linux/DS\n");
	if (!syscall3(122, (long)&uts, 0, 0)) { /* uname */
		print("Hostname    ");
		print(uts.hostname);
		print("\nKernel      ");
		print(uts.sysname);
		print(" ");
		print(uts.release);
		print(" (");
		print(uts.machine);
		print(")\n");
	}
	if (!syscall3(116, (long)&info, 0, 0)) { /* sysinfo */
		print("Uptime      ");
		number(info.uptime);
		print(" s\nRAM         ");
		number(kib(info.freeram, info.mem_unit));
		print(" / ");
		number(kib(info.totalram, info.mem_unit));
		print(" KiB free (4 MiB hardware)\nProcesses   ");
		number(info.procs);
		print("\n");
	}
	if (!syscall3(99, (long)"/linux", (long)&disk, 0) &&
	    disk.type == 0x4d44) { /* MSDOS_SUPER_MAGIC */
		print("microSD     ");
		number(kib(disk.bavail, disk.bsize));
		print(" / ");
		number(kib(disk.blocks, disk.bsize));
		print(" KiB free\n");
	} else {
		print("Storage     /linux in RAM\n");
	}
	syscall3(1, 0, 0, 0);
	__builtin_unreachable();
}
