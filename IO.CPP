#include <dos.h>
#include "io.h"
char buffer[256];
int b_head, b_tail;

void interrupt (*oldint9)();
void interrupt int9()
{
  oldint9();
  int far *head=(int far*)MK_FP(0x0040,0x001a);
  int far *tail=(int far*)MK_FP(0x0040,0x001c);
  int far *cont=(int far*)MK_FP(0x0040,*head);
  if( *head!=*tail ) {
    char m=(*cont)&0xff;
    int tmp=(b_head+1)&255;
    if(tmp!=b_tail) {
      buffer[b_head]=m;
      b_head=tmp;
      *head=*tail;
    }
  }
}
char __getch()
{
  char m;
  if(b_head!=b_tail) {
    m=buffer[b_tail];
    b_tail=(b_tail+1)&255;
  }
  return m;
}
int __kbhit()
{
  if(b_head!=b_tail) return 1;
  return 0;
}
void cuelgaInt9()
{
  REGS regs;
  SREGS sregs;

  regs.x.ax = 0x3509;
  int86x(0x21, &regs, &regs, &sregs);
  oldint9=(void(interrupt far *)())MK_FP(sregs.es, regs.x.bx);

  regs.x.ax = 0x2509;
  regs.x.dx = FP_OFF(int9);
  sregs.ds = FP_SEG(int9);
  int86x(0x21, &regs, &regs, &sregs);
}
void descuelgaInt9()
{
  REGS regs;
  SREGS sregs;

  regs.x.ax = 0x2509;
  regs.x.dx = FP_OFF(oldint9);
  sregs.ds = FP_SEG(oldint9);
  int86x(0x21, &regs, &regs, &sregs);
}
void print(char c, int x, int y, char atributo)
{
  // el segmento de la memoria de video es B800h
  char far *pantalla=(char far*)MK_FP(0xb800,0);
  *(pantalla+(y*80+x)*2)=c;
  *(pantalla+(y*80+x)*2+1)=atributo;
}
void print(char *c, int x, int y, char atributo)
{
  while(*c) print(*c++,x++,y,atributo);
}
void cls(char att)
{
  int x,y;
  for(x=0;x<80;x++)
    for(y=0;y<25;y++)
      print(' ',x,y,att);
}
