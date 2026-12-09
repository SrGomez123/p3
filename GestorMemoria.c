#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MEMORIA          2000
#define UNIDAD           100
#define MAX_PROCESOS     100
#define MAX_PARTICIONES  (MEMORIA / UNIDAD)
#define CELDA            4

#define PEOR_HUECO       1
#define MEJOR_HUECO      2

#define PENDIENTE        0
#define EN_COLA          1
#define EN_MEMORIA       2
#define TERMINADO        3

typedef struct {
    char nombre[16];
    int  llegada;
    int  tam;
    int  duracion;
    int  fin;
    int  estado;
} Proceso;

typedef struct {
    int inicio;
    int tam;
    int proceso;
} Particion;

Proceso   procesos[MAX_PROCESOS];
int       numProcesos = 0;

Particion memoria[MAX_PARTICIONES];
int       numParticiones = 0;

int leer_procesos(const char *fichero)
{
    FILE *f = fopen(fichero, "r");
    char nombre[16];
    int llegada, pedida, duracion, tam, i, j;
    Proceso aux;

    if (f == NULL)
        return 0;
    numProcesos = 0;

    while (numProcesos < MAX_PROCESOS &&
           fscanf(f, "%15s %d %d %d", nombre, &llegada, &pedida, &duracion) == 4) {
        tam = (pedida + UNIDAD - 1) / UNIDAD * UNIDAD;
        if (llegada < 0 || pedida <= 0 || duracion <= 0 || tam > MEMORIA) {
            printf("Proceso %s ignorado: datos no validos o no cabe en la memoria\n", nombre);
            continue;
        }
        strcpy(procesos[numProcesos].nombre, nombre);
        procesos[numProcesos].llegada  = llegada;
        procesos[numProcesos].tam      = tam;
        procesos[numProcesos].duracion = duracion;
        numProcesos++;
    }
    fclose(f);

    for (i = 1; i < numProcesos; i++) {
        aux = procesos[i];
        j = i - 1;
        while (j >= 0 && procesos[j].llegada > aux.llegada) {
            procesos[j + 1] = procesos[j];
            j--;
        }
        procesos[j + 1] = aux;
    }
    return 1;
}

int elegir_hueco(int tam, int algoritmo)
{
    int elegido = -1, i;

    for (i = 0; i < numParticiones; i++) {
        if (memoria[i].proceso != -1 || memoria[i].tam < tam)
            continue;
        if (elegido == -1)
            elegido = i;
        else if (algoritmo == PEOR_HUECO && memoria[i].tam > memoria[elegido].tam)
            elegido = i;
        else if (algoritmo == MEJOR_HUECO && memoria[i].tam < memoria[elegido].tam)
            elegido = i;
    }
    return elegido;
}

int asignar(int p, int algoritmo)
{
    int tam = procesos[p].tam;
    int idx = elegir_hueco(tam, algoritmo);
    int i;

    if (idx == -1)
        return 0;

    if (memoria[idx].tam > tam) {
        for (i = numParticiones; i > idx; i--)
            memoria[i] = memoria[i - 1];
        memoria[idx + 1].inicio  = memoria[idx].inicio + tam;
        memoria[idx + 1].tam     = memoria[idx].tam - tam;
        memoria[idx + 1].proceso = -1;
        memoria[idx].tam = tam;
        numParticiones++;
    }
    memoria[idx].proceso = p;
    return 1;
}

void liberar(int p)
{
    int i, j;

    for (i = 0; i < numParticiones; i++)
        if (memoria[i].proceso == p)
            memoria[i].proceso = -1;

    i = 0;
    while (i < numParticiones - 1) {
        if (memoria[i].proceso == -1 && memoria[i + 1].proceso == -1) {
            memoria[i].tam += memoria[i + 1].tam;
            for (j = i + 1; j < numParticiones - 1; j++)
                memoria[j] = memoria[j + 1];
            numParticiones--;
        } else {
            i++;
        }
    }
}

const char *estado(const Particion *p)
{
    return p->proceso == -1 ? "hueco" : procesos[p->proceso].nombre;
}

void escribir_estado(FILE *salida, int t)
{
    int i;

    fprintf(salida, "%d", t);
    for (i = 0; i < numParticiones; i++)
        fprintf(salida, " [%d %s %d]", memoria[i].inicio, estado(&memoria[i]), memoria[i].tam);
    fprintf(salida, "\n");
}

void dibujar(void)
{
    int i, ancho;

    for (i = 0; i < numParticiones; i++) {
        ancho = memoria[i].tam / UNIDAD * CELDA - 1;
        printf("|%-*.*s", ancho, ancho, estado(&memoria[i]));
    }
    printf("|\n");
}

void simular(int algoritmo, FILE *salida)
{
    int i, t, siguiente, cambios;

    memoria[0].inicio  = 0;
    memoria[0].tam     = MEMORIA;
    memoria[0].proceso = -1;
    numParticiones = 1;
    for (i = 0; i < numProcesos; i++)
        procesos[i].estado = PENDIENTE;

    for (;;) {
        siguiente = -1;
        for (i = 0; i < numProcesos; i++) {
            if (procesos[i].estado == PENDIENTE && (siguiente == -1 || procesos[i].llegada < siguiente))
                siguiente = procesos[i].llegada;
            if (procesos[i].estado == EN_MEMORIA && (siguiente == -1 || procesos[i].fin < siguiente))
                siguiente = procesos[i].fin;
        }
        if (siguiente == -1)
            break;
        t = siguiente;
        cambios = 0;

        for (i = 0; i < numProcesos; i++) {
            if (procesos[i].estado == EN_MEMORIA && procesos[i].fin <= t) {
                liberar(i);
                procesos[i].estado = TERMINADO;
                printf("t=%d  sale %s\n", t, procesos[i].nombre);
                cambios = 1;
            }
        }

        for (i = 0; i < numProcesos; i++)
            if (procesos[i].estado == PENDIENTE && procesos[i].llegada <= t)
                procesos[i].estado = EN_COLA;

        for (i = 0; i < numProcesos; i++) {
            if (procesos[i].estado == EN_COLA && asignar(i, algoritmo)) {
                procesos[i].estado = EN_MEMORIA;
                procesos[i].fin = t + procesos[i].duracion;
                printf("t=%d  entra %s\n", t, procesos[i].nombre);
                cambios = 1;
            }
        }

        if (cambios) {
            escribir_estado(salida, t);
            dibujar();
        }
    }
}

int main(int argc, char *argv[])
{
    char fichero[100] = "procesos.txt";
    char linea[32];
    int opcion;
    FILE *salida;

    if (argc > 1)
        snprintf(fichero, sizeof(fichero), "%s", argv[1]);

    for (;;) {
        printf("\n=== GESTOR DE MEMORIA ===\n");
        printf("1. Peor hueco\n2. Mejor hueco\n0. Salir\nOpcion: ");
        if (fgets(linea, sizeof(linea), stdin) == NULL)
            break;
        if (sscanf(linea, "%d", &opcion) != 1)
            opcion = -1;

        if (opcion == 0)
            break;
        if (opcion != PEOR_HUECO && opcion != MEJOR_HUECO) {
            printf("Opcion no valida\n");
            continue;
        }

        if (!leer_procesos(fichero)) {
            printf("No se puede abrir el fichero %s\n", fichero);
            continue;
        }
        salida = fopen("particiones.txt", "w");
        if (salida == NULL) {
            printf("No se puede crear particiones.txt\n");
            continue;
        }

        printf("\n--- %s ---\n", opcion == PEOR_HUECO ? "Peor hueco" : "Mejor hueco");
        simular(opcion, salida);
        fclose(salida);
        printf("\nResultado guardado en particiones.txt\n");
    }
    return 0;
}
