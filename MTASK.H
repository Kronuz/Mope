#ifndef _MTASK_H
#define _MTASK_H
#include <assert.h>

//#define ASSERT(n) assert(n)
#define ASSERT(n) (NULL)

#define NULL ( (void far *)0 )

#define MAXMSG 1024      // numero maximo de mensajes por buzon
#define STACK_SIZE 1024  // tama¤o de la pila

enum errores {ERR_NOERR=0,ERR_UNKNOWN=-1,ERR_NOMEM=-2,ERR_NOMTASK=-3};

typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef volatile WORD semaforo;
enum bool {FALSE, TRUE};
enum state {RETRASO, EJECUCION, SUSPENDIDO, BLOQUEADO, LISTO, MUERTO};

// Estructura que contiene los registros que se encuentran en la pila
// al llamar una interrupcion.

struct en_pila {
    WORD bp;
    WORD di;
    WORD si;
    WORD ds;
    WORD es;
    WORD dx;
    WORD cx;
    WORD bx;
    WORD ax;
    WORD ip;
    WORD cs;
    WORD flags;
};
struct ret_en_pila {
    en_pila pila;
    WORD ip;
    WORD cs;
    void *param;
};
struct pcbInfo {
  char far *pila;      // puntero al inicio de la pila
  state estado;        // Estado actual del proceso
  DWORD despertador;   // un proceso dormido indica aqui
		       // cuando debe despertarse.
  WORD ss;             // Segmento de pila del proceso
  WORD sp;             // puntero de pila del proceso
};

// Clase base que sirve para el manejo de errores.
class obj {
public:
  errores ERR;            // contiene el nivel de error del proceso
		       // (0 si no hay errores)
  obj() { ERR = ERR_NOERR; }
};
class nodo: public obj {
protected:
  DWORD ID;
  nodo far *next;
public:
  inline void setNext(nodo far *_next) { next=_next; }
  inline nodo far* getNext() { return next; }
  inline DWORD getID() { return ID; }
  inline void setID(DWORD _ID) { ID=_ID; }

  nodo();
};
class pcb: public nodo {
  pcbInfo info;
  DWORD mem_ID;
public:
// metodos de nodo ajustados:
  inline pcb far* getNext() { return (pcb far *) nodo::getNext(); }
// nuevos metodos para pcb:
  inline pcbInfo far* getInfo() { return &info; }
  inline DWORD getMemID() { return mem_ID; }
  inline void setMemID(DWORD ID) { mem_ID = ID; }

  pcb(pcbInfo far *_Info);
  ~pcb();
};
class lista: public obj {
protected:
   nodo far *tope;
   nodo far *cola;
   nodo far *activo;
public:
   void put(nodo far *elemento);
   nodo far* pop(nodo far *elemento);
   inline void setActivo(nodo far *elemento) { activo=elemento; }
   inline nodo far* getActivo() { return activo; }
   inline nodo far* getTope() { return tope; }
   inline nodo far* getCola() { return cola; }
   nodo far* busca(DWORD ID);

   lista();
   ~lista();
};
class procesos: public lista {
public:
// metodos de lista ajustados:
   void put(pcb far *elemento);
   inline pcb far* pop(pcb far *elemento) { return (pcb far *) lista::pop(elemento); }
   inline pcb far* getActivo() { return (pcb far *) lista::getActivo(); }
   inline pcb far* getTope() { return (pcb far *) lista::getTope(); }
   inline pcb far* getCola() { return (pcb far *) lista::getCola(); }
   inline pcb far* busca(DWORD ID) { return (pcb far *) lista::busca(ID); }
// nuevos metodos para procesos:
   DWORD crear( void (far *funcion)(void far *), void far *param );
   DWORD crear_maestro();
};

class mensaje: public nodo {
  void far *datos;
public:
// metodos de nodo ajustados:
   inline mensaje far* getNext() { return (mensaje far *) nodo::getNext(); }
// nuevos metodos para pcb:
   inline void far* getDatos() { return datos; }

   mensaje(void far *_datos);
};
class mensajes: public lista {
public:
// metodos de lista ajustados:
   inline mensaje far* pop(mensaje far *elemento) { return (mensaje far *) lista::pop(elemento); }
   inline mensaje far* getCola() { return (mensaje far *) lista::getCola(); }
   inline mensaje far* getActivo() { return (mensaje far *) lista::getActivo(); }
   inline mensaje far* busca(DWORD ID) { return (mensaje far *) lista::busca(ID); }
// nuevos metodos para procesos:
   WORD getMsgs();
};
class buzon: public nodo {
  mensajes contenido;
public:
// metodos de nodo ajustados:
   inline buzon far* getNext() { return (buzon far *) nodo::getNext(); }
// nuevos metodos para pcb:
   inline mensajes *getContenido() { return &contenido; }
};
class buzones: public lista {
public:
// metodos de lista ajustados:
   inline buzon far* pop(buzon far *elemento) { return (buzon far *) lista::pop(elemento); }
   inline buzon far* busca(DWORD ID) { return (buzon far *) lista::busca(ID); }
// nuevos metodos para procesos:
   void pone(DWORD mailbox, void far *datos);
   void far* saca(DWORD mailbox);
   void far* snoop(DWORD mailbox);
};
extern procesos listos;
extern procesos bloqueados;
extern DWORD CreaProceso(void (far *funcion)(void far *), void far *param);
extern DWORD CreaProceso(void (near *funcion)(void far *), void far *param);
extern int MataProceso(DWORD ID);
extern void multitarea(bool mtask);
extern void up(semaforo far *variable);
extern void down(semaforo far *variable);
extern void send(DWORD buzon, void far *mensaje);
extern void far* receive(DWORD buzon);
extern void far* snoop(DWORD buzon);
extern void Sleep(DWORD milliseconds);
extern DWORD msTimer;
#endif