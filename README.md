# Simulador de sistema de ficheros tipo ext

Proyecto de **Sistemas Operativos 2026-2027**.

## Integrantes

- Guillermo Muñoz
- Miguel Peñaranda

## Vídeo explicativo

[Ver el vídeo en Google Drive](https://drive.google.com/file/d/1mAuC3iBlVJzrMjhLNOGlIpYXtJEZRFBF/view?usp=sharing)

## Ficheros

| Fichero                | Descripción                                                |
| ---------------------- | ---------------------------------------------------------- |
| `codigo/simul_ext.c`   | Código fuente del simulador                                |
| `codigo/cabeceras.h`   | Estructuras del sistema de ficheros (dado por el profesor) |
| `codigo/particion.bin` | Partición de prueba (dada por el profesor)                 |

## Compilar y ejecutar

`particion.bin` tiene que estar en la carpeta desde la que se ejecuta el programa:

```bash
cd codigo
gcc -Wall -o simul_ext simul_ext.c
./simul_ext
```

`rename`, `remove` y `copy` modifican `particion.bin` en el momento. Para hacer pruebas conviene trabajar sobre una copia del original.

## Comandos

| Comando                     | Qué hace                                               |
| --------------------------- | ------------------------------------------------------ |
| `info`                      | Muestra los datos del superbloque                      |
| `bytemaps`                  | Muestra el bytemap de inodos y los 25 primeros bloques |
| `dir`                       | Lista los ficheros con su tamaño, inodo y bloques      |
| `rename <origen> <destino>` | Cambia el nombre de un fichero                         |
| `imprimir <fichero>`        | Muestra el contenido del fichero                       |
| `remove <fichero>`          | Borra el fichero                                       |
| `copy <origen> <destino>`   | Copia un fichero                                       |
| `salir`                     | Guarda los datos y termina                             |

Los comandos se pueden escribir en mayúsculas o minúsculas; los nombres de fichero distinguen entre ellas.
