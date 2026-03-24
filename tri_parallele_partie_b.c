/**
 * ============================================================================
 * TP MPI N°3 : Tri Parallèle Pair/Impair - PARTIE B
 * ============================================================================
 * Description : Tri pair/impair parallèle pour un tableau de n éléments
 *               distribués sur p processus (cas n = m*p, m éléments par processus)
 *
 * Algorithme :
 * 1. Chaque processus trie ses m éléments localement (quicksort)
 * 2. p/2 itérations de phases paires et impaires
 * 3. À chaque phase, les processus voisins échangent leurs sous-listes
 * 4. Fusion triée des deux sous-listes
 * 5. Conservation de la première moitié ou deuxième moitié selon le rang
 *
 * Auteur : Expert Calcul Parallèle
 * Compilation : mpicc -O2 -Wall tri_parallele_partie_b.c -o tri_b
 * Exécution   : mpirun -np 4 ./tri_b
 * ============================================================================
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <mpi.h>

/* ============================================================================
 * MACROS ET CONSTANTES
 * ============================================================================ */

#define VERBOSE 1           /* Affichage détaillé (1) ou minimal (0) */
#define DEFAULT_M 2         /* Nombre d'éléments par processus (m) */
#define MAX_ARRAY_SIZE 1000 /* Taille maximale d'un tableau local */

/* ============================================================================
 * STRUCTURES DE DONNÉES
 * ============================================================================ */

/**
 * Structure pour gérer les sous-listes de chaque processus
 * - data : pointeur vers le tableau d'éléments
 * - size : nombre actuel d'éléments dans la liste
 * - capacity : capacité allouée du tableau
 */
typedef struct {
    int *data;
    int size;
    int capacity;
} LocalArray;

/* ============================================================================
 * GESTION MÉMOIRE
 * ============================================================================ */

/**
 * Crée une structure LocalArray avec une capacité donnée
 * @param capacity : capacité initiale du tableau
 * @return pointeur vers la structure nouvellement créée
 */
LocalArray* array_create(int capacity) {
    LocalArray *arr = (LocalArray *)malloc(sizeof(LocalArray));
    if (!arr) {
        fprintf(stderr, "Erreur: allocation mémoire failed pour LocalArray\n");
        MPI_Finalize();
        exit(EXIT_FAILURE);
    }
    
    arr->data = (int *)malloc(capacity * sizeof(int));
    if (!arr->data) {
        fprintf(stderr, "Erreur: allocation mémoire failed pour data\n");
        free(arr);
        MPI_Finalize();
        exit(EXIT_FAILURE);
    }
    
    arr->size = 0;
    arr->capacity = capacity;
    
    return arr;
}

/**
 * Redimensionne le tableau interne si nécessaire
 * @param arr : pointeur vers la structure LocalArray
 * @param new_size : nouvelle taille requise
 */
void array_resize(LocalArray *arr, int new_size) {
    if (new_size > arr->capacity) {
        int new_capacity = new_size * 2;  /* Double la capacité */
        int *new_data = (int *)realloc(arr->data, new_capacity * sizeof(int));
        
        if (!new_data) {
            fprintf(stderr, "Erreur: realloc failed\n");
            MPI_Finalize();
            exit(EXIT_FAILURE);
        }
        
        arr->data = new_data;
        arr->capacity = new_capacity;
    }
}

/**
 * Libère la mémoire associée à une structure LocalArray
 * @param arr : pointeur vers la structure à libérer
 */
void array_free(LocalArray *arr) {
    if (arr) {
        if (arr->data) free(arr->data);
        free(arr);
    }
}

/**
 * Ajoute un élément à la fin du tableau
 * @param arr : pointeur vers la structure LocalArray
 * @param value : valeur à ajouter
 */
void array_push(LocalArray *arr, int value) {
    array_resize(arr, arr->size + 1);
    arr->data[arr->size++] = value;
}

/**
 * Définit la taille du tableau (après réception de données MPI)
 * @param arr : pointeur vers la structure LocalArray
 * @param new_size : nouvelle taille
 */
void array_set_size(LocalArray *arr, int new_size) {
    array_resize(arr, new_size);
    arr->size = new_size;
}

/* ============================================================================
 * COMPARATEUR POUR QSORT
 * ============================================================================ */

int compare_ints(const void *a, const void *b) {
    return (*(int *)a - *(int *)b);
}

/* ============================================================================
 * FONCTIONS DE TRI LOCAL
 * ============================================================================ */

/**
 * Trie les éléments locaux du processus (quicksort via qsort standard)
 * Complexité : O(m log m) où m est le nombre d'éléments locaux
 *
 * @param arr : pointeur vers la structure LocalArray contenant les éléments
 * @param rank : rang du processus (pour l'affichage)
 */
void local_sort(LocalArray *arr, int rank) {
    if (arr->size <= 1) return;
    
    if (VERBOSE) {
        printf("[P%d] Tri local de %d éléments: [", rank, arr->size);
        for (int i = 0; i < arr->size; i++) {
            printf("%d%s", arr->data[i], (i < arr->size - 1) ? ", " : "");
        }
        printf("]\n");
    }
    
    qsort(arr->data, arr->size, sizeof(int), compare_ints);
    
    if (VERBOSE) {
        printf("[P%d] Après tri local: [", rank);
        for (int i = 0; i < arr->size; i++) {
            printf("%d%s", arr->data[i], (i < arr->size - 1) ? ", " : "");
        }
        printf("]\n");
    }
}

/* ============================================================================
 * FUSION TRIÉE (MERGE SORT)
 * ============================================================================ */

/**
 * Fusionne deux tableaux triés en un seul tableau trié
 * Les deux tableaux sources sont supposés être déjà triés.
 * Complexité : O(m1 + m2)
 *
 * @param arr1 : premier tableau trié
 * @param size1 : taille du premier tableau
 * @param arr2 : deuxième tableau trié
 * @param size2 : taille du deuxième tableau
 * @param result : pointeur vers le tableau résultant (doit être alloué)
 * @return taille du tableau fusionné
 */
int merge_sorted_arrays(int *arr1, int size1, int *arr2, int size2, int *result) {
    int i = 0, j = 0, k = 0;
    
    /* Fusion classique de deux tableaux triés */
    while (i < size1 && j < size2) {
        if (arr1[i] <= arr2[j]) {
            result[k++] = arr1[i++];
        } else {
            result[k++] = arr2[j++];
        }
    }
    
    /* Copie les éléments restants du premier tableau */
    while (i < size1) {
        result[k++] = arr1[i++];
    }
    
    /* Copie les éléments restants du deuxième tableau */
    while (j < size2) {
        result[k++] = arr2[j++];
    }
    
    return k;  /* Retourne la taille du tableau fusionné */
}

/* ============================================================================
 * COMMUNICATION ET ÉCHANGE
 * ============================================================================ */

/**
 * Envoie un tableau au processus voisin
 * @param arr : pointeur vers le tableau à envoyer
 * @param neighbor_rank : rang du processus destinataire
 * @param tag : tag MPI pour la communication
 */
void send_array(LocalArray *arr, int neighbor_rank, int tag) {
    /* Envoie d'abord la taille du tableau */
    MPI_Send(&arr->size, 1, MPI_INT, neighbor_rank, tag, MPI_COMM_WORLD);
    
    /* Puis envoie les données */
    if (arr->size > 0) {
        MPI_Send(arr->data, arr->size, MPI_INT, neighbor_rank, tag + 1, MPI_COMM_WORLD);
    }
}

/**
 * Reçoit un tableau du processus voisin
 * @param arr : pointeur vers la structure LocalArray pour stocker les données
 * @param neighbor_rank : rang du processus source
 * @param tag : tag MPI pour la communication
 */
void receive_array(LocalArray *arr, int neighbor_rank, int tag) {
    int size;
    
    /* Reçoit d'abord la taille du tableau */
    MPI_Recv(&size, 1, MPI_INT, neighbor_rank, tag, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    
    /* Redimensionne le tableau si nécessaire */
    array_set_size(arr, size);
    
    /* Reçoit ensuite les données */
    if (size > 0) {
        MPI_Recv(arr->data, size, MPI_INT, neighbor_rank, tag + 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    }
}

/* ============================================================================
 * ÉCHANGE ET COMPARE-EXCHANGE POUR LISTES
 * ============================================================================ */

/**
 * Effectue un échange bidirectionnel avec le voisin et fusionne les listes
 * 
 * Processus :
 * 1. Échange les sous-listes avec le voisin
 * 2. Fusionne les deux listes reçues (déjà triées)
 * 3. Garde la première moitié si rang < neighbor_rank
 * 4. Garde la deuxième moitié si rang > neighbor_rank
 *
 * @param local_arr : pointeur vers le tableau local (sera modifié)
 * @param rank : rang du processus courant
 * @param neighbor_rank : rang du processus voisin
 * @param iteration : numéro de l'itération (pour les tags MPI)
 */
void exchange_and_compare(LocalArray *local_arr, int rank, int neighbor_rank, int iteration) {
    LocalArray *neighbor_arr = array_create(MAX_ARRAY_SIZE);
    LocalArray *merged_arr = array_create(MAX_ARRAY_SIZE);
    
    int tag = iteration * 100;  /* Tags uniques par itération */
    
    if (VERBOSE) {
        printf("[P%d] Communication avec P%d (iteration %d)\n", rank, neighbor_rank, iteration);
        printf("[P%d]   Avant échange: [", rank);
        for (int i = 0; i < local_arr->size; i++) {
            printf("%d%s", local_arr->data[i], (i < local_arr->size - 1) ? ", " : "");
        }
        printf("]\n");
    }
    
    /* Communication : envoi simultané et réception */
    if (rank < neighbor_rank) {
        /* Envoie d'abord, puis reçoit */
        send_array(local_arr, neighbor_rank, tag);
        receive_array(neighbor_arr, neighbor_rank, tag + 10);
    } else {
        /* Reçoit d'abord, puis envoie */
        receive_array(neighbor_arr, neighbor_rank, tag);
        send_array(local_arr, neighbor_rank, tag);
    }
    
    /* Fusionne les deux tableaux triés */
    int merged_size = merge_sorted_arrays(local_arr->data, local_arr->size,
                                          neighbor_arr->data, neighbor_arr->size,
                                          merged_arr->data);
    
    if (VERBOSE) {
        printf("[P%d]   Après fusion: [", rank);
        for (int i = 0; i < merged_size; i++) {
            printf("%d%s", merged_arr->data[i], (i < merged_size - 1) ? ", " : "");
        }
        printf("]\n");
    }
    
    /* Détermine quelle moitié garder */
    int half = merged_size / 2;
    
    if (rank < neighbor_rank) {
        /* Garde la première moitié (éléments plus petits) */
        memcpy(local_arr->data, merged_arr->data, half * sizeof(int));
        local_arr->size = half;
        
        if (VERBOSE) {
            printf("[P%d]   Garde 1ère moitié: [", rank);
            for (int i = 0; i < local_arr->size; i++) {
                printf("%d%s", local_arr->data[i], (i < local_arr->size - 1) ? ", " : "");
            }
            printf("]\n");
        }
    } else {
        /* Garde la deuxième moitié (éléments plus grands) */
        memcpy(local_arr->data, merged_arr->data + half, (merged_size - half) * sizeof(int));
        local_arr->size = merged_size - half;
        
        if (VERBOSE) {
            printf("[P%d]   Garde 2ème moitié: [", rank);
            for (int i = 0; i < local_arr->size; i++) {
                printf("%d%s", local_arr->data[i], (i < local_arr->size - 1) ? ", " : "");
            }
            printf("]\n");
        }
    }
    
    /* Libère la mémoire temporaire */
    array_free(neighbor_arr);
    array_free(merged_arr);
}

/* ============================================================================
 * ALGORITHME PRINCIPAL : TRI PAIR/IMPAIR POUR LISTES
 * ============================================================================ */

/**
 * Effectue le tri pair/impair parallèle avec n = m*p
 * (m éléments par processus sur p processus)
 *
 * Algorithme :
 * 1. Chaque processus trie localement ses m éléments
 * 2. Pour k=0 à p/2-1 :
 *    - Phase paire : processus de rang pair échangent avec rang+1
 *    - Phase impaire : processus de rang impair échangent avec rang+1
 * 3. Après fusion, chaque processus garde la bonne moitié
 *
 * @param local_arr : pointeur vers le tableau local du processus
 * @param rank : rang du processus MPI
 * @param size : nombre total de processus
 */
void odd_even_sort_array(LocalArray *local_arr, int rank, int size) {
    int num_iterations = size / 2;
    
    if (rank == 0) {
        printf("\n╔═══════════════════════════════════════════════════════╗\n");
        printf("║     TRI PAIR/IMPAIR AVEC LISTES (n=m*p)              ║\n");
        printf("║     Processus: %d, Éléments par processus: %d       ║\n", 
               size, local_arr->size);
        printf("║     Itérations: %d                                  ║\n", num_iterations);
        printf("╚═══════════════════════════════════════════════════════╝\n\n");
    }
    
    /* Étape 1 : Tri local de chaque processus */
    local_sort(local_arr, rank);
    MPI_Barrier(MPI_COMM_WORLD);
    
    if (VERBOSE) {
        printf("[P%d] Après tri local: [", rank);
        for (int i = 0; i < local_arr->size; i++) {
            printf("%d%s", local_arr->data[i], (i < local_arr->size - 1) ? ", " : "");
        }
        printf("]\n\n");
    }
    
    /* Étape 2 : Itérations paires et impaires */
    for (int k = 0; k < num_iterations; k++) {
        
        if (VERBOSE && rank == 0) {
            printf("\n═══════ ITÉRATION %d ═══════\n", k);
        }
        
        /* ================================================================
         * PHASE PAIRE : Processus de rang pair (0, 2, 4, ...)
         * ================================================================ */
        if (rank % 2 == 0 && rank + 1 < size) {
            if (VERBOSE) {
                printf("[P%d] PHASE PAIRE: communication avec P%d\n", rank, rank + 1);
            }
            exchange_and_compare(local_arr, rank, rank + 1, k);
        } 
        else if (rank % 2 == 1 && rank > 0) {
            if (VERBOSE) {
                printf("[P%d] PHASE PAIRE: communication avec P%d\n", rank, rank - 1);
            }
            exchange_and_compare(local_arr, rank, rank - 1, k);
        }
        
        /* Barrière de synchronisation */
        MPI_Barrier(MPI_COMM_WORLD);
        
        /* ================================================================
         * PHASE IMPAIRE : Processus de rang impair (1, 3, 5, ...)
         * ================================================================ */
        if (rank % 2 == 1 && rank + 1 < size) {
            if (VERBOSE) {
                printf("[P%d] PHASE IMPAIRE: communication avec P%d\n", rank, rank + 1);
            }
            exchange_and_compare(local_arr, rank, rank + 1, k);
        }
        else if (rank % 2 == 0 && rank > 0 && rank + 1 < size) {
            if (VERBOSE) {
                printf("[P%d] PHASE IMPAIRE: communication avec P%d\n", rank, rank - 1);
            }
            exchange_and_compare(local_arr, rank, rank - 1, k);
        }
        
        /* Barrière de synchronisation */
        MPI_Barrier(MPI_COMM_WORLD);
    }
}

/* ============================================================================
 * VALIDATION ET AFFICHAGE
 * ============================================================================ */

/**
 * Rassemble et valide le tableau global trié
 * @param local_arr : pointeur vers le tableau local du processus
 * @param rank : rang du processus courant
 * @param size : nombre total de processus
 * @param total_elements : nombre total d'éléments
 * @return 1 si trié correctement, 0 sinon
 */
int validate_and_print_result(LocalArray *local_arr, int rank, int size, int total_elements) {
    int *global_array = NULL;
    int is_sorted = 1;
    
    /* Processus 0 alloue de la mémoire pour le tableau global */
    if (rank == 0) {
        global_array = (int *)malloc(total_elements * sizeof(int));
        if (!global_array) {
            fprintf(stderr, "[P0] Erreur allocation mémoire pour tableau global\n");
            return 0;
        }
    }
    
    /* Rassemble tous les éléments triés */
    int *recv_counts = NULL;
    int *displs = NULL;
    
    if (rank == 0) {
        recv_counts = (int *)malloc(size * sizeof(int));
        displs = (int *)malloc(size * sizeof(int));
        
        if (!recv_counts || !displs) {
            fprintf(stderr, "[P0] Erreur allocation pour recv_counts/displs\n");
            return 0;
        }
    }
    
    /* Collecte les tailles de chaque processus */
    MPI_Gather(&local_arr->size, 1, MPI_INT, recv_counts, 1, MPI_INT, 0, MPI_COMM_WORLD);
    
    if (rank == 0) {
        /* Calcule les déplacements */
        displs[0] = 0;
        for (int i = 1; i < size; i++) {
            displs[i] = displs[i - 1] + recv_counts[i - 1];
        }
    }
    
    /* Rassemble les données avec les déplacements */
    MPI_Gatherv(local_arr->data, local_arr->size, MPI_INT,
                global_array, recv_counts, displs, MPI_INT,
                0, MPI_COMM_WORLD);
    
    if (rank == 0) {
        printf("              RÉSULTAT FINAL                       \n");
        
        printf("Tableau global trié (%d éléments):\n[", total_elements);
        for (int i = 0; i < total_elements; i++) {
            if (i % 10 == 0 && i > 0) printf("\n ");
            printf("%d%s", global_array[i], (i < total_elements - 1) ? ", " : "");
        }
        printf("]\n\n");
        
        /* Validation : vérifie que le tableau est trié */
        for (int i = 0; i < total_elements - 1; i++) {
            if (global_array[i] > global_array[i + 1]) {
                is_sorted = 0;
                printf("✗ ERREUR: global_array[%d]=%d > global_array[%d]=%d\n",
                       i, global_array[i], i + 1, global_array[i + 1]);
                break;
            }
        }
        
        if (is_sorted) {
            printf("✓ SUCCÈS: Le tableau est correctement trié!\n");
        } else {
            printf("✗ ÉCHEC: Le tableau n'est pas correctement trié!\n");
        }
        printf("\n");
        
        /* Libère la mémoire */
        free(global_array);
        free(recv_counts);
        free(displs);
    }
    
    return is_sorted;
}

/* ============================================================================
 * FONCTION MAIN
 * ============================================================================ */

int main(int argc, char *argv[]) {
    int rank, size;
    int m = DEFAULT_M;  /* Nombre d'éléments par processus */
    
    /* Initialise MPI */
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    
    /* Parse les arguments de ligne de commande */
    if (argc > 1) {
        m = atoi(argv[1]);
        if (m <= 0) {
            if (rank == 0) {
                fprintf(stderr, "Erreur: m doit être positif (reçu: %d)\n", m);
            }
            MPI_Finalize();
            return EXIT_FAILURE;
        }
    }
    
    /* Vérifie que size (nombre de processus) est une puissance de 2 */
    if (size & (size - 1)) {
        if (rank == 0) {
            fprintf(stderr, "Attention: Le nombre de processus (%d) n'est pas une puissance de 2\n", size);
        }
    }
    
    /* Initialise le générateur de nombres aléatoires */
    srand(time(NULL) + rank);
    
    /* Crée le tableau local et le remplit avec des valeurs aléatoires */
    LocalArray *local_array = array_create(MAX_ARRAY_SIZE);
    
    for (int i = 0; i < m; i++) {
        int random_value = rand() % 100 + 1;  /* Valeur entre 1 et 100 */
        array_push(local_array, random_value);
    }
    
    int total_elements = size * m;
    
    if (rank == 0) {
        printf("  TP MPI N°3 : TRI PARALLÈLE PAIR/IMPAIR (PARTIE B)   \n");
        printf("  Configuration: n=%d, p=%d, m=%d éléments/processus \n",
               total_elements, size, m);
    }
    
    printf("[P%d] Valeurs initiales (%d éléments): [", rank, local_array->size);
    for (int i = 0; i < local_array->size; i++) {
        printf("%d%s", local_array->data[i], (i < local_array->size - 1) ? ", " : "");
    }
    printf("]\n\n");
    
    /* Synchronisation avant le tri */
    MPI_Barrier(MPI_COMM_WORLD);
    
    /* Lance l'algorithme de tri */
    odd_even_sort_array(local_array, rank, size);
    
    /* Valide et affiche le résultat */
    int result = validate_and_print_result(local_array, rank, size, total_elements);
    
    /* Libère la mémoire */
    array_free(local_array);
    
    /* Finalise MPI */
    MPI_Finalize();
    
    return (result == 1) ? EXIT_SUCCESS : EXIT_FAILURE;
}

