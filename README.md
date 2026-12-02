# DSLinux-LITE
Linux 7.3.5 on a original DS without the need of ram extension ! (just 4mb btw !)

This port of linux was created thanks to nugget-linux and dslinux source code . (and also ai srry)

HUGE HUGE THANKS TO ACTION RETRO FOR NUGGET-LINUX the kernel he made is so tiny and good it can run on basically anything after some work so go star nugget-linux https://github.com/ActionRetro/nugget-linux

For now no package manager but i am working on one easy to control.

BUG WAIT FOR 1.1.1 :
IN THE LAST VERSION WE FORGOT TO MOUNT THE CREATED LINUX FOLDER THAT SHOULDNT BREAK ANYTHING BUT FILES CANNNOT BE ACCESS IN THE DS

HOW TO INSTALL :
1) download the latest nds
2) Copy the nds file to the root of your r4 sd card
3) launch it on your ds

HOW TO UPDATE :
1) copy the new nds file

Starting with 1.1.0, the ROM creates a standard directory layout under
`/linux` on a writable DLDI-compatible microSD, including `/linux/Package`.
Existing files are kept. The root shell starts in `/home/ds`. See
[CONTROLS.txt](CONTROLS.txt) and [BUILD.txt](BUILD.txt) for details.

What can you do ? :
You can use a normal linux kernel as a normal os on the ds , a graphical interface will be added after the package manager.
