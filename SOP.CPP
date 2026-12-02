#include "pcx.h"
#include "mtask.h"
#include "io.h"
#include <stdlib.h>
#include <dos.h>

#include <conio.h>
#include <iostream.h>

#define BIN "²±°  "
#define BOUT "  °±²Û"
#define SOLUCION "Solucion de la cena de los filosofos con "
#define NOMBRES "[ German Mendez Bravo - Sergio Bravo Solorio - Guadalupe Bedolla Gaona - Cristina G. Escalante Minakata ] "
#define MATERIA "Sistemas Operativos I"
#ifdef BUZONES
  #define BGCOLOR 0x70
  #define COLOR1 0x0f
  #define COLOR2 0x0c
  #define COLOR3 0x0e
  #define COLOR4 0x00
  #define CON "buzones "
#else
  #define BGCOLOR 0x00
  #define COLOR1 0x0c
  #define COLOR2 0x0c
  #define COLOR3 0x0f
  #define COLOR4 0x07
  #define CON "semaforos "
#endif
int DibujaBarra(int x)
{
  if(x>79) x=79;
  int msg=0, pintados=0, ret=x-1;
  int color=0x00;
  char *aux=BIN;
  while(x<80) {
    if(!*aux) {
      switch(msg) {
	case 0: msg++; aux=SOLUCION; color=COLOR1; break;
	case 1: msg++; aux=CON; color=COLOR2; break;
	case 2: msg++; aux=NOMBRES; color=COLOR3; break;
	case 3: msg++; aux=MATERIA; color=COLOR4; break;
	case 4: msg++; aux=BOUT; color=0x00; break;
	default: x=80; break;
      }
    }
    if(*aux) {
      if(x>=0) {
	print(*aux,x,24,color|BGCOLOR);
	pintados++;
      }
    }
    x++;
    aux++;
  }
  if(pintados == 0) return 79;
  return ret;
}

#define N          5                  // Cantidad de filosofos.
#define LEFT       ( (i==0)?4:i-1 )   // Numero del vecino izquierdo de i.
#define RIGHT      ( (i==4)?0:i+1 )   // Numero del vecino derecho de i.
#define PENSANDO   0                  // El filosofo esta pensando.
#define HAMBRIENTO 1                  // El filosofo esta hambriento.
#define COMIENDO   2                  // El filosofo esta comiendo.

#ifdef BUZONES
  #define PROGRAMA "Muestra el funcionamiento de buzones para el manejo de multitareas."
  #define BARRAPCX "bbuzon.pcx"
  #define AVISO     -1                  // Buzon de avisos
#else
  #define PROGRAMA "Muestra el funcionamiento de semaforos para el manejo de multitareas."
  #define BARRAPCX "bsemaf.pcx"
  semaforo mutex=1;                     // exclusion mutua para regiones criticas.
  semaforo s[N];                        // Un semaforo por filosofo.
#endif

#define Filo1_ANCHO 63                // \
#define Filo2_ANCHO 115               //  |
#define Filo3_ANCHO 142               //  |
#define Filo4_ANCHO 125               //  |
#define Filo5_ANCHO 93                //  |  Variables y defines que sirven
				      //   \ Para contener los graficos de
PCX mesaPCX;                          //   / los filosofos y sus posiciones
PCX filosofo1PCX;                     //  |  en la pantalla.
PCX filosofo2PCX;                     //  |
PCX filosofo3PCX;                     //  |
PCX filosofo4PCX;                     //  |
PCX filosofo5PCX;                     //  |
PCX barraPCX;                         // /

int estado[N];                        // arreglo para seguir la pista de todos.

int modo_texto=0;                     // variabla que indica si es texto o graficos.
struct {
  int x, y;
} f[5];
// Imprime en la pantalla (graficamente o en modo de texto) el estado actual
// de todos los filosofos.
void imprime()
{
  if(modo_texto) {
    for(int i=0; i<N; i++) {
      switch(estado[i]) {
        case HAMBRIENTO: print("Hambriento.", f[i].x, f[i].y, 0x20); break;
        case PENSANDO:   print("Pensando.  ", f[i].x, f[i].y, 0x70); break;
        case COMIENDO:   print("Comiendo.  ", f[i].x, f[i].y, 0x40);
                         ASSERT(estado[LEFT]!=COMIENDO);
                         ASSERT(estado[RIGHT]!=COMIENDO);
      }
    }
  }
  else {
    for(int i=0; i<N; i++) {
      if(estado[i]==COMIENDO) {
        ASSERT(estado[LEFT]!=COMIENDO);
        ASSERT(estado[RIGHT]!=COMIENDO);
      }
    }
    Dibuja_PCX(&mesaPCX);
    Dibuja_PCX(153, 45, Filo1_ANCHO*estado[0],0, Filo1_ANCHO*estado[0]-1+Filo1_ANCHO,140, &filosofo1PCX);
    Dibuja_PCX(43,  44, Filo5_ANCHO*estado[4],0, Filo5_ANCHO*estado[4]-1+Filo5_ANCHO,153, &filosofo5PCX);
    Dibuja_PCX(205, 42, Filo2_ANCHO*estado[1],0, Filo2_ANCHO*estado[1]-1+Filo2_ANCHO,157, &filosofo2PCX);
    Dibuja_PCX(0,   38, Filo4_ANCHO*estado[3],0, Filo4_ANCHO*estado[3]-1+Filo4_ANCHO,161, &filosofo4PCX);
    Dibuja_PCX(157, 35, Filo3_ANCHO*estado[2],0, Filo3_ANCHO*estado[2]-1+Filo3_ANCHO,164, &filosofo3PCX);
    actualiza_pantalla();
  }
}

#ifdef BUZONES
void prueba(int i)             // i: numero del filosofo, de 0 a N-1
{
  if( estado[i]     == HAMBRIENTO &&
      estado[LEFT]  != COMIENDO   &&
      estado[RIGHT] != COMIENDO ) {
    estado[i]=COMIENDO;
    send(i,NULL);              // avisamos al filosofo que puede comer
  }
}
void toma_tenedores(int i)     // i: numero del filosofo, de 0 a N-1
{
  receive(AVISO);              // El filosofo avisa a los demas que va a ver
  estado[i]=HAMBRIENTO;        // Registrar el hecho de que el filosofo i tiene hambre
  prueba(i);                   // Tratar de adquirir 2 tenedores
  imprime();                   // Dibujamos el estado actual de los filosofos
  send(AVISO,NULL);            // El filosofo avisa que termino
  receive(i);                  // Bloqueamos si no se adquirieron los tenedores
}
void deja_tenedores(int i)     // i: numero del filosofo, de 0 a N-1
{
  receive(AVISO);              // El filosofo avisa a los demas que va a ver
  estado[i]=PENSANDO;          // El filosofo termino de comer
  prueba(LEFT);                // Ver si el vecino izquierdo ahora puede comer
  prueba(RIGHT);               // Ver si el vecino derecho ahora puede comer
  imprime();                   // Dibujamos el estado actual de los filosofos
  send(AVISO,NULL);            // El filosofo avisa que termino
}
#else
void prueba(int i)             // i: numero del filosofo, de 0 a N-1
{
  if( estado[i]     == HAMBRIENTO &&
      estado[LEFT]  != COMIENDO   &&
      estado[RIGHT] != COMIENDO ) {
    estado[i]=COMIENDO;
    up(&s[i]);
  }
}
void toma_tenedores(int i)     // i: numero del filosofo, de 0 a N-1
{
  down(&mutex);                // Entra a la region critica
  estado[i]=HAMBRIENTO;        // Registrar el hecho de que el filosofo i tiene hambre
  prueba(i);                   // Tratar de adquirir 2 tenedores
  imprime();                   // Dibujamos el estado actual de los filosofos
  up(&mutex);                  // Salimos de la region critica
  down(&s[i]);                 // Bloqueamos si no se adquirieron los tenedores
}
void deja_tenedores(int i)     // i: numero del filosofo, de 0 a N-1
{
  down(&mutex);                // Entra a la region critica
  estado[i]=PENSANDO;          // El filosofo termino de comer
  prueba(LEFT);                // Ver si el vecino izquierdo ahora puede comer
  prueba(RIGHT);               // Ver si el vecino derecho ahora puede comer
  imprime();                   // Dibujamos el estado actual de los filosofos
  up(&mutex);                  // Salimos de la region critica
}
#endif
// Esta funcion hace que un filosofo se mantenga comiendo por un tiempo
// aleatorio
void come()
{
  DWORD m=(rand()%2000)+500;   // numero aleatorio entre 500 y 2500 ms
  Sleep(m);                    // duerme al proceso
}
// Esta funcion hace que un filosofo se mantenga pensando por un tiempo
// aleatorio
void piensa()
{
  DWORD m=(rand()%4000)+500;   // numero aleatorio entre 500 y 4500 ms
  Sleep(m);                    // duerme al proceso
}
void filosofo(void far *param) // Filosofos
{
  if(modo_texto) {             // Imprimimos al filosofo 1 si estamos en
    print("filosofo", f[(int)param].x, f[(int)param].y-1, 7); // modo texto.
    print('1'+(int)param, 9+f[(int)param].x, f[(int)param].y-1, 7);
  }
  while(1) {                    // Repetir indefinidamente.
    piensa();                   // El filosofo esta pensando.
    toma_tenedores((int)param); // Adquirir los dos tenedores o bloquearse.
    come();                     // Delicioso espagueti.
    deja_tenedores((int)param); // Dejar ambos tenedores en la mesa.
  }
}

void manager()
{
  long superx=320;      // Utilizado por la barra rotante inferior.
  DWORD speed=0;
#ifdef BUZONES
  send(AVISO,NULL);
#endif
  while(1) {            // Repetir indefinidamente.
    if(!modo_texto) {   // Si estamos en modo grafico
      if(msTimer>speed) {
	speed=msTimer+30; // que espere 30 milisegundos
	DibujaDirecto_PCX((int)superx--, 190, &barraPCX); // rotamos y dibu-
	if(superx+barraPCX.cabeza.ancho<0) superx=320;    // jamos la barra
      }
    } else {
      if(msTimer>speed) {
	speed=msTimer+100; // que espere 30 milisegundos
	superx=DibujaBarra((int)superx); // rotamos y dibujamos la barra
      }
    }
    if(__kbhit()) {      // Checamos si hay una tecla presionada.
      char m=__getch();
      if(m==27) break;  // ESC = salir del programa.
    }
  }
}

void main(int argc, char *argv[])
{
  if(argc==2) { // Imprimimos ayuda si los argumentos no checan:
    if(argv[1][0]=='/'||argv[1][0]=='-') {
      if(argv[1][1]=='H'||argv[1][1]=='h'||argv[1][1]=='?') {
	cout<<"\nGMBSoft(C) All rights reserved. Copyright(C) 2000."<<endl;
	cout<<PROGRAMA<<endl;
	cout<<"utilizando y resolviendo el problema de la cena de los filosofos."<<endl;
	cout<<"USO: MTASK [-h|-t]"<<endl;
	cout<<"DONDE:"<<endl;
	cout<<"       -h   Esta pantalla de ayuda."<<endl;
	cout<<"       -t   Muestra el programa en modo texto."<<endl;
	return;
      }
      if(argv[1][1]=='T'||argv[1][1]=='t') {
	modo_texto=1;
	f[0].x=33; f[0].y=4;
	f[1].x=53; f[1].y=10;
	f[2].x=43; f[2].y=19;
	f[3].x=23; f[3].y=19;
	f[4].x=13; f[4].y=10;
      }
    }
  }

  if(!modo_texto) {
    Abrir_PCX("mesa.pcx", &mesaPCX);        //
    Abrir_PCX("filo5.pcx", &filosofo5PCX);  //  Abrimos las imagenes
    Abrir_PCX("filo4.pcx", &filosofo4PCX);  //  PCX necesarias para dibujar
    Abrir_PCX("filo2.pcx", &filosofo2PCX);  //  a los filosofos en modo
    Abrir_PCX("filo1.pcx", &filosofo1PCX);  //  grafico.
    Abrir_PCX("filo3.pcx", &filosofo3PCX);  //
    Abrir_PCX(BARRAPCX, &barraPCX);         //
    initVideo(); // cambia el modo de video a VGA 320x200
    CambiaPaleta(&mesaPCX);                 // Cambiamos la paleta del modo grafico.
  }
  cls(7);
  imprime();                                //
  randomize();                              //
  cuelgaInt9();                             // Nos colgamos del teclado.
  multitarea(TRUE);                         // Inicia multitarea.
  for(int i=0; i<5; i++)
    CreaProceso(filosofo, (void far*)i);    // Creamos los procesos de los filosofos
					                        //
  manager();                                // Llamamos al encargado del proceso
					                        // maestro principal.
					                        //
  multitarea(FALSE);                        // Termina multitarea.
					                        //
  descuelgaInt9();                          // Liberamos el teclado
  if(!modo_texto)                           // Si usamos modo grafico
    endVideo();                             // cambia el modo de video a texto
  else cls(7);
  // Termina el programa.
}
