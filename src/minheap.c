/*
 * minheap.c
 *
 * Aca va toda la logica del Min-Heap y los nodos del arbol de Huffman.
 *
 * Por si no recuerdan: un Min-Heap es basicamente un arbol binario
 * guardado en un arreglo donde el elemento mas chiquito siempre
 * queda en la posicion 0. Lo usamos como cola de prioridad para
 * sacar siempre el caracter con MENOR frecuencia primero.
 *
 * Como se ve el heap en memoria (arreglo base-0):
 *
 *          [0]
 *         /   \
 *       [1]   [2]
 *      / \   / \
 *    [3][4][5][6]
 *
 * Las formulas para navegar (importante para el parcial lol):
 *   padre(i)  = (i - 1) / 2
 *   h_izq(i)  = 2*i + 1
 *   h_der(i)  = 2*i + 2
 *
 * La propiedad que siempre tiene que cumplirse:
 *   frecuencia[padre] <= frecuencia[hijo]
 *   => el minimo SIEMPRE esta en datos[0]
 */

#include "minheap.h"
#include <stdlib.h>
#include <stdio.h>

/* ------------------------------------------------------------------ */
/*  Funciones internas (solo las usa este archivo)                      */
/* ------------------------------------------------------------------ */

/* swap clasico pero con punteros dobles porque los nodos son punteros */
static void intercambiar(NodoHuffman **a, NodoHuffman **b) {
    NodoHuffman *tmp = *a;
    *a = *b;
    *b = tmp;
}

/*
 * sift_up — "el nuevo nodo sube hasta donde le toca"
 *
 * Cuando insertamos un nodo nuevo lo ponemos al final del arreglo,
 * pero puede que su frecuencia sea menor que la de su padre,
 * rompiendo la propiedad del heap. Este while lo sube comparandolo
 * con su padre hasta que quede en el lugar correcto.
 *
 * Ejemplo: insertamos un nodo con frecuencia 2
 *   antes:  [5, 8, 10, 9, 12, 2]  <- el 2 esta mal al final
 *   iter 1: padre de 5 (idx=5) es idx=2 (val=10) -> swap
 *   iter 2: padre de idx=2 es idx=0 (val=5) -> swap
 *   despues:[2, 8, 5, 9, 12, 10]  <- ahora si, el 2 esta en la raiz
 */
static void sift_up(MinHeap *h, size_t i) {
    while (i > 0) {
        size_t padre = (i - 1) / 2;
        if (h->datos[i]->frecuencia < h->datos[padre]->frecuencia) {
            intercambiar(&h->datos[i], &h->datos[padre]);
            i = padre;
        } else {
            break; /* ya esta en su lugar, no hay que seguir */
        }
    }
}

/*
 * sift_down — "la raiz nueva baja hasta donde le toca"
 *
 * Cuando extraemos el minimo (raiz), ponemos el ultimo elemento
 * en su lugar para no dejar huecos. Pero ese elemento probablemente
 * tiene frecuencia alta y rompe la propiedad. Este while lo baja
 * intercambiandolo con el hijo mas chiquito hasta que quede bien.
 *
 * En cada iteracion buscamos cual de los dos hijos es el menor,
 * y si ese hijo es menor que el padre actual -> swap y seguimos.
 */
static void sift_down(MinHeap *h, size_t i) {
    size_t n = h->tamanio;
    while (1) {
        size_t izq   = 2 * i + 1;  /* indice del hijo izquierdo */
        size_t der   = 2 * i + 2;  /* indice del hijo derecho   */
        size_t menor = i;           /* asumimos que el padre es el menor */

        /* ver si el hijo izq es mas chiquito que el "menor" actual */
        if (izq < n && h->datos[izq]->frecuencia < h->datos[menor]->frecuencia)
            menor = izq;

        /* ver si el hijo der es mas chiquito que el "menor" actual */
        if (der < n && h->datos[der]->frecuencia < h->datos[menor]->frecuencia)
            menor = der;

        if (menor != i) {
            /* encontramos un hijo menor -> bajar el nodo */
            intercambiar(&h->datos[i], &h->datos[menor]);
            i = menor;
        } else {
            break; /* ninguno de los hijos es menor, ya esta bien */
        }
    }
}

/* ------------------------------------------------------------------ */
/*  Crear y destruir el heap                                            */
/* ------------------------------------------------------------------ */

MinHeap *heap_crear(size_t capacidad_inicial) {
    MinHeap *h = malloc(sizeof(MinHeap));
    if (!h) { perror("heap_crear: malloc"); exit(EXIT_FAILURE); }

    h->datos = malloc(capacidad_inicial * sizeof(NodoHuffman *));
    if (!h->datos) { perror("heap_crear: malloc datos"); exit(EXIT_FAILURE); }

    h->tamanio   = 0;
    h->capacidad = capacidad_inicial;
    return h;
}

void heap_destruir(MinHeap *h) {
    if (!h) return;
    /* ojo: solo liberamos el arreglo y la estructura,
       los nodos los libera nodo_destruir por separado */
    free(h->datos);
    free(h);
}

/* ------------------------------------------------------------------ */
/*  Insertar y extraer — O(log n) los dos                              */
/* ------------------------------------------------------------------ */

/*
 * heap_insertar
 *
 * 1. Si ya no cabe, duplicamos la capacidad (arreglo dinamico)
 * 2. Ponemos el nuevo nodo al final
 * 3. Llamamos sift_up para que suba a donde le toca
 *
 * Complejidad: O(log n) por el sift_up
 */
void heap_insertar(MinHeap *h, NodoHuffman *nodo) {
    /* si llenamos el arreglo, duplicar capacidad con realloc */
    if (h->tamanio == h->capacidad) {
        h->capacidad *= 2;
        h->datos = realloc(h->datos, h->capacidad * sizeof(NodoHuffman *));
        if (!h->datos) { perror("heap_insertar: realloc"); exit(EXIT_FAILURE); }
    }

    /* meter al final y subir */
    h->datos[h->tamanio] = nodo;
    h->tamanio++;
    sift_up(h, h->tamanio - 1);
}

/*
 * heap_extraer_min
 *
 * 1. Guardamos la raiz (ahi siempre esta el minimo)
 * 2. Movemos el ultimo elemento a la raiz para no dejar hueco
 * 3. Bajamos el tamanio
 * 4. Llamamos sift_down para que ese elemento baje a donde le toca
 * 5. Retornamos el minimo que guardamos
 *
 * Complejidad: O(log n) por el sift_down
 */
NodoHuffman *heap_extraer_min(MinHeap *h) {
    if (heap_esta_vacio(h)) return NULL;

    NodoHuffman *minimo = h->datos[0]; /* guardamos el minimo antes de pisarlo */

    /* el ultimo elemento toma el lugar de la raiz */
    h->tamanio--;
    h->datos[0] = h->datos[h->tamanio];

    /* bajarlo a su posicion correcta */
    if (h->tamanio > 0)
        sift_down(h, 0);

    return minimo;
}

/* ------------------------------------------------------------------ */
/*  Utilidades                                                          */
/* ------------------------------------------------------------------ */

int heap_esta_vacio(const MinHeap *h) {
    return h->tamanio == 0;
}

size_t heap_tamanio(const MinHeap *h) {
    return h->tamanio;
}

/* ------------------------------------------------------------------ */
/*  Nodos del arbol de Huffman                                          */
/* ------------------------------------------------------------------ */

/* nodo hoja: representa un caracter real del archivo */
NodoHuffman *nodo_crear(unsigned char caracter, unsigned int frecuencia) {
    NodoHuffman *n = malloc(sizeof(NodoHuffman));
    if (!n) { perror("nodo_crear"); exit(EXIT_FAILURE); }
    n->caracter   = caracter;
    n->frecuencia = frecuencia;
    n->izquierda  = NULL;
    n->derecha    = NULL;
    return n;
}

/*
 * nodo interno: no representa ningun caracter, solo es un nodo
 * de combinacion. Su frecuencia es la suma de sus dos hijos.
 * Estos son los que Huffman va creando en cada iteracion del algoritmo.
 */
NodoHuffman *nodo_crear_interno(NodoHuffman *izq, NodoHuffman *der) {
    NodoHuffman *n = malloc(sizeof(NodoHuffman));
    if (!n) { perror("nodo_crear_interno"); exit(EXIT_FAILURE); }
    n->caracter   = 0; /* no tiene caracter, es nodo de relleno */
    n->frecuencia = izq->frecuencia + der->frecuencia;
    n->izquierda  = izq;
    n->derecha    = der;
    return n;
}

/*
 * liberar todo el arbol recursivamente
 * primero libera los hijos, luego el padre (postorden)
 * si intentas liberar de otra forma te quedas con memoria colgada
 */
void nodo_destruir(NodoHuffman *nodo) {
    if (!nodo) return;
    nodo_destruir(nodo->izquierda);
    nodo_destruir(nodo->derecha);
    free(nodo);
}
