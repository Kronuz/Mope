#ifndef _IO_H
#define _IO_H

extern char __getch();
extern int __kbhit();
extern void cuelgaInt9();
extern void descuelgaInt9();
extern void print(char c, int x, int y, char atributo);
extern void print(char *c, int x, int y, char atributo);
extern void cls(char att);

#endif