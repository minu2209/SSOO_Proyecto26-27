/*
 * simul_ext.c - Simulador de un sistema de ficheros tipo ext simplificado
 * Sistemas Operativos 2026-2027
 * Autores: Guillermo Muñoz y Miguel Peñaranda
 *
 * Estructura de particion.bin (100 bloques de 512 bytes):
 *   bloque 0     -> superbloque
 *   bloque 1     -> bytemaps de bloques e inodos
 *   bloque 2     -> lista de inodos
 *   bloque 3     -> directorio
 *   bloques 4-99 -> datos
 *
 * Compilar: gcc -Wall -o simul_ext simul_ext.c
 */

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100
#define BLOQUES_A_MOSTRAR 25        // bytemaps solo muestra los 25 primeros bloques
#define SEPARADORES " \t\r\n"       // lo que separa orden y argumentos

/* Lectura de comandos */
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);

/* Comandos de consulta */
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup);
void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps);
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos);
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombre);
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre);

/* Comandos que modifican la particion */
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombreantiguo, char *nombrenuevo);
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre, FILE *fich);
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich);

/* Escritura en particion.bin */
void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich);
void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich);
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich);
void GrabarDatos(EXT_DATOS *memdatos, FILE *fich);


/* =============================================================== */
/*   Programa principal                                            */
/* =============================================================== */

int main()
{
    char comando[LONGITUD_COMANDO];
    char orden[LONGITUD_COMANDO];
    char argumento1[LONGITUD_COMANDO];
    char argumento2[LONGITUD_COMANDO];

    EXT_SIMPLE_SUPERBLOCK ext_superblock;
    EXT_BYTE_MAPS ext_bytemaps;
    EXT_BLQ_INODOS ext_blq_inodos;
    EXT_ENTRADA_DIR directorio[MAX_FICHEROS];
    EXT_DATOS memdatos[MAX_BLOQUES_DATOS];
    EXT_DATOS datosfich[MAX_BLOQUES_PARTICION];
    int error;          // 0 si el ultimo comando ha ido bien
    int grabardatos;    // 1 si hay que guardar tambien los bloques de datos
    int c;
    FILE *fent;

    // Lectura de la particion completa de una sola vez
    fent = fopen("particion.bin", "r+b");
    if (fent == NULL) {
        printf("ERROR: no se ha podido abrir particion.bin\n");
        return 1;
    }
    if (fread(datosfich, SIZE_BLOQUE, MAX_BLOQUES_PARTICION, fent) != MAX_BLOQUES_PARTICION) {
        printf("ERROR: particion.bin no tiene los %d bloques esperados\n", MAX_BLOQUES_PARTICION);
        fclose(fent);
        return 1;
    }

    // Reparto de cada bloque en su estructura
    memcpy(&ext_superblock, &datosfich[0], SIZE_BLOQUE);
    memcpy(&ext_bytemaps, &datosfich[1], SIZE_BLOQUE);
    memcpy(&ext_blq_inodos, &datosfich[2], SIZE_BLOQUE);
    memcpy(directorio, &datosfich[3], sizeof(directorio));  // 20 entradas, no llenan el bloque
    memcpy(memdatos, &datosfich[PRIM_BLOQUE_DATOS], MAX_BLOQUES_DATOS * SIZE_BLOQUE);

    // Bucle de tratamiento de comandos
    for (;;) {
        do {
            printf(">> ");
            fflush(stdout);
            if (fgets(comando, LONGITUD_COMANDO, stdin) == NULL) {
                // fin de la entrada (Ctrl+D): se sale guardando
                printf("\n");
                strcpy(comando, "salir");
            }
            else if (strchr(comando, '\n') == NULL && !feof(stdin)) {
                // linea demasiado larga: se descarta entera
                while ((c = getchar()) != '\n' && c != EOF)
                    ;
                printf("ERROR: comando demasiado largo\n");
                comando[0] = '\0';
            }
        } while (ComprobarComando(comando, orden, argumento1, argumento2) != 0);

        error = 0;
        grabardatos = 0;

        // Comandos que solo consultan: no hay que guardar nada
        if (strcmp(orden, "info") == 0) {
            LeeSuperBloque(&ext_superblock);
            continue;
        }
        if (strcmp(orden, "bytemaps") == 0) {
            Printbytemaps(&ext_bytemaps);
            continue;
        }
        if (strcmp(orden, "dir") == 0) {
            Directorio(directorio, &ext_blq_inodos);
            continue;
        }
        if (strcmp(orden, "imprimir") == 0) {
            Imprimir(directorio, &ext_blq_inodos, memdatos, argumento1);
            continue;
        }

        // Comandos que modifican la particion
        if (strcmp(orden, "rename") == 0) {
            error = Renombrar(directorio, &ext_blq_inodos, argumento1, argumento2);
        }
        else if (strcmp(orden, "remove") == 0) {
            error = Borrar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                           argumento1, fent);
        }
        else if (strcmp(orden, "copy") == 0) {
            error = Copiar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                           memdatos, argumento1, argumento2, fent);
            grabardatos = (error == 0);   // solo copy cambia los bloques de datos
        }

        // Si el comando ha ido bien se guardan los metadatos en el fichero
        if (error == 0) {
            Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
            GrabarByteMaps(&ext_bytemaps, fent);
            GrabarSuperBloque(&ext_superblock, fent);
            if (grabardatos)
                GrabarDatos(memdatos, fent);
        }

        // salir: ya estan los metadatos, faltan los datos y cerrar
        if (strcmp(orden, "salir") == 0) {
            GrabarDatos(memdatos, fent);
            fclose(fent);
            return 0;
        }
    }
}


/* =============================================================== */
/*   Lectura de comandos                                           */
/* =============================================================== */

/*
 * Separa la linea en orden y argumentos, y comprueba que el comando
 * existe y lleva los argumentos que le tocan.
 * Devuelve 0 si es correcto y 1 si no (el main vuelve a pedirlo).
 */
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2)
{
    char copia[LONGITUD_COMANDO];   // strtok modifica la cadena, usamos una copia
    char *token;
    int nargs = 0;
    int esperados;
    int i;

    orden[0] = '\0';
    argumento1[0] = '\0';
    argumento2[0] = '\0';

    strncpy(copia, strcomando, LONGITUD_COMANDO - 1);
    copia[LONGITUD_COMANDO - 1] = '\0';

    // Orden en minusculas ("Copy" vale igual que "copy")
    token = strtok(copia, SEPARADORES);
    if (token == NULL)
        return 1;                   // linea vacia: se vuelve a pedir sin error
    for (i = 0; token[i] != '\0'; i++)
        orden[i] = tolower((unsigned char) token[i]);
    orden[i] = '\0';

    // Argumentos (los nombres de fichero si distinguen mayusculas)
    while ((token = strtok(NULL, SEPARADORES)) != NULL) {
        if (nargs == 0)
            strcpy(argumento1, token);
        else if (nargs == 1)
            strcpy(argumento2, token);
        nargs++;
    }

    // Argumentos que necesita cada comando
    if (strcmp(orden, "info") == 0 || strcmp(orden, "bytemaps") == 0 ||
        strcmp(orden, "dir") == 0 || strcmp(orden, "salir") == 0)
        esperados = 0;
    else if (strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0)
        esperados = 1;
    else if (strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0)
        esperados = 2;
    else {
        printf("ERROR: Comando ilegal [bytemaps,copy,dir,info,imprimir,rename,remove,salir]\n");
        return 1;
    }

    if (nargs != esperados) {
        if (esperados == 0)
            printf("ERROR: %s no lleva argumentos\n", orden);
        else if (esperados == 1)
            printf("ERROR: uso -> %s <fichero>\n", orden);
        else
            printf("ERROR: uso -> %s <origen> <destino>\n", orden);
        return 1;
    }

    // En el directorio caben LEN_NFICH-1 caracteres mas el '\0'
    if (strlen(argumento1) >= LEN_NFICH || strlen(argumento2) >= LEN_NFICH) {
        printf("ERROR: nombre demasiado largo (max %d caracteres)\n", LEN_NFICH - 1);
        return 1;
    }
    return 0;
}


/* =============================================================== */
/*   Comandos de consulta: info, bytemaps, dir e imprimir          */
/* =============================================================== */

// info: muestra los datos del superbloque
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup)
{
    printf("Bloque %u Bytes\n", psup->s_block_size);
    printf("inodos particion = %u\n", psup->s_inodes_count);
    printf("inodos libres = %u\n", psup->s_free_inodes_count);
    printf("Bloques particion = %u\n", psup->s_blocks_count);
    printf("Bloques libres = %u\n", psup->s_free_blocks_count);
    printf("Primer bloque de datos = %u\n", psup->s_first_data_block);
}

// bytemaps: todo el de inodos y los 25 primeros bloques (1 ocupado, 0 libre)
void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps)
{
    int i;

    printf("Inodos :");
    for (i = 0; i < MAX_INODOS; i++)
        printf("%d ", ext_bytemaps->bmap_inodos[i]);
    printf("\n");

    printf("Bloques [0-%d] :", BLOQUES_A_MOSTRAR);
    for (i = 0; i < BLOQUES_A_MOSTRAR; i++)
        printf("%d ", ext_bytemaps->bmap_bloques[i]);
    printf("\n");
}

// dir: nombre, tamaño, inodo y bloques de cada fichero (sin la entrada '.')
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos)
{
    EXT_SIMPLE_INODE *ino;
    int i, j;

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO)
            continue;               // entrada vacia

        ino = &inodos->blq_inodos[directorio[i].dir_inodo];
        printf("%-16s tamaño:%-8u inodo:%u bloques:",
               directorio[i].dir_nfich, ino->size_fichero, directorio[i].dir_inodo);
        for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
            if (ino->i_nbloque[j] != NULL_BLOQUE)
                printf(" %u", ino->i_nbloque[j]);
        printf("\n");
    }
}

// Devuelve la posicion del fichero en el directorio, o -1 si no existe
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre)
{
    int i;

    (void) inodos;                  // no hace falta, viene en el esqueleto
    for (i = 1; i < MAX_FICHEROS; i++)      // la entrada 0 es '.'
        if (directorio[i].dir_inodo != NULL_INODO &&
            strcmp(directorio[i].dir_nfich, nombre) == 0)
            return i;
    return -1;
}

// imprimir: junta los bloques en el orden del inodo y los saca como texto
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre)
{
    unsigned char texto[MAX_NUMS_BLOQUE_INODO * SIZE_BLOQUE + 1];  // 7 bloques + '\0'
    EXT_SIMPLE_INODE *ino;
    unsigned short nb;
    unsigned int tam;
    int pos, j, copiados = 0;

    pos = BuscaFich(directorio, inodos, nombre);
    if (pos == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }
    ino = &inodos->blq_inodos[directorio[pos].dir_inodo];

    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        nb = ino->i_nbloque[j];
        if (nb < PRIM_BLOQUE_DATOS || nb >= MAX_BLOQUES_PARTICION)
            break;                  // FFFFH (fin de la lista) o numero no valido
        // memdatos[0] es el bloque 4 de la particion
        memcpy(&texto[copiados * SIZE_BLOQUE], memdatos[nb - PRIM_BLOQUE_DATOS].dato, SIZE_BLOQUE);
        copiados++;
    }

    // Se corta en el tamaño real: el resto del ultimo bloque no es del fichero
    tam = ino->size_fichero;
    if (tam > (unsigned int) (copiados * SIZE_BLOQUE))
        tam = copiados * SIZE_BLOQUE;
    texto[tam] = '\0';

    puts((char *) texto);
    return 0;
}


/* =============================================================== */
/*   Comandos que modifican la particion: rename, remove y copy    */
/* =============================================================== */

// rename: solo cambia el nombre en el directorio (inodo y bloques no cambian)
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombreantiguo, char *nombrenuevo)
{
    int pos;

    pos = BuscaFich(directorio, inodos, nombreantiguo);
    if (pos == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombreantiguo);
        return -1;
    }
    if (BuscaFich(directorio, inodos, nombrenuevo) != -1) {
        printf("ERROR: El fichero %s ya existe\n", nombrenuevo);
        return -1;
    }

    memset(directorio[pos].dir_nfich, 0, LEN_NFICH);
    strncpy(directorio[pos].dir_nfich, nombrenuevo, LEN_NFICH - 1);
    return 0;
}

// remove: libera bloques, inodo y entrada del directorio (los datos no se borran)
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre, FILE *fich)
{
    EXT_SIMPLE_INODE *ino;
    unsigned short ninodo, nb;
    int pos, j;

    (void) fich;                    // se graba desde el main
    pos = BuscaFich(directorio, inodos, nombre);
    if (pos == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }
    ninodo = directorio[pos].dir_inodo;
    ino = &inodos->blq_inodos[ninodo];

    // 1. Bloques libres en el bytemap y punteros del inodo a FFFFH
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        nb = ino->i_nbloque[j];
        if (nb != NULL_BLOQUE && nb < MAX_BLOQUES_PARTICION &&
            ext_bytemaps->bmap_bloques[nb] == 1) {
            ext_bytemaps->bmap_bloques[nb] = 0;
            ext_superblock->s_free_blocks_count++;
        }
        ino->i_nbloque[j] = NULL_BLOQUE;
    }

    // 2. Inodo libre y con tamaño 0
    ino->size_fichero = 0;
    if (ext_bytemaps->bmap_inodos[ninodo] == 1) {
        ext_bytemaps->bmap_inodos[ninodo] = 0;
        ext_superblock->s_free_inodes_count++;
    }

    // 3. Entrada del directorio vacia: nombre "" e inodo FFFFH
    memset(directorio[pos].dir_nfich, 0, LEN_NFICH);
    directorio[pos].dir_inodo = NULL_INODO;
    return 0;
}

// copy: crea un fichero nuevo con su propio inodo y una copia de cada bloque
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino, FILE *fich)
{
    EXT_SIMPLE_INODE *orig, *dest;
    unsigned short nb;
    int pos_orig, pos_dest, ninodo, b, j, nbloques, nlibres;

    (void) fich;                    // se graba desde el main
    pos_orig = BuscaFich(directorio, inodos, nombreorigen);
    if (pos_orig == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombreorigen);
        return -1;
    }
    if (BuscaFich(directorio, inodos, nombredestino) != -1) {
        printf("ERROR: El fichero %s ya existe\n", nombredestino);
        return -1;
    }
    orig = &inodos->blq_inodos[directorio[pos_orig].dir_inodo];

    // Antes de tocar nada se comprueba que hay sitio para todo,
    // asi un error no deja la particion a medias

    // Primera entrada libre del directorio
    pos_dest = -1;
    for (j = 1; j < MAX_FICHEROS && pos_dest == -1; j++)
        if (directorio[j].dir_inodo == NULL_INODO)
            pos_dest = j;
    if (pos_dest == -1) {
        printf("ERROR: no queda sitio en el directorio\n");
        return -1;
    }

    // Primer inodo libre (0, 1 y 2 estan reservados)
    ninodo = -1;
    for (j = 3; j < MAX_INODOS && ninodo == -1; j++)
        if (ext_bytemaps->bmap_inodos[j] == 0)
            ninodo = j;
    if (ninodo == -1) {
        printf("ERROR: no quedan inodos libres\n");
        return -1;
    }

    // Bloques que ocupa el origen y bloques de datos libres
    nbloques = 0;
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
        if (orig->i_nbloque[j] >= PRIM_BLOQUE_DATOS && orig->i_nbloque[j] < MAX_BLOQUES_PARTICION)
            nbloques++;
    nlibres = 0;
    for (b = PRIM_BLOQUE_DATOS; b < MAX_BLOQUES_PARTICION; b++)
        if (ext_bytemaps->bmap_bloques[b] == 0)
            nlibres++;
    if (nbloques > nlibres) {
        printf("ERROR: no hay bloques libres suficientes\n");
        return -1;
    }

    // Se ocupa el inodo nuevo con el tamaño del origen
    ext_bytemaps->bmap_inodos[ninodo] = 1;
    ext_superblock->s_free_inodes_count--;
    dest = &inodos->blq_inodos[ninodo];
    dest->size_fichero = orig->size_fichero;
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
        dest->i_nbloque[j] = NULL_BLOQUE;

    // Cada bloque del origen se copia en el primer bloque libre
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        nb = orig->i_nbloque[j];
        if (nb < PRIM_BLOQUE_DATOS || nb >= MAX_BLOQUES_PARTICION)
            continue;               // FFFFH: posicion sin bloque

        b = PRIM_BLOQUE_DATOS;
        while (ext_bytemaps->bmap_bloques[b] != 0)
            b++;                    // seguro que hay uno: se ha comprobado antes

        ext_bytemaps->bmap_bloques[b] = 1;
        ext_superblock->s_free_blocks_count--;
        dest->i_nbloque[j] = b;
        memcpy(memdatos[b - PRIM_BLOQUE_DATOS].dato,
               memdatos[nb - PRIM_BLOQUE_DATOS].dato, SIZE_BLOQUE);
    }

    // Entrada nueva en el directorio
    memset(directorio[pos_dest].dir_nfich, 0, LEN_NFICH);
    strncpy(directorio[pos_dest].dir_nfich, nombredestino, LEN_NFICH - 1);
    directorio[pos_dest].dir_inodo = ninodo;
    return 0;
}


/* =============================================================== */
/*   Escritura de la memoria en particion.bin                      */
/* =============================================================== */

// Bloque 0: superbloque
void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich)
{
    fseek(fich, 0, SEEK_SET);
    fwrite(ext_superblock, SIZE_BLOQUE, 1, fich);
    fflush(fich);
}

// Bloque 1: bytemaps de bloques e inodos
void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich)
{
    fseek(fich, SIZE_BLOQUE * 1, SEEK_SET);
    fwrite(ext_bytemaps, SIZE_BLOQUE, 1, fich);
    fflush(fich);
}

// Bloque 2: lista de inodos. Bloque 3: directorio (rellenado a 0 hasta 512 bytes)
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich)
{
    unsigned char bloque[SIZE_BLOQUE];

    fseek(fich, SIZE_BLOQUE * 2, SEEK_SET);
    fwrite(inodos, SIZE_BLOQUE, 1, fich);

    memset(bloque, 0, SIZE_BLOQUE);
    memcpy(bloque, directorio, MAX_FICHEROS * sizeof(EXT_ENTRADA_DIR));
    fseek(fich, SIZE_BLOQUE * 3, SEEK_SET);
    fwrite(bloque, SIZE_BLOQUE, 1, fich);
    fflush(fich);
}

// Bloques 4 a 99: datos
void GrabarDatos(EXT_DATOS *memdatos, FILE *fich)
{
    fseek(fich, SIZE_BLOQUE * PRIM_BLOQUE_DATOS, SEEK_SET);
    fwrite(memdatos, SIZE_BLOQUE, MAX_BLOQUES_DATOS, fich);
    fflush(fich);
}
