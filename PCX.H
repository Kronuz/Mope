#ifndef _PCX_H_
#define _PCX_H_
  // estructura que contiene la informacion de cabecera de un PCX:
  struct PCX_header {
    unsigned char manufacturer;
    unsigned char version;
    unsigned char encoding;
    unsigned char bits_por_pixel;
    unsigned int x, y;
    unsigned int ancho, alto;
    unsigned int horz_res;
    unsigned int vert_res;
    unsigned char ega_palette[48];
    unsigned char reservado;
    unsigned char num_color_planos;
    unsigned int bytes_por_linea;
    unsigned int tipo_de_paleta;
    unsigned char padding[58];
  };
  // estructura par guardar un indice de color de la paleta:
  struct RGB {
    unsigned char R;   // color rojo
    unsigned char G;   // color verde
    unsigned char B;   // color azul
  };
  // estructura que guarda los datos de una imagen PCX abierta:
  struct PCX {
    PCX_header cabeza;
    unsigned char __huge *dibujo;
    RGB paleta[256];
  };

void initVideo();
void endVideo();
void actualiza_pantalla();
void Abrir_PCX(char *nombre, PCX *imagen);
void CambiaPaleta(PCX *imagen);
void Dibuja_PCX(PCX *imagen);
void Dibuja_PCX(int xx, int yy, int x1, int y1, int x2, int y2, PCX *imagen);
void DibujaDirecto_PCX(int xx, int yy, PCX *imagen);
#endif