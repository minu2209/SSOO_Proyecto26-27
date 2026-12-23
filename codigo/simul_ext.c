#include<stdio.h>
#include<string.h>
#include<ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100

// el comando bytemaps solo enseña los primeros 25 bloques
#define BLOQUES_A_MOSTRAR 25

void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps);
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup);
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, 
              char *nombre);
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos);
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, 
              char *nombreantiguo, char *nombrenuevo);
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, 
             EXT_DATOS *memdatos, char *nombre);
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre,  FILE *fich);
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino,  FILE *fich);
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich);
void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich);
void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich);
void GrabarDatos(EXT_DATOS *memdatos, FILE *fich);

int main()
{
    // en el esqueleto venian como char *x[], pero lo que hace falta son cadenas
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
    int grabardatos = 0;
    FILE *fent;

    // Lectura del fichero completo de una sola vez
    fent = fopen("particion.bin", "r+b");
    if (fent == NULL) {
        printf("ERROR: no se ha podido abrir particion.bin\n");
        return 1;
    }
    if (fread(&datosfich, SIZE_BLOQUE, MAX_BLOQUES_PARTICION, fent) != MAX_BLOQUES_PARTICION) {
        printf("ERROR: particion.bin no tiene los %d bloques esperados\n", MAX_BLOQUES_PARTICION);
        fclose(fent);
        return 1;
    }

    memcpy(&ext_superblock, (EXT_SIMPLE_SUPERBLOCK *)&datosfich[0], SIZE_BLOQUE);
    // el directorio son 20 entradas de 20 bytes, no llena el bloque.
    // Si copiamos SIZE_BLOQUE como en el esqueleto nos salimos del array
    memcpy(directorio, (EXT_ENTRADA_DIR *)&datosfich[3], sizeof(directorio));
    memcpy(&ext_bytemaps, (EXT_BYTE_MAPS *)&datosfich[1], SIZE_BLOQUE);
    memcpy(&ext_blq_inodos, (EXT_BLQ_INODOS *)&datosfich[2], SIZE_BLOQUE);
    memcpy(memdatos, (EXT_DATOS *)&datosfich[4], MAX_BLOQUES_DATOS * SIZE_BLOQUE);

    // Bucle de tratamiento de comandos
    for (;;) {
        do {
            printf(">> ");
            fflush(stdout);
            if (fgets(comando, LONGITUD_COMANDO, stdin) == NULL)
                strcpy(comando, "salir");   // ctrl+D o fin de la entrada
        } while (ComprobarComando(comando, orden, argumento1, argumento2) != 0);

        if (strcmp(orden, "info") == 0) {
            LeeSuperBloque(&ext_superblock);
            continue;
        }
        else if (strcmp(orden, "bytemaps") == 0) {
            Printbytemaps(&ext_bytemaps);
            continue;
        }
        else if (strcmp(orden, "dir") == 0) {
            Directorio(directorio, &ext_blq_inodos);
            continue;
        }
        else if (strcmp(orden, "imprimir") == 0) {
            Imprimir(directorio, &ext_blq_inodos, memdatos, argumento1);
            continue;
        }
        else if (strcmp(orden, "rename") == 0) {
            Renombrar(directorio, &ext_blq_inodos, argumento1, argumento2);
        }
        else if (strcmp(orden, "remove") == 0) {
            Borrar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                   argumento1, fent);
        }
        else if (strcmp(orden, "copy") == 0) {
            // solo copy cambia el contenido de los bloques de datos
            if (Copiar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock,
                       memdatos, argumento1, argumento2, fent) == 0)
                grabardatos = 1;
        }

        // Escritura de metadatos en comandos rename, remove, copy
        Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
        GrabarByteMaps(&ext_bytemaps, fent);
        GrabarSuperBloque(&ext_superblock, fent);
        if (grabardatos)
            GrabarDatos(memdatos, fent);
        grabardatos = 0;

        // Si el comando es salir se habran escrito todos los metadatos,
        // faltan los datos y cerrar
        if (strcmp(orden, "salir") == 0) {
            GrabarDatos(memdatos, fent);
            fclose(fent);
            return 0;
        }
    }
}


/* =============================================================== */
/*   Lectura y comprobacion del comando                            */
/* =============================================================== */

/*
 * Parte la linea que mete el usuario en orden + hasta 2 argumentos
 * y mira si el comando existe y si lleva los argumentos que tocan.
 *
 * Devuelve 0 si esta bien, 1 si no (asi el do-while del main
 * vuelve a pedir el comando).
 */
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2)
{
    char copia[LONGITUD_COMANDO];
    char *token;
    char *extra;
    int nargs = 0;
    int i;

    // limpiamos lo de la vuelta anterior
    orden[0] = '\0';
    argumento1[0] = '\0';
    argumento2[0] = '\0';

    // trabajamos sobre una copia porque strtok machaca la cadena
    strncpy(copia, strcomando, LONGITUD_COMANDO - 1);
    copia[LONGITUD_COMANDO - 1] = '\0';

    token = strtok(copia, " \t\r\n");
    if (token == NULL) {
        // linea vacia (le han dado al enter), no es error, se vuelve a pedir
        return 1;
    }

    // el comando lo pasamos a minusculas para que "Copy" o "DIR" tambien valgan
    // (los nombres de fichero NO, esos son case sensitive)
    for (i = 0; token[i] != '\0' && i < LONGITUD_COMANDO - 1; i++) {
        orden[i] = tolower((unsigned char) token[i]);
    }
    orden[i] = '\0';

    token = strtok(NULL, " \t\r\n");
    if (token != NULL) {
        // en el directorio solo caben LEN_NFICH-1 letras + el '\0'
        if (strlen(token) >= LEN_NFICH) {
            printf("ERROR: nombre demasiado largo (max %d caracteres)\n", LEN_NFICH - 1);
            return 1;
        }
        strcpy(argumento1, token);
        nargs++;

        token = strtok(NULL, " \t\r\n");
        if (token != NULL) {
            if (strlen(token) >= LEN_NFICH) {
                printf("ERROR: nombre demasiado largo (max %d caracteres)\n", LEN_NFICH - 1);
                return 1;
            }
            strcpy(argumento2, token);
            nargs++;
        }
    }

    // si queda algo mas despues del segundo argumento sobra
    extra = strtok(NULL, " \t\r\n");

    // comandos sin argumentos
    if (strcmp(orden, "info") == 0 || strcmp(orden, "bytemaps") == 0 ||
        strcmp(orden, "dir") == 0 || strcmp(orden, "salir") == 0) {
        if (nargs != 0) {
            printf("ERROR: %s no lleva argumentos\n", orden);
            return 1;
        }
        return 0;
    }

    // comandos con un solo fichero
    if (strcmp(orden, "imprimir") == 0 || strcmp(orden, "remove") == 0) {
        if (nargs != 1) {
            printf("ERROR: uso -> %s <fichero>\n", orden);
            return 1;
        }
        return 0;
    }

    // comandos con origen y destino
    if (strcmp(orden, "rename") == 0 || strcmp(orden, "copy") == 0) {
        if (nargs != 2 || extra != NULL) {
            printf("ERROR: uso -> %s <origen> <destino>\n", orden);
            return 1;
        }
        return 0;
    }

    // si llega aqui es que no es ninguno de los que conocemos
    printf("ERROR: Comando ilegal [bytemaps,copy,dir,info,imprimir,rename,remove,salir]\n");
    return 1;
}


/*
 * Muestra el bytemap de inodos entero y los primeros 25 bytes
 * del de bloques. 1 = ocupado, 0 = libre
 */
void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps)
{
    int i;

    printf("Inodos :");
    for (i = 0; i < MAX_INODOS; i++) {
        printf("%d ", ext_bytemaps->bmap_inodos[i]);
    }
    printf("\n");

    printf("Bloques [0-%d] :", BLOQUES_A_MOSTRAR);
    for (i = 0; i < BLOQUES_A_MOSTRAR; i++) {
        printf("%d ", ext_bytemaps->bmap_bloques[i]);
    }
    printf("\n");
}
// lee los datos del superbloque
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup)
{
    printf("Bloque %u Bytes\n",           psup->s_block_size);
    printf("inodos particion = %u\n",     psup->s_inodes_count);
    printf("inodos libres = %u\n",        psup->s_free_inodes_count);
    printf("Bloques particion = %u\n",    psup->s_blocks_count);
    printf("Bloques libres = %u\n",       psup->s_free_blocks_count);
    printf("Primer bloque de datos = %u\n", psup->s_first_data_block);
}

// Devuelve la posicion en el directorio del fichero o -1 si no existe.
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre)
{
    int i;
    (void)inodos;
    for (i = 1; i < MAX_FICHEROS; i++)
        if (directorio[i].dir_inodo != NULL_INODO &&
            strcmp(directorio[i].dir_nfich, nombre) == 0)
            return i;
    return -1;
}

// Lista los ficheros excepto la entrada '.'
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos)
{
    int i, j;

    for (i = 1; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO)
            continue;

        EXT_SIMPLE_INODE *ino = &inodos->blq_inodos[directorio[i].dir_inodo];

        printf("%-16s tamaño:%-6u inodo:%-3u bloques:",
               directorio[i].dir_nfich, ino->size_fichero, directorio[i].dir_inodo);
        for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
            if (ino->i_nbloque[j] != NULL_BLOQUE)
                printf(" %u", ino->i_nbloque[j]);
        printf("\n");
    }
}

// Cambia el nombre de un fichero. Devuelve 0 si va bien, -1 si hay error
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

    // solo se toca el nombre, inodo y bloques se quedan como estaban
    memset(directorio[pos].dir_nfich, 0, LEN_NFICH);
    strncpy(directorio[pos].dir_nfich, nombrenuevo, LEN_NFICH - 1);
    return 0;
}

/*
 * Copia los bloques del fichero en el orden del inodo a un buffer,
 * pone el '\0' al final del tamaño real y lo saca con puts
 */
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre)
{
    // como mucho 7 bloques + 1 byte para el '\0'
    unsigned char texto[MAX_NUMS_BLOQUE_INODO * SIZE_BLOQUE + 1];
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
        if (nb == NULL_BLOQUE)
            break;
        if (nb < PRIM_BLOQUE_DATOS || nb >= MAX_BLOQUES_PARTICION)
            break;   // no deberia pasar, pero por si el inodo esta mal
        // memdatos[0] es el bloque 4 de la particion
        memcpy(&texto[copiados * SIZE_BLOQUE], memdatos[nb - PRIM_BLOQUE_DATOS].dato, SIZE_BLOQUE);
        copiados++;
    }

    // cortamos en el tamaño del fichero, lo que haya despues en el
    // ultimo bloque no es del fichero
    tam = ino->size_fichero;
    if (tam > (unsigned int)(copiados * SIZE_BLOQUE))
        tam = copiados * SIZE_BLOQUE;
    texto[tam] = '\0';

    puts((char *) texto);
    return 0;
}

// Borra un fichero: libera sus bloques, su inodo y su entrada del directorio
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           char *nombre,  FILE *fich)
{
    EXT_SIMPLE_INODE *ino;
    unsigned short ninodo, nb;
    int pos, j;

    pos = BuscaFich(directorio, inodos, nombre);
    if (pos == -1) {
        printf("ERROR: Fichero %s no encontrado\n", nombre);
        return -1;
    }

    ninodo = directorio[pos].dir_inodo;
    ino = &inodos->blq_inodos[ninodo];

    // 1. liberar sus bloques en el bytemap y dejar los punteros a FFFF
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        nb = ino->i_nbloque[j];
        if (nb != NULL_BLOQUE && nb < MAX_BLOQUES_PARTICION &&
            ext_bytemaps->bmap_bloques[nb] == 1) {
            ext_bytemaps->bmap_bloques[nb] = 0;
            ext_superblock->s_free_blocks_count++;
        }
        ino->i_nbloque[j] = NULL_BLOQUE;
    }

    // 2. liberar el inodo
    ino->size_fichero = 0;
    if (ext_bytemaps->bmap_inodos[ninodo] == 1) {
        ext_bytemaps->bmap_inodos[ninodo] = 0;
        ext_superblock->s_free_inodes_count++;
    }

    // 3. quitar la entrada del directorio (nombre vacio e inodo FFFF)
    // los datos de los bloques no se borran, no hace falta
    memset(directorio[pos].dir_nfich, 0, LEN_NFICH);
    directorio[pos].dir_inodo = NULL_INODO;
    return 0;
}

// Copia un fichero en otro nuevo, con su propio inodo y bloques
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *ext_bytemaps, EXT_SIMPLE_SUPERBLOCK *ext_superblock,
           EXT_DATOS *memdatos, char *nombreorigen, char *nombredestino,  FILE *fich)
{
    EXT_SIMPLE_INODE *orig, *dest;
    unsigned short nb;
    int pos_orig, pos_dest, ninodo, b, j, nbloques;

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

    // primero buscamos todo lo que hace falta y si algo no esta
    // salimos sin tocar nada, para no dejar la particion a medias

    // primera entrada libre del directorio
    pos_dest = -1;
    for (j = 1; j < MAX_FICHEROS && pos_dest == -1; j++)
        if (directorio[j].dir_inodo == NULL_INODO)
            pos_dest = j;
    if (pos_dest == -1) {
        printf("ERROR: no queda sitio en el directorio\n");
        return -1;
    }

    // primer inodo libre (0, 1 y 2 estan reservados)
    ninodo = -1;
    for (j = 3; j < MAX_INODOS && ninodo == -1; j++)
        if (ext_bytemaps->bmap_inodos[j] == 0)
            ninodo = j;
    if (ninodo == -1) {
        printf("ERROR: no quedan inodos libres\n");
        return -1;
    }

    // hay bloques libres para todos los del origen?
    nbloques = 0;
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
        if (orig->i_nbloque[j] != NULL_BLOQUE)
            nbloques++;
    if ((unsigned int) nbloques > ext_superblock->s_free_blocks_count) {
        printf("ERROR: no hay bloques libres suficientes\n");
        return -1;
    }

    // ahora si, ocupamos el inodo y le copiamos el tamaño
    ext_bytemaps->bmap_inodos[ninodo] = 1;
    ext_superblock->s_free_inodes_count--;
    dest = &inodos->blq_inodos[ninodo];
    dest->size_fichero = orig->size_fichero;
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++)
        dest->i_nbloque[j] = NULL_BLOQUE;

    // por cada bloque del original cogemos el primer bloque libre,
    // le copiamos los datos y lo apuntamos en el inodo nuevo
    for (j = 0; j < MAX_NUMS_BLOQUE_INODO; j++) {
        nb = orig->i_nbloque[j];
        if (nb == NULL_BLOQUE)
            continue;

        b = PRIM_BLOQUE_DATOS;
        while (b < MAX_BLOQUES_PARTICION && ext_bytemaps->bmap_bloques[b] != 0)
            b++;

        ext_bytemaps->bmap_bloques[b] = 1;
        ext_superblock->s_free_blocks_count--;
        dest->i_nbloque[j] = b;
        memcpy(memdatos[b - PRIM_BLOQUE_DATOS].dato,
               memdatos[nb - PRIM_BLOQUE_DATOS].dato, SIZE_BLOQUE);
    }

    // y la entrada en el directorio
    memset(directorio[pos_dest].dir_nfich, 0, LEN_NFICH);
    strncpy(directorio[pos_dest].dir_nfich, nombredestino, LEN_NFICH - 1);
    directorio[pos_dest].dir_inodo = ninodo;
    return 0;
}

// Se posiciona en el bloque 0 y guarda el superbloque
void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich)
{
    fseek(fich, 0, SEEK_SET);
    fwrite(ext_superblock, SIZE_BLOQUE, 1, fich);
    fflush(fich);
}

// Se posiciona en el bloque 1 y guarda los bytemaps de bloque e inodos
void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich)
{
    fseek(fich, SIZE_BLOQUE * 1, SEEK_SET);
    fwrite(ext_bytemaps, SIZE_BLOQUE, 1, fich);
    fflush(fich);
}

/*
 *   Se posiciona primero en el bloque 2 y guarda la lista de inodos,
 *   después se posiciona en el bloque 3 y guarda el directorio
 */ 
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

// Se posiciona en los bloques del 4 al 99 y guarda los bloques de datos
void GrabarDatos(EXT_DATOS *memdatos, FILE *fich)
{
    fseek(fich, SIZE_BLOQUE * PRIM_BLOQUE_DATOS, SEEK_SET);
    fwrite(memdatos, SIZE_BLOQUE, MAX_BLOQUES_DATOS, fich);
    fflush(fich);
}
