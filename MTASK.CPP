// Este archivo contiene todas las funciones necesarias para
// mantener la multitarea (tiempo compartido) utilizando
// el lenguaje hibrido C/C++
#include "mtask.h"
#include <dos.h>

#define CONTROL_8253 0x43  // Registro de control del chip 8253
#define CONTROL_WORD 0x3c  // Palabra de control para activar la
			   // modalidad 2, con contador binario e
			   // indicando little endian.
#define COUNTER_0    0x40  // Puerto del contador

#define LOW_BYTE(n) (n & 0x00ff)
#define HI_BYTE(n) ((n>>8) & 0x00ff)

// configuracion de la velocidad:
#define QUANTUM 1    // cada cuantos ticks de reloj cambia el contexto.
#define TPS 18       // numero de ticks por segundo deseados (frecuencia)
#define TCF 1.19318  // velocidad del reloj que alimenta al chip 8253 (timer)

DWORD msTimer=0; // Esta variable global lleva el numero de milisegundos
		 // desde el inicio de la multitarea.
procesos listos;
procesos bloqueados;
buzones  mail;
bool forceQUANTUM=FALSE;
pcbInfo far *Info=NULL; // se necesita esta variable que sea global para
			// utilizarla en AsignaCPU(), sino al cambiar SS
			// o SP, si es una variable local ya no tenemos
			// acceso!!
// declaracion de funciones que utilizan el int8
void RotarProceso();
void interrupt AsignaCPU(...);

// Funcion que genera un identificador unico de 16 bits para los procesos
DWORD genID()
{
  static WORD cnt=0; // iniciamos en 1 el contador, porque el 0
  return cnt++;      // es del proceso maestro.
}
// Esta funcion sirve para dormir al proceso por x cantidad de milisegundos
void Sleep(DWORD milliseconds)
{
  if(milliseconds<1000/TPS) return;
  _asm cli;                          // Deshabilitamos las interrupciones
  ASSERT( listos.getCola() );        // cola es la base (el proceso maestro)
  ASSERT( listos.getCola()!=listos.getActivo() );

  // Suspendemos el proceso y establecemos la hora del despertador
  Info->estado=SUSPENDIDO;
  Info->despertador=msTimer+milliseconds;

  // Finalmente llamamos a la interrupcion para que cambie al siguiente
  // proceso listo!
  forceQUANTUM=TRUE;
  AsignaCPU();   // en este momento perdemos el control!
  _asm sti;                          // Habilitamos las interrupciones
}
/////////////////////////////////////////////////////////////////////////
// Funciones que modifican la lista, por lo que se debe tomar extremo
// cuidado al utilizarlas.

/////////////////////////////////////////////////////////////////////////
// La siguiente funcion es la encargada de matar al proceso en ejecucion
void __mata()
{
  ASSERT( listos.getCola() );  // cola es la base (el proceso maestro)
  ASSERT( listos.getCola()!=listos.getActivo() );

  _asm cli;                          // Deshabilitamos las interrupciones
  Info->estado=MUERTO;

  // Finalmente llamamos a la interrupcion para que cambie al siguiente
  // proceso listo!
  forceQUANTUM=TRUE;
  AsignaCPU();   // en este momento perdemos el control!
}

/////////////////////////////////////////////////////////////////////////
// La siguiente funcion pone a dormir al proceso en ejecucion, dandole como
// un identificador, la localidad de memoria apuntada con mem.
// Esta funcion solo es llamada internamente, no debe ser llamada desde
// fuera ya que se asume que para estar dentro de esta funcion, las
// interrupciones han sido desactivadas.
void __sleep(DWORD sleepID)
{
  ASSERT( listos.getCola() );  // cola es la base (el proceso maestro)
  ASSERT( listos.getCola()!=listos.getActivo() );
  // guardamos en mem_ID el identificador de la memoria que se utilizara
  // cuando el proceso este bloqueado como ID, ademas tambien ponemos el
  // estado del proceso como bloqueado, para que en la siguiente entrada
  // a rotaproceso(), el proceso bloqueado sea sacado de la lista de listos
  // y puesto en la lista de bloqueados.
  listos.getActivo()->setMemID( sleepID );
  Info->estado=BLOQUEADO;

  // Finalmente llamamos a la interrupcion para que cambie al siguiente
  // proceso listo!
  forceQUANTUM=TRUE;
  AsignaCPU();   // en este momento perdemos el control!
}
/////////////////////////////////////////////////////////////////////////
// La siguiente funcion despierta al proceso en dormido que concuerde con
// un identificador que es la localidad de memoria apuntada con mem.
// Esta funcion solo es llamada internamente, no debe ser llamada desde
// fuera ya que se asume que para estar dentro de esta funcion, las
// interrupciones han sido desactivadas.
void __wakeup(DWORD sleepID)
{
  pcb far *aux=bloqueados.busca(sleepID); // Buscamos el proceso...
  if(aux) {
    bloqueados.pop(aux);   // Sacamos al proceso de la lista de bloqueados,
    aux->setNext( listos.getCola() );
    listos.put(aux);       // lo agregamos a la lista de listos, y
    pcbInfo *info=aux->getInfo();
    info->estado=LISTO;     // lo hacemos un proceso LISTO para ejecutarse.
    aux->setID( aux->getMemID() );
  }
}
// Funcion que activa un proceso al ponerlo en la lista de procesos.
// Esta funcion regresa el identificador del proceso creado, y regresa
// cero en caso de que exista un error.
////////////////
// Crea procesos tipo lejano (para modelos large, medium y huge)
DWORD CreaProceso(void (far *funcion)(void far *), void far *param)
{
  DWORD ID;
  _asm cli;
  ID=listos.crear(funcion, param);
  _asm sti;
  return ID;
}
////////////////
// Crea procesos tipo cercano (para tiny, small y compact)
// para lograrlo primero convierte el puntero cercano a un
// puntero lejano, usando el CS actual como el segmento del proceso,
// y luego llama a ActivaProceso para procesos lejanos.
DWORD CreaProceso(void (near *funcion)(void far *), void far *param)
{
  void (far *farfuncion)(void far *) =
    ( void (far *)(void far *) ) MK_FP(_CS, funcion);
  DWORD ID;
  _asm cli;
  ID=listos.crear(farfuncion, param);
  _asm sti;
  return ID;
}

void up(semaforo far *variable)
{
  _asm cli;                          // Deshabilitamos las interrupciones
  (*variable)++;
  DWORD tmp=FP_SEG(variable)<<16;   // Obtenemos el identificador de 32 bits
  tmp|=FP_OFF(variable);            // de acuerdo a la direccion del semaforo
  __wakeup(tmp);
  _asm sti;                          // Habilitamos las interrupciones
}
void down(semaforo far *variable)
{
  DWORD tmp=FP_SEG(variable)<<16;   // Obtenemos el identificador de 32 bits
  tmp|=FP_OFF(variable);            // de acuerdo a la direccion del semaforo
  while(TRUE) {
    _asm cli                        // Deshabilitamos las interrupciones
    if(*variable <=0) __sleep(tmp);
    else {
      (*variable)--;
      break;
    }
  }
  _asm sti;                          // Habilitamos las interrupciones
}

void send(DWORD buzon, void far *mensaje)
{
  _asm cli;                          // Deshabilitamos las interrupciones
  mail.pone(buzon, mensaje);
  _asm sti;                          // Habilitamos las interrupciones
}
void far* receive(DWORD buzon)
{
  _asm cli;                          // Deshabilitamos las interrupciones
  void far *respuesta=mail.saca(buzon);
  _asm sti;                          // Habilitamos las interrupciones
  return respuesta;
}
void far* snoop(DWORD buzon)
{
  _asm cli;                          // Deshabilitamos las interrupciones
  void far *respuesta=mail.snoop(buzon);
  _asm sti;                          // Habilitamos las interrupciones
  return respuesta;
}

/////////////////////////////////////////////////////////////////////////
// Funciones dedicadas al maneo del reloj y a la rotacion de la lista de listos.
/////////////////////////////////////////////////////////////////////////
// funcion que rota el proceso actual, y pone en ejecucion el siguiente proceso
// apuntado por el puntero next, de la lista de listos circular.
void RotarProceso()
{
  pcb far *ejecucion=listos.getActivo();
  pcb far *aux=ejecucion->getNext();
  ASSERT( ejecucion );   // debe estar al menos el proceso maestro.
  if(Info->estado==EJECUCION) {	 // Ponemos el proceso actual en
    Info->estado=LISTO;          // estado de LISTO (para la proxima)
  } else if(Info->estado==BLOQUEADO) {
    // Asumimos que el proceso a ser bloqueado NO es el proceso maestro.
    ASSERT( listos.getActivo() != listos.getCola() );
    // Si el proceso actual esta siendo bloqueado
    // sacamos al proceso activo de la lista de procesos listos, y lo
    // metemos en la lista de procesos bloqueados.
    listos.pop(ejecucion);
    ejecucion->setNext(NULL);   // La lista de bloqueados no es circular.
    bloqueados.put(ejecucion);
    // ponemos como identificador de busqueda en el proceso bloqueado, a
    // la zona de la memoria o buzon que lo bloqueo. (viene en mem_ID)
    DWORD ID=ejecucion->getID();
    ejecucion->setID( ejecucion->getMemID() );
    ejecucion->setMemID( ID );
  } else if(Info->estado==MUERTO) {
    // Asumimos que el proceso a matar NO es el proceso maestro.
    ASSERT( listos.getActivo() != listos.getCola() );
    // Si el proceso actual ha muerto sacamos al proceso activo
    // de la lista de procesos listos, y lo eliminamos.
    listos.pop(ejecucion);
    delete ejecucion;
  }
  // Buscamos el siguiente proceso listo para ejecutarse:
  while(TRUE) {                         // siempre debe haber un proceso
    Info=aux->getInfo();                // listo para ejecutarse, por lo
					// menos el principal.
    if(Info->estado == SUSPENDIDO) {    // si el proceso esta en dormido
      if(msTimer > Info->despertador) { // checamos si es hora de despertar
	 Info->estado=LISTO;
	 break;
      }
    } else if(Info->estado == LISTO) break;
    aux=aux->getNext();              // menos el actual.
  }
  listos.setActivo(aux);

  // Cambiamos el estado del proceso que quedo activo (en ejecucion) al final.
  Info->estado=EJECUCION;
}
void interrupt ( *oldint8)(...);
void interrupt AsignaCPU(...)
{
  volatile static ticks=0;       // Variable estatica para mantener
				 // el reloj ajustado.
  volatile static clock=0;       // Variable estatica para checar quantum
				 // para que el sistema haga lo que
				 // tiene que hacer (como actualizar
				 // el reloj, etc.)
  if(forceQUANTUM==TRUE) {
    forceQUANTUM=FALSE;
    clock=QUANTUM;
  } else {
    if(ticks++==0)
      oldint8();               // Si es hora, llamamos a la INT 8 original,
    if(ticks==TPS/18) ticks=0; // se debe llamar una vez cada 1/18 seg.
    msTimer+=1000/TPS;
  }

  ASSERT(Info!=NULL);
  if(++clock>=QUANTUM) { // Entramos si es un Quantum
    clock=0;                           // (o es una entrada forzada)

    // guardamos contexto (ss y sp) del proceso en ejecucion:
    Info->ss=_SS;                       // Guardamos el puntero de pila y el
    Info->sp=_SP;                       // segmento de pila del proceso que
					// sale.
					//
    RotarProceso();                     // Vemos que proceso va a entrar
					// para el siguiente IRET
					//
    _SS=Info->ss;                       // Activamos el segmento de pila
    _SP=Info->sp;                       // y el puntero de pila del nuevo
					// proceso (cambio de contexto.)
  }
} // IRET
void int8speed(int freq)
{
  unsigned int contador = 0xffff;
  if(freq!=18) { // se desea cambiar la velocidad, no resetearla:
    contador=(TCF*1000000L)/freq; // calculamos el nuevo contador
  }
  // enviamos la palabra de control al chip del timer (8253)
  outportb(CONTROL_8253, CONTROL_WORD);
  // Ahora escribimos el byte bajo de la nueva velocidad:
  outportb(COUNTER_0, LOW_BYTE(contador));
  // y el byte alto:
  outportb(COUNTER_0, HI_BYTE(contador));
}
/////////////////////////////////////////////////////////////////////////
// Funcion que cuelga y descuelga el vector de interrupciones.
/////////////////////////////////////////////////////////////////////////
void multitarea(bool mtask)
{
  _asm cli;                         // Deshabilitamos las interrupciones
  static bool iniciada=FALSE;      //
  if(mtask==TRUE) {                // Si se quiere iniciar la multitarea:
    if(iniciada==FALSE) {          // Checamos que no este iniciada ya.
      if(!Info)                    // Si no se ha inicializado el proceso
	listos.crear_maestro();    // maestro entonces lo inicializamos.
      int8speed(TPS);              // aumentamos la frecuencia con la que
				   // es llamada la INT 8 (ticks/segundo)
      oldint8=_dos_getvect(8);     // Obtenemos el respaldo a la INT 8
      _dos_setvect(8,AsignaCPU);   // original, y colgamos la nuestra.
      iniciada=TRUE;               // Indicamos que se ha iniciado
    }                              //
  }                                //
  else {                           // Se se quiere terminar la multitarea:
    if(iniciada==TRUE)             // Checamos que realmente este activa.
      _dos_setvect(8,oldint8);     // Recuperamos la direccion de la INT 8
      int8speed(18);               // Reseteamos la velocidad de la INT 8
  }                                // original que respaldamos arriba.
  _asm sti;                         // Habilitamos las interrupciones
}
////////////////////////////////////////////////////////////////////////////
// TODO SOBRE CLASS NODO:
////////////////////////////////////////////////////////////////////////////
// Constructor de un nodo.
nodo::nodo(): obj()
{
  ID=genID();                      // Al crear un nuevo nodo para una lista,
                                   // se genera un ID con genID() para este
  next=NULL;                       // nodo, y se inicializa en nulo su
				   // puntero al (no existente) siguiente nodo
}
////////////////////////////////////////////////////////////////////////////
// TODO SOBRE CLASS LISTA:
////////////////////////////////////////////////////////////////////////////
// Constructor de la lista.
lista::lista(): obj()
{
  tope=NULL;                       // Inicializamos todos los punteros a nulo
  cola=NULL;                       //
  activo=NULL;                     //
}
// Destructor de la lista, elimina todos los elementos que esten contenidos
// en la lista (ya sea que se trate de una lista clasica o una circular)
lista::~lista()
{
  nodo far *aux=NULL;
  nodo far *inicial=cola;
  while(cola&&aux!=inicial) {      // Se utiliza la comparacion de si
				   // existe cola para listas no circulares
				   // y la comparacion aux!=inicial para
				   // listas circulares (si ya dio la vuelta)
    aux=cola->getNext();           // respaldamos el puntero al siguiente nodo,
    delete cola;                   // borramos el nodo actual e igualamos
    cola=aux;                      // el nuevo nodo actual con el respaldo.
  }                                // borramos hasta que se acabe la lista
}
void lista::put(nodo far *elemento)
{
  ASSERT(elemento);
  ASSERT(ERR==ERR_NOERR);
  if(tope) tope->setNext(elemento);
  tope=elemento;
  if(cola==NULL) cola=tope;
  if(activo==NULL) activo=tope;
}
////////////////////////////////////////////////////////////////////////////
// Extraemos (sin borrar) al elemento especificado de la lista.
// Esta funcion asume que se han desactivado las interrupciones para
// su correcto funcionamiento!
nodo far* lista::pop(nodo far *elemento)
{
  ASSERT(elemento);
  ASSERT(ERR==ERR_NOERR);
  nodo far *aux=cola;
  nodo far *trueaux=cola;
  nodo far *bef=NULL;
  while(aux) {
    if(aux==elemento) break;    // Buscamos al proceso deseado a sacar
    bef=aux;
    aux=aux->getNext();
    trueaux=aux;
    if(aux==cola) aux=NULL;
  }
  // ya que encontramos el proceso, hacemos un poco de logica...
  // y terminamos ajustando la lista (simple o circular) ahi esta lo complejo :)
  if(bef&&trueaux) bef->setNext( trueaux->getNext() ); // Sacamos de la lista al proceso
  if(bef) { if(bef->getNext()==NULL||bef->getNext()==cola) tope=bef; }
  else if(aux) {
    if(tope->getNext()==cola) tope->setNext( aux->getNext() );
    cola=aux->getNext();
  }
  else cola=NULL;
  if(cola==NULL) {
    tope=NULL;
    activo=NULL;
  }
  // Regresamos el puntero del elemento que sacamos.
  return aux;
}
nodo far* lista::busca(DWORD ID)
{
  ASSERT(ERR==ERR_NOERR);
  nodo far *aux=cola;
  while(aux) {
    if(aux->getID()==ID) break;
    aux=aux->getNext();
    if(aux==cola) aux=NULL;  // no se encotro (era lista circular)
  }
  return aux;
}
////////////////////////////////////////////////////////////////////////////
// TODO SOBRE CLASS PROCESOS:
////////////////////////////////////////////////////////////////////////////
void procesos::put(pcb far *elemento)
{
  ASSERT(ERR==ERR_NOERR);
  lista::put(elemento);
  pcbInfo *info=elemento->getInfo();
  info->estado=LISTO;
}
// creador de un proceso a partir de una funcion. Tambien reserva
// memoria para la pila del proceso y se acomodan los valores correspondientes
// para inicializar la misma. Se le asigna un identificador unico al proceso.
DWORD procesos::crear(void (far *funcion)(void far *), void far *param)
{
  ASSERT(ERR==ERR_NOERR);
  pcbInfo info;
  if(cola==NULL) return(ERR=ERR_NOMTASK); // para crear un nuevo proceso, ya
					  // debe existir un proceso maestro

  info.pila=new char[STACK_SIZE];
  if(!info.pila) return(ERR=ERR_NOMEM);
  info.ss=FP_SEG(info.pila); // El segmento de pila del proceso es el mismo donde
			      // se encuentra 'pila' que es el de datos.

  // ret_en_pila contiene la informacion necesaria para hacer el cambio
  // de contexto, pero tambien, antes, contiene la direccion re retorno
  // de la funcion (la direccion de retorno es una funcion que solamente
  // saca de la lista de ejecucion al proceso y libera su pila, para
  // entonces matarlo.) Adicionalmente, ret_en_pila, contiene el valor
  // del parametro pasado al crear el proceso (para que la funcion tenga
  // acceso a este.)
  info.sp=(WORD) ( FP_OFF(info.pila)+STACK_SIZE-sizeof(ret_en_pila) );
  // Buscamos el lugar de los registros:
  ret_en_pila far *aux=(ret_en_pila far*)MK_FP(info.ss,info.sp);
  // Inicializamos la pila del proceso:

  aux->pila.bp=                        //  + ------- <-tope de la pila
    (WORD)(info.pila+STACK_SIZE-(sizeof(ret_en_pila)-sizeof(en_pila)));
  aux->pila.di=_DI;                    //   |
  aux->pila.si=_SI;                    //   |  [Variables locales]
  aux->pila.ds=_DS;                    //   |
  aux->pila.es=_ES;                    //   |
  aux->pila.dx=_DX;                    //   + -------
  aux->pila.cx=_CX;                    //   |  [registros del ret de int8]
  aux->pila.bx=_BX;                    //   + -------
  aux->pila.ax=_AX;                    //   |  [pila vacia]
  aux->pila.ip=(WORD)FP_OFF(funcion);  //   + ------- <-pila
  aux->pila.cs=(WORD)FP_SEG(funcion);  //   |
  aux->pila.flags=_FLAGS|0x0200;       //   + ------- <-DS
  aux->ip=(WORD)FP_OFF(__mata);
  aux->cs=(WORD)FP_SEG(__mata);
  aux->param=param;

  info.estado=LISTO;
  pcb far *tmp=new pcb(&info);
  if(!tmp) {
    delete []info.pila;
    return(ERR=ERR_NOMEM);
  }
  tmp->setNext(cola);        // cuando se genere un nuevo proceso, su puntero al
			     // siguiente elemento debe ser el proceso maestro,
			     // para hacer una lista circular.
  put(tmp);                  // Lo agregamos a la lista.
  return tmp->getID();
}
// creador del proceso maestro. No se reserva memoria
// para la pila, ya que se usa la pila actual.
// Se le asigna un identificador unico al proceso=0.
// destructor del proceso, elimina la pila en caso de que exista una,
// siempre existe una pila exceptuando el proceso maestro, para el que no
// fue necesaria una nueva pila.
DWORD procesos::crear_maestro()
{
  ASSERT(ERR==ERR_NOERR);
  pcbInfo info;
  ASSERT(cola==NULL); //no se pueden crear dos procesos maestros.
  info.estado=EJECUCION;// El proceso maestro esta en ejecucion ahora.
  info.pila=NULL;       // Al proceso maestro no se le asigna una pila, porque
  info.ss=_SS;          // ya tiene una, solamente se guarda su segmento y
  info.sp=_SP;          // su puntero (realmente no es necesario)
			 // Aqui no se inicializa la pila como en los procesos
			 // porque esta es inicializada cuando se llama la
			 // interrupcion.
  pcb far *tmp=new pcb(&info);
  if(!tmp) return(ERR=ERR_NOMEM);
  tmp->setNext(tmp);    // cuando se genere el proceso maestro, su puntero next
			// es el mismo, ya que es el unico proceso existente.
			// este constructor no debe ser llamado por el usuario,
			// y cualquier llamada a este constructor despues de
			// haber generado al proceso maestro, resultara en
			// una falla de asercion.
  put(tmp);             // Lo agregamos a la lista.
  Info=listos.getActivo()->getInfo(); // Inicializamos Info
  return 0;
}

////////////////////////////////////////////////////////////////////////////
// TODO SOBRE CLASS PCB:
////////////////////////////////////////////////////////////////////////////
pcb::pcb(pcbInfo far *_Info): nodo()
{
  info=*_Info;
}
pcb::~pcb()
{
  delete []info.pila;  // borramos la pila del proceso
}
////////////////////////////////////////////////////////////////////////////
// TODO SOBRE CLASS MENSAJES y MENSAJE:
////////////////////////////////////////////////////////////////////////////
mensaje::mensaje(void far *_datos)
{
  datos=_datos;
}
WORD mensajes::getMsgs()
{
  ASSERT(ERR==ERR_NOERR);
  WORD msgs=0;
  mensaje far *aux=(mensaje far*)cola;
  while(aux) {                    // Para cada mensaje en la lista
    msgs++;                       // incrementamos un contador para
    aux=aux->getNext();           // saber cuantos mensajes hay.
  }
  return msgs;
}

////////////////////////////////////////////////////////////////////////////
// TODO SOBRE CLASS BUZONES y BUZON:
////////////////////////////////////////////////////////////////////////////
// El administrador de buzones recibe un mensaje y lo coloca en su buzon
// correspondiente.
// Las interrupciones deben venir desactivadas.
void buzones::pone(DWORD mailbox, void far *datos)
{
  ASSERT(ERR==ERR_NOERR);
  mensaje *maux=new mensaje(datos);      // creamos un nuevo mensaje.
  if(!maux) {
    ERR=ERR_NOMEM;
    return;
  }
  buzon *aux=busca(mailbox);
  if(!aux) {                      // Aun no existe el buzon, hay que crearlo.
     aux=new buzon;               // reservamos un nuevo buzon.
     if(aux) {
       put(aux);                  // lo ponemos en la lista simple
       aux->setID(mailbox);       // y le asignamos un ID para el buzon
     }
  }
  if(aux) {                         // Ya existe el buzon destino.
    if(aux->getContenido()->getMsgs() < MAXMSG ) { // buzon lleno?
      aux->getContenido()->put(maux); // no, ponemos el mensaje en la lista
				      // dentro del buzon correspondiente.
    }
    else {                          // El buzon si esta lleno, no se agrega
      delete aux;                   // ningun mensaje.
      aux=NULL;
    }
  }
  if(!aux) {
    ERR=ERR_NOMEM;
    delete maux;                    // no se pudo crear el buzon.
    return;                         // no despierta a nadie y regresa!
  }
  __wakeup(mailbox);                // En caso de que exista un proceso bloqueado
				    // en espera de este buzon, lo despertamos.
}
// Las interrupciones deben venir desactivadas.
void far* buzones::saca(DWORD mailbox)
{
  ASSERT(ERR==ERR_NOERR);
  buzon *aux;                         // Variables auxiliares.
  mensaje *maux;                      //
  void far *respuesta;                    // Aqui ponemos el resultado
  while(1) {
    while(1) {
      aux=busca(mailbox);             // Buscamos el buzon, pero si
      if(!aux) __sleep(mailbox);      // no existe,
      else break;                     // esperamos a que exista.
    }
    maux=aux->getContenido()->getCola(); // Esperamoas a que tenga mensajes
    if(!maux) __sleep(mailbox);       // despues del sleep vienen desactivadas
    else break;                       // las interrupciones.
  }                                   // Esperamos a que tenga mensajes
  respuesta=maux->getDatos();         // Obtenemos el dato del mensaje.
  aux->getContenido()->pop(maux);     // Sacamos de la lista de mensajes al
  delete maux;                        // mensaje, y lo borramos.
  if( aux->getContenido()->getCola()==0 ) { // si ya no hay mas mensajes en el
    pop(aux);                         // buzon entonces lo sacamos de la lista
    delete aux;                       // de buzones y lo borramos.
  }
  return respuesta;
}
// Las interrupciones deben venir desactivadas.
void far* buzones::snoop(DWORD mailbox)
{
  ASSERT(ERR==ERR_NOERR);
  buzon *aux;                         // Variables auxiliares.
  mensaje *maux;                      //
  void far *respuesta=NULL;               // Aqui ponemos el resultado

  aux=busca(mailbox);
  if(aux) {
    maux=aux->getContenido()->getActivo();
    if(maux) {
      respuesta=maux->getDatos();         // Obtenemos el dato del mensaje.
    }
    maux=maux->getNext();
    if(!maux) maux=aux->getContenido()->getCola();
    aux->getContenido()->setActivo(maux);
  }
  return respuesta;
}
////////////////////////////////////////////////////////////////////////////



