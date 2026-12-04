# DSLinux-LITE
Linux 7.3.5 on a original DS without the need of ram extension ! (just 4mb btw !)

This port of linux was created thanks to nugget-linux and dslinux source code . (and also ai srry)

quick warning : the source code can take while sometime before i can update it so some new features that requires user input (ex : custom pacakges) can take a while before being possible

HUGE HUGE THANKS TO ACTION RETRO FOR NUGGET-LINUX the kernel he made is so tiny and good it can run on basically anything after some work so go star nugget-linux https://github.com/ActionRetro/nugget-linux

DSLinux-LITE 1.2.0 includes `dspkg` for packages stored on your SD card.

to run any bash script or other please use the exec command

HOW TO INSTALL :
1) download the latest nds
2) Copy the nds file to the root of your r4 sd card
3) launch it on your ds

HOW TO UPDATE :
1) copy the new nds file

HOW TO OPEN GUI IN DSLINUX :
1) start dslinux
2) enter the command "gui" without quotations

The ROM creates `/linux/DS` and `/linux/Packages` on a writable DLDI-compatible microSD. The shell starts in `/linux/DS`. Run `fetch` for system info and use `sh ./script.sh` to launch scripts. See [CONTROLS.txt](CONTROLS.txt) and [BUILD.txt](BUILD.txt).

What can you do ? :
You can use a normal linux kernel as a normal os on the ds with the extra pacakge manager and gui added in there for funzies

## Make your own package

See [Making a DSLinux-LITE package](PACKAGES.md) for a working example, the archive format, and troubleshooting.

## Get Brand new verified packages !

Verified pacakges can be download from https://github.com/Nana6401/DSLinux-LITE/tree/main/packages)

## HOW TO RUN SPECIAL PACKAGES
Some packages require special commands to run . Here they are :
1) Micropython
to run micropython extract the micropython zip to the root of your sdcard (the linux folder), use the command "dspkg install micropython" and "exec ./bin/python " and a filename if wanting to use a .py file
