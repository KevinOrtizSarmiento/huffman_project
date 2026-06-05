/*
 * huffman.c
 *
 * Aca esta el corazon del proyecto: el algoritmo de Huffman completo.
 * Esto incluye construir el arbol, generar los codigos, guardar/cargar
 * el arbol en el archivo .bin, y la logica de comprimir/descomprimir.
 *
 * Como queda el archivo .bin que generamos:
 * ┌─────────────────────────────────────────────────────┐
 * │  [4 bytes] cuantos bytes tenia el .txt original      │
 * │  [n bytes] el arbol de Huffman serializado           │
 * │  [m bytes] los datos comprimidos (bits empaquetados) │
 * └─────────────────────────────────────────────────────┘
 *
 * Guardamos el arbol porque sin el es imposible descomprimir.
 * Cada archivo .bin es autocontenido, no necesita nada externo.
 *
 * Para serializar el arbol usamos preorden:
 *   - Nodo interno -> escribimos 0x00, luego hijo izq, luego hijo der
 *   - Hoja         -> escribimos 0x01 + el byte del caracter
 */

#include "huffman.h"
#include "minheap.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ------------------------------------------------------------------ */
/*  Construir el arbol de Huffman                                       */
/* ------------------------------------------------------------------ */

/*
 * huffman_construir_arbol
 *
 * Este es el algoritmo greedy que vimos en clase:
 *
 *  1. Metemos todos los caracteres que aparecen en el texto
 *     al Min-Heap como nodos hoja (un nodo por caracter).
 *
 *  2. Mientras quede mas de un nodo en el heap:
 *       n1 = sacar el de MENOR frecuencia
 *       n2 = sacar el SIGUIENTE menor
 *       nuevo = nodo interno con frecuencia = n1 + n2
 *       meter nuevo de vuelta al heap
 *
 *  3. El unico nodo que queda es la raiz del arbol.
 *
 * Por que funciona: siempre combinamos los dos menos frecuentes,
 * entonces los que aparecen mucho quedan cerca de la raiz
 * (codigo corto) y los que aparecen poco quedan lejos (codigo largo).
 * Eso es exactamente lo que queremos para comprimir bien.
 */
NodoHuffman *huffman_construir_arbol(unsigned int frecuencias[ALFABETO]) {
    MinHeap *heap = heap_crear(ALFABETO);

    /* meter al heap solo los caracteres que de verdad aparecen */
    for (int i = 0; i < ALFABETO; i++) {
        if (frecuencias[i] > 0) {
            NodoHuffman *hoja = nodo_crear((unsigned char)i, frecuencias[i]);
            heap_insertar(heap, hoja);
        }
    }

    /*
     * caso borde: si el archivo tiene un solo caracter unico
     * (ej: "aaaaaaa"), el heap queda con un solo nodo y el while
     * de abajo no ejecuta. Necesitamos que el arbol tenga al menos
     * profundidad 1 para poder generar un codigo valido.
     */
    if (heap_tamanio(heap) == 1) {
        NodoHuffman *unico = heap_extraer_min(heap);
        NodoHuffman *raiz  = nodo_crear_interno(unico,
                                 nodo_crear(unico->caracter, 0));
        heap_destruir(heap);
        return raiz;
    }

    /* algoritmo principal: combinar los dos minimos hasta que quede uno */
    while (heap_tamanio(heap) > 1) {
        NodoHuffman *n1 = heap_extraer_min(heap); /* el mas chiquito */
        NodoHuffman *n2 = heap_extraer_min(heap); /* el segundo mas chiquito */

        /* combinarlos en un nodo padre y devolverlo al heap */
        NodoHuffman *interno = nodo_crear_interno(n1, n2);
        heap_insertar(heap, interno);
    }

    NodoHuffman *raiz = heap_extraer_min(heap);
    heap_destruir(heap);
    return raiz;
}

/* ------------------------------------------------------------------ */
/*  Generar la tabla de codigos (DFS sobre el arbol)                   */
/* ------------------------------------------------------------------ */

/*
 * generar_codigos_recursivo
 *
 * Recorre el arbol con DFS (recursion):
 *   - ir por la izquierda  -> agregar '0' al codigo que llevamos
 *   - ir por la derecha    -> agregar '1' al codigo que llevamos
 *   - llegar a una hoja    -> guardar el codigo acumulado en la tabla
 *
 * El truco: codigo_actual es un arreglo que usamos como buffer.
 * En cada llamada recursiva escribimos en la posicion [profundidad]
 * y luego al regresar esa posicion simplemente se sobreescribe.
 * No necesitamos hacer backtracking manual, la recursion lo hace sola.
 *
 * Ejemplo con el arbol: (los numeros son frecuencias)
 *         (10)
 *        /    \
 *      (4)    (6)
 *      / \
 *    [a] [b]
 *     2   2
 *
 *  a -> izquierda, izquierda -> "00"
 *  b -> izquierda, derecha   -> "01"
 *  (6) es hoja -> "1"  (si fuera caracter)
 */
static void generar_codigos_recursivo(NodoHuffman *nodo,
                                      char *codigo_actual,
                                      int   profundidad,
                                      CodigoHuffman tabla[ALFABETO])
{
    if (!nodo) return;

    /* llegamos a una hoja: guardar el codigo que acumulamos */
    if (!nodo->izquierda && !nodo->derecha) {
        codigo_actual[profundidad] = '\0'; /* terminar el string */
        strcpy(tabla[nodo->caracter].codigo, codigo_actual);
        tabla[nodo->caracter].longitud = profundidad;
        return;
    }

    /* bajar por la izquierda agrega un '0' */
    codigo_actual[profundidad] = '0';
    generar_codigos_recursivo(nodo->izquierda, codigo_actual,
                              profundidad + 1, tabla);

    /* bajar por la derecha agrega un '1' */
    codigo_actual[profundidad] = '1';
    generar_codigos_recursivo(nodo->derecha, codigo_actual,
                              profundidad + 1, tabla);
}

void huffman_generar_codigos(NodoHuffman *raiz, CodigoHuffman tabla[ALFABETO]) {
    char buffer[ALFABETO]; /* en el peor caso el arbol tiene profundidad 255 */
    memset(tabla, 0, ALFABETO * sizeof(CodigoHuffman));
    generar_codigos_recursivo(raiz, buffer, 0, tabla);
}

/* ------------------------------------------------------------------ */
/*  Serializar y deserializar el arbol (para meterlo en el .bin)       */
/* ------------------------------------------------------------------ */

/*
 * huffman_serializar_arbol
 *
 * Guardamos el arbol en preorden para poder reconstruirlo exactamente
 * igual al descomprimir. El convenio que usamos:
 *   0x01 = "esto es una hoja", el siguiente byte es el caracter
 *   0x00 = "esto es nodo interno", siguen sus hijos izq y der
 *
 * Al leer esto de vuelta con deserializar, la recursion reconstruye
 * el arbol en el mismo orden.
 */
void huffman_serializar_arbol(NodoHuffman *raiz, FILE *salida) {
    if (!raiz) return;

    if (!raiz->izquierda && !raiz->derecha) {
        /* es una hoja: marcar con 0x01 y escribir el caracter */
        unsigned char marca = 0x01;
        fwrite(&marca, 1, 1, salida);
        fwrite(&raiz->caracter, 1, 1, salida);
    } else {
        /* es nodo interno: marcar con 0x00 y serializar hijos */
        unsigned char marca = 0x00;
        fwrite(&marca, 1, 1, salida);
        huffman_serializar_arbol(raiz->izquierda, salida);
        huffman_serializar_arbol(raiz->derecha,   salida);
    }
}

/*
 * huffman_deserializar_arbol
 *
 * Lee el arbol siguiendo el mismo convenio de arriba.
 * Como guardamos en preorden, al leer recursivamente
 * reconstruimos exactamente el mismo arbol.
 */
NodoHuffman *huffman_deserializar_arbol(FILE *entrada) {
    unsigned char marca;
    if (fread(&marca, 1, 1, entrada) != 1) return NULL;

    if (marca == 0x01) {
        /* hoja: leer el caracter y crear nodo */
        unsigned char caracter;
        if (fread(&caracter, 1, 1, entrada) != 1) return NULL;
        return nodo_crear(caracter, 0); /* frecuencia 0 porque ya no importa */
    } else {
        /* nodo interno: reconstruir primero izq, luego der */
        NodoHuffman *izq = huffman_deserializar_arbol(entrada);
        NodoHuffman *der = huffman_deserializar_arbol(entrada);
        return nodo_crear_interno(izq, der);
    }
}

/* ------------------------------------------------------------------ */
/*  Comprimir                                                           */
/* ------------------------------------------------------------------ */

/*
 * huffman_comprimir
 *
 * Flujo completo:
 *  1. Leer todo el archivo en memoria
 *  2. Contar cuantas veces aparece cada caracter (frecuencias)
 *  3. Construir el arbol de Huffman con esas frecuencias
 *  4. Generar la tabla de codigos recorriendo el arbol
 *  5. Escribir el .bin:
 *       - 4 bytes con el tamanio original (para saber cuando parar al descomprimir)
 *       - el arbol serializado
 *       - los datos: para cada caracter del texto, escribir su codigo
 *         empaquetando los bits en bytes
 *
 * El empaquetado de bits:
 *   Usamos un buffer de 1 byte. Vamos metiendo bits de izquierda a derecha.
 *   Cuando se llenan los 8 bits, escribimos ese byte al archivo y empezamos otro.
 *   Al final, si queda un byte incompleto lo rellenamos con 0s a la derecha.
 *   Por eso necesitamos guardar el tamanio original: para ignorar esos bits de relleno.
 */
int huffman_comprimir(const char *ruta_entrada, const char *ruta_salida) {
    /* 1. abrir y leer el archivo completo */
    FILE *entrada = fopen(ruta_entrada, "rb");
    if (!entrada) {
        fprintf(stderr, "Error: no se puede abrir '%s'\n", ruta_entrada);
        return -1;
    }

    fseek(entrada, 0, SEEK_END);
    long tamanio_original = ftell(entrada);
    rewind(entrada);

    if (tamanio_original == 0) {
        fprintf(stderr, "Error: el archivo de entrada esta vacio.\n");
        fclose(entrada);
        return -1;
    }

    unsigned char *datos = malloc((size_t)tamanio_original);
    if (!datos) { perror("malloc datos"); fclose(entrada); return -1; }
    fread(datos, 1, (size_t)tamanio_original, entrada);
    fclose(entrada);

    /* 2. contar frecuencias — O(n), un pasadita por todos los bytes */
    unsigned int frecuencias[ALFABETO] = {0};
    for (long i = 0; i < tamanio_original; i++)
        frecuencias[datos[i]]++;

    /* 3 y 4. construir arbol y generar tabla de codigos */
    NodoHuffman  *raiz  = huffman_construir_arbol(frecuencias);
    CodigoHuffman tabla[ALFABETO];
    huffman_generar_codigos(raiz, tabla);

    /* 5. escribir el archivo comprimido */
    FILE *salida = fopen(ruta_salida, "wb");
    if (!salida) {
        fprintf(stderr, "Error: no se puede crear '%s'\n", ruta_salida);
        free(datos); nodo_destruir(raiz);
        return -1;
    }

    /* 5a. tamanio original en 4 bytes, big-endian
       (big-endian = el byte mas significativo primero, como leerlo en papel) */
    unsigned char tam_bytes[4];
    tam_bytes[0] = (tamanio_original >> 24) & 0xFF;
    tam_bytes[1] = (tamanio_original >> 16) & 0xFF;
    tam_bytes[2] = (tamanio_original >>  8) & 0xFF;
    tam_bytes[3] =  tamanio_original        & 0xFF;
    fwrite(tam_bytes, 1, 4, salida);

    /* 5b. el arbol serializado para poder reconstruirlo al descomprimir */
    huffman_serializar_arbol(raiz, salida);

    /* 5c. los datos: empaquetar los bits de cada codigo en bytes */
    unsigned char buffer_bits  = 0;
    int           bits_en_buffer = 0;

    for (long i = 0; i < tamanio_original; i++) {
        const char *codigo = tabla[datos[i]].codigo;
        for (int j = 0; codigo[j] != '\0'; j++) {
            /* shift left para hacer espacio al nuevo bit */
            buffer_bits = (unsigned char)(buffer_bits << 1);
            if (codigo[j] == '1')
                buffer_bits |= 1; /* prender el bit menos significativo */
            bits_en_buffer++;

            /* byte lleno -> escribirlo y resetear el buffer */
            if (bits_en_buffer == 8) {
                fwrite(&buffer_bits, 1, 1, salida);
                buffer_bits    = 0;
                bits_en_buffer = 0;
            }
        }
    }

    /* ultimo byte incompleto: rellenar con 0s a la derecha y escribirlo */
    if (bits_en_buffer > 0) {
        buffer_bits = (unsigned char)(buffer_bits << (8 - bits_en_buffer));
        fwrite(&buffer_bits, 1, 1, salida);
    }

    fclose(salida);
    free(datos);
    nodo_destruir(raiz);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Descomprimir                                                        */
/* ------------------------------------------------------------------ */

/*
 * huffman_descomprimir
 *
 * Flujo:
 *  1. Leer los 4 bytes del tamanio original
 *  2. Reconstruir el arbol deserializandolo del archivo
 *  3. Leer los bytes comprimidos bit a bit y navegar el arbol:
 *       bit 0 -> ir al hijo izquierdo
 *       bit 1 -> ir al hijo derecho
 *       si llegamos a una hoja -> escribir su caracter y volver a la raiz
 *     Parar exactamente cuando hayamos escrito `tamanio_original` bytes.
 *     (asi ignoramos los bits de relleno del ultimo byte)
 *
 * Basicamente hacemos el proceso al reves: en vez de leer caracteres
 * y seguir el arbol hacia abajo para obtener bits, leemos bits y
 * seguimos el arbol hacia abajo para obtener caracteres.
 */
int huffman_descomprimir(const char *ruta_entrada, const char *ruta_salida) {
    FILE *entrada = fopen(ruta_entrada, "rb");
    if (!entrada) {
        fprintf(stderr, "Error: no se puede abrir '%s'\n", ruta_entrada);
        return -1;
    }

    /* 1. leer cuantos bytes tenia el archivo original */
    unsigned char tam_bytes[4];
    if (fread(tam_bytes, 1, 4, entrada) != 4) {
        fprintf(stderr, "Error: archivo .bin invalido (le faltan bytes en la cabecera).\n");
        fclose(entrada); return -1;
    }
    long tamanio_original = ((long)tam_bytes[0] << 24)
                          | ((long)tam_bytes[1] << 16)
                          | ((long)tam_bytes[2] <<  8)
                          |  (long)tam_bytes[3];

    /* 2. reconstruir el arbol que guardamos al comprimir */
    NodoHuffman *raiz = huffman_deserializar_arbol(entrada);
    if (!raiz) {
        fprintf(stderr, "Error: no se pudo reconstruir el arbol (archivo corrupto?).\n");
        fclose(entrada); return -1;
    }

    /* 3. descomprimir leyendo bit a bit y navegando el arbol */
    FILE *salida = fopen(ruta_salida, "wb");
    if (!salida) {
        fprintf(stderr, "Error: no se puede crear '%s'\n", ruta_salida);
        fclose(entrada); nodo_destruir(raiz); return -1;
    }

    NodoHuffman  *actual    = raiz; /* puntero que va navegando el arbol */
    long          escritos  = 0;   /* cuantos caracteres ya escribimos   */
    unsigned char byte_leido;

    while (escritos < tamanio_original &&
           fread(&byte_leido, 1, 1, entrada) == 1)
    {
        /* procesar los 8 bits del byte de mayor a menor (bit 7 al bit 0) */
        for (int bit = 7; bit >= 0 && escritos < tamanio_original; bit--) {
            int b = (byte_leido >> bit) & 1; /* extraer el bit en esa posicion */

            /* navegar el arbol segun el bit */
            actual = (b == 0) ? actual->izquierda : actual->derecha;

            /* si llegamos a una hoja, encontramos un caracter */
            if (!actual->izquierda && !actual->derecha) {
                fwrite(&actual->caracter, 1, 1, salida);
                escritos++;
                actual = raiz; /* volver a la raiz para el siguiente caracter */
            }
        }
    }

    fclose(entrada);
    fclose(salida);
    nodo_destruir(raiz);
    return 0;
}

/* ------------------------------------------------------------------ */
/*  Mostrar el arbol y la tabla (para el modo -i)                      */
/* ------------------------------------------------------------------ */

/*
 * huffman_imprimir_arbol
 *
 * Muestra el arbol rotado 90 grados en la consola.
 * El truco: primero imprimimos el hijo DERECHO (que aparece arriba),
 * luego el nodo actual con indentacion, y luego el hijo IZQUIERDO
 * (que aparece abajo). Asi visualmente se ve como un arbol de costado.
 *
 * El nivel controla cuanta indentacion tiene cada nodo.
 */
void huffman_imprimir_arbol(NodoHuffman *raiz, int nivel) {
    if (!raiz) return;

    /* subárbol derecho va arriba en la consola */
    huffman_imprimir_arbol(raiz->derecha, nivel + 1);

    /* indentacion proporcional a la profundidad */
    for (int i = 0; i < nivel * 4; i++) putchar(' ');

    if (!raiz->izquierda && !raiz->derecha) {
        /* hoja: mostrar el caracter y su frecuencia */
        if (raiz->caracter == '\n')
            printf("[\\n : %u]\n", raiz->frecuencia);
        else if (raiz->caracter == ' ')
            printf("[' ': %u]\n", raiz->frecuencia);
        else
            printf("[%c  : %u]\n", raiz->caracter, raiz->frecuencia);
    } else {
        /* nodo interno: solo mostramos la frecuencia acumulada */
        printf("(%u)\n", raiz->frecuencia);
    }

    /* subárbol izquierdo va abajo en la consola */
    huffman_imprimir_arbol(raiz->izquierda, nivel + 1);
}

/* imprime la tabla de codigos de los caracteres que aparecen en el texto */
void huffman_imprimir_codigos(CodigoHuffman tabla[ALFABETO],
                              unsigned int frecuencias[ALFABETO])
{
    printf("\n  %-6s  %-8s  %-8s  %s\n",
           "Char", "ASCII", "Frec", "Codigo Huffman");
    printf("  %-6s  %-8s  %-8s  %s\n",
           "------", "--------", "--------", "---------------");

    for (int i = 0; i < ALFABETO; i++) {
        if (frecuencias[i] == 0) continue;
        if (i == '\n')
            printf("  %-6s  %-8d  %-8u  %s\n",
                   "\\n", i, frecuencias[i], tabla[i].codigo);
        else if (i == ' ')
            printf("  %-6s  %-8d  %-8u  %s\n",
                   "SPACE", i, frecuencias[i], tabla[i].codigo);
        else
            printf("  %-6c  %-8d  %-8u  %s\n",
                   (char)i, i, frecuencias[i], tabla[i].codigo);
    }
}
