#include <dos.h>
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <malloc.h>
#include "pcx.h"

#define MAXALLOCS 10  // numero maximo de elementos que se pueden reservar
                      // (max. # de imagenes que se van a abrir)

unsigned long MEMdonde;
int numbuff=0;
unsigned char __huge *membuff[MAXALLOCS];
unsigned char __huge *backbuff;

void freeall()
{
  numbuff=0;
  while(membuff[numbuff]!=0) {
    hfree( membuff[numbuff] );
    numbuff++;
  }
}
unsigned char __huge* alloc(unsigned long size)
{
  if(numbuff>=MAXALLOCS) return 0;
  unsigned char __huge *aux=(unsigned char __huge *)halloc(size, 1);
  if(aux) membuff[numbuff++]=aux;
  return aux;
}
void termina(int err)
{
  switch(err) {
    case 0:  break;
    case 1:  printf("\nError: No se puede abrir el archivo.");
             break;
    case 2:  printf("\nError: No es un PCX valido.");
             break;
    case 3:  printf("\nError: El PCX no es PCX version 5.");
             break;
    case 4:  printf("\nError: La codificacion usada en el PCX no es RLE.");
             break;
    case 5:  printf("\nError: La imagen no es de 8 bits (256 colores).");
             break;
    case 6:  printf("\nError: No se puede reservar memoria.");
	     break;
    case 7:  printf("\nError: La memoria tiene problemas.");
	     break;
    case 8:  printf("\nError: PCX demasiado grande!.");
	     break;
    default: printf("\nError: Error desconocido (%d).", err);
	     break;
  }
  freeall();
  fcloseall();
  exit(err);
}
// Funcion que sirve para cambiar al modo de video VGA 320x200x256:
void initVideo()
{
  assert(backbuff==0);
  backbuff=alloc(64000UL);
  if(backbuff==0) termina(6);
  union REGS regs;
  regs.x.ax=0x13;
  int86(0x10,&regs, &regs);
}
// Funcion que sirve para cambiar al modo texto:
void endVideo()
{
  union REGS regs;
  regs.x.ax=0x03;
  int86(0x10,&regs, &regs);
  freeall();
}
//Funcion que sirve para escribur un pixel en la pantalla:
//Funcion que pasa el buffer a la pantalla VGA
void actualiza_pantalla()
{
  assert(backbuff);
  unsigned char __huge *dest = (unsigned char __huge *)MK_FP(0xA000,0);
  unsigned char __huge *src = backbuff;
  _asm cli;
  for(long i=0; i<60480L; i++) *dest++=*src++;  // 64000=toda la pantalla
  _asm sti;
}
//Funcion para abrir el archivo PCX:
void Abrir_PCX(char *nombre, PCX *imagen)
{
  FILE *archivo;
  archivo = fopen(nombre, "rb");  // se abre el archivo para lectura
  if(archivo==0) termina(1);

  if(fread(&imagen->cabeza, 1, 128, archivo)!=128) termina(1);  // se lee la cabecera del PCX

  // Checar que sea un PCX valido:
  if(imagen->cabeza.manufacturer!=10) termina(2);  // checa si es un PCX
  if(imagen->cabeza.version!=5) termina(3);        // Es una version correcta?
  if(imagen->cabeza.encoding!=1) termina(4);       // Esta codificado en RLE?
  if(imagen->cabeza.bits_por_pixel!=8) termina(5); // Bits por pixel==8?

  imagen->cabeza.alto++;
  imagen->cabeza.ancho++;
  if(imagen->cabeza.alto%2) imagen->cabeza.alto++;
  if(imagen->cabeza.ancho%2) imagen->cabeza.ancho++;

  long numero_de_pixeles = imagen->cabeza.ancho;
  numero_de_pixeles*=imagen->cabeza.alto;

  // reservamos memoria para guardar el PCX decodificado:
  imagen->dibujo = alloc(numero_de_pixeles);
  if(imagen->dibujo==0) termina(7);  // en caso de error salir del programa

// hacemos un puntero a la primera posicion de la memoria que reservamos:
  long dibujo=0;
  int indice;
  unsigned char dato1, dato2;
  unsigned char __huge *src = imagen->dibujo;
  // decodificamos la imagen:
  while(dibujo<numero_de_pixeles) {
    fread(&dato1,1,1,archivo);       // se lee un solo byte
    if(dato1>=192) {  // si el valor es mayor que el del convenio PCX:
      fread(&dato2,1,1,archivo);    // se lee el segundo byte (el del color)
      dato1-=192;	            // cuantos bytes de ese color debe haber?
      // se escribe los bytes decodificados en la memoria reservada:
      for(indice=0; indice<dato1; indice++) {
        *src++=dato2;
        if(dibujo++>=numero_de_pixeles) break;
      }
    }
    else {  // si el valor no es mayor que el del convenio:
      *src++=dato1;
      dibujo++;
    }
  }
  fseek(archivo, -768L, SEEK_END);
  for(indice=0; indice<256; indice++) {
    fread(&imagen->paleta[indice].R, 1, 3, archivo);
    imagen->paleta[indice].R = imagen->paleta[indice].R/4;
    imagen->paleta[indice].G = imagen->paleta[indice].G/4;
    imagen->paleta[indice].B = imagen->paleta[indice].B/4;
  }
  fclose(archivo);
}
void Cambia_indice_de_paleta(int indice, RGB *paleta)
{
  // dice a la tarjeta de video que se va a modificar la paleta:
  outp(0x3c6,0xff);

  // avisa a la tarjeta de video cual indice es el que se modifica:
  outp(0x3c8, indice);

  // se cambian los valores de RGB:
  outp(0x3c9, (unsigned char)paleta->R);
  outp(0x3c9, (unsigned char)paleta->G);
  outp(0x3c9, (unsigned char)paleta->B);
}
// cambia la paleta actual
void CambiaPaleta(PCX *imagen)
{
  int indice;
  for(indice=0; indice<256; indice++)
    Cambia_indice_de_paleta(indice, &imagen->paleta[indice]);
}

// Funcion que dibuja un PCX en algun lugar de la pantalla:
void Dibuja_PCX(PCX *imagen)
{
  unsigned char __huge *dest=backbuff;
  unsigned char __huge *src=imagen->dibujo;
  for(int y=0;y<imagen->cabeza.alto;y++)
    for(int x=0;x<imagen->cabeza.ancho;x++)
      *dest++=*src++;
}
void Dibuja_PCX(int xx, int yy, int x1, int y1, int x2, int y2, PCX *imagen)
{
  unsigned char __huge *dest   = backbuff;
  unsigned char __huge *src    = imagen->dibujo;

  dest+=(yy*320);
  dest+=xx;

  src+=(y1*imagen->cabeza.ancho+x1);

  unsigned char __huge *marco  = dest;
  unsigned char __huge *marco2 = src;

  for(int y=y1;y<=y2;y++) {
    for(int x=x1;x<=x2;x++) {
       if( yy+y-y1<200 && xx+x-x1<320 ) {
         if(*src) *dest=*src;
         dest++;
         src++;
       }
    }
    marco+=320;
    dest=marco;
    marco2+=imagen->cabeza.ancho;
    src=marco2;
  }
}
void DibujaDirecto_PCX(int xx, int yy, PCX *imagen)
{
  unsigned char far *dest=(unsigned char far *)MK_FP(0xa000, 0);
  dest+=((yy*320)+xx);
  unsigned char __huge *src=imagen->dibujo;

  unsigned char far *marco=dest;
  unsigned char __huge *marco2=src;
  for(int y=0;y<imagen->cabeza.alto;y++) {
    for(int x=0;x<imagen->cabeza.ancho;x++) {
       if( yy+y<200 && xx+x<320 && yy+y>=0 && xx+x>=0 )
         if(*src) *dest=*src;
       dest++;
       src++;
    }
    marco+=320;
    dest=marco;
    marco2+=imagen->cabeza.ancho;
    src=marco2;
  }
}
