# Mope

![The semaphore build running in DOSBox: four philosophers thinking, one eating](running.png)

A preemptive multitasking kernel for DOS, written from scratch for my Operating Systems
course in 2000 with Borland C/C++ 3.1. It hooks the timer interrupt (`INT 8`), switches tasks
by swapping their stack segment and pointer every quantum, and offers semaphores and
mailboxes. My professor, Hugo Fernando Hernández, called it the best kernel anyone had handed
him in his years teaching the course.

It proves itself on the Dining Philosophers, rendered in 3D Studio Max and colored by state:
*pensando* (thinking, white), *hambriento* (hungry, yellow) and *comiendo* (eating, red).

![A philosopher thinking, hungry, and eating](philosophers.png)

![The philosophers' table rendered in 3D Studio Max](screenshot.png)

- `semaf.exe`: the philosophers synchronized with semaphores (*semáforos*).
- `buzones.exe`: the same, with mailboxes (*buzones*).
- `MTASK.CPP`, `MTASK.H`: the kernel.

## Run it

With [DOSBox Staging](https://www.dosbox-staging.org): `dosbox semaf.exe` or `dosbox buzones.exe`.

## Read more

[Mope](https://kronuz.com/projects/early-work/mope/) on my blog.

Part of my [early work](https://kronuz.com/projects/early-work/), the projects from my first website, recovered from an old backup.

Released under the MIT license, see `LICENSE`.
