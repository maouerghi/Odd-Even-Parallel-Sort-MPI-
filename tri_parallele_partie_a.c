/**
 * TP MPI N°3 : Tri Parallèle Pair/Impair - PARTIE A
 * Description : Tri pair/impair parallèle pour un tableau de n éléments
 *               distribués sur p processus (cas n = p, 1 élément par processus)
 * Compilation : mpicc -O2 -Wall tri_parallele_partie_a.c -o tri_a
 * Exécution   : mpirun -np 4 ./tri_a
 */

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <mpi.h>

/* ============================================================================
 * MACROS ET CONSTANTES
 * ============================================================================ */

#define VERBOSE 1  /* Affichage détaillé (1) ou minimal (0) */

/* ============================================================================
 * FONCTIONS UTILITAIRES
 * ============================================================================ */

/**
 * Affiche un message avec le rank du processus
 * @param rank : rang du processus MPI
 * @param message : message à afficher
 * @param value : valeur associée au message
 */
void print_debug(int rank, const char *message, int value) {
    if (VERBOSE) {
        printf("[P%d] %s: %d\n", rank, message, value);
    }
}

/**
 * Affiche l'état actuel de l'algorithme
 * @param rank : rang du processus
 * @param iteration : numéro de l'itération actuelle
 * @param phase : numéro de la phase (0=paire, 1=impaire)
 * @param local_value : valeur locale du processus
 */
void print_iteration_state(int rank, int iteration, int phase, int local_value) {
    if (VERBOSE) {
        const char *phase_name = (phase == 0) ? "PAIRE" : "IMPAIRE";
        printf("[P%d] Iteration k=%d, Phase %s, Valeur locale=%d\n", 
               rank, iteration, phase_name, local_value);
    }
}

/**
 * Échange et trie deux valeurs (opération compare-exchange)
 * Si process_rank est pair et neighbor_rank > process_rank,
 * le processus garde le minimum et envoie le maximum au voisin.
 * Sinon, il reçoit le maximum et garde le minimum après tri-fusion.
 *
 * @param local_value : pointeur vers la valeur locale (modifiée)
 * @param neighbor_value : valeur reçue du voisin
 * @param process_rank : rang du processus courant
 * @param neighbor_rank : rang du voisin
 */
void compare_exchange(int *local_value, int neighbor_value, 
                      int process_rank, int neighbor_rank) {
    int min_val = (*local_value < neighbor_value) ? *local_value : neighbor_value;
    int max_val = (*local_value > neighbor_value) ? *local_value : neighbor_value;
    
    /* Si le processus courant a un rang inférieur, il garde le minimum */
    if (process_rank < neighbor_rank) {
        *local_value = min_val;
    } else {
        *local_value = max_val;
    }
}

/**
 * Affiche le tableau global en le rassemblant sur le processus root
 * @param rank : rang du processus courant
 * @param size : nombre total de processus
 * @param local_value : valeur locale du processus
 * @param iteration : numéro de l'itération (pour l'affichage)
 */
void print_global_state(int rank, int size, int local_value, int iteration) {
    if (!VERBOSE) return;
    
    int *global_array = NULL;
    
    if (rank == 0) {
        global_array = (int *)malloc(size * sizeof(int));
        if (!global_array) {
            fprintf(stderr, "[P0] Erreur allocation mémoire pour le tableau global\n");
            return;
        }
    }
    
    /* Rassemble les valeurs de tous les processus sur le processus 0 */
    MPI_Gather(&local_value, 1, MPI_INT, 
               global_array, 1, MPI_INT, 
               0, MPI_COMM_WORLD);
    
    if (rank == 0) {
        printf("\n[Iteration %d] Etat global: [", iteration);
        for (int i = 0; i < size; i++) {
            printf("%d%s", global_array[i], (i < size - 1) ? ", " : "");
        }
        printf("]\n\n");
        free(global_array);
    }
}

/* ============================================================================
 * ALGORITHME PRINCIPAL : TRI PAIR/IMPAIR
 * ============================================================================ */

/**
 * Effectue le tri pair/impair parallèle avec n = p (1 élément par processus)
 *
 * Algorithme :
 * - Phase 0 (paire) : les processus de rang pair (0, 2, 4, ...)
 *   communiquent avec leurs voisins de rang pair+1 (1, 3, 5, ...)
 * - Phase 1 (impaire) : les processus de rang impair (1, 3, 5, ...)
 *   communiquent avec leurs voisins de rang impair+1 (2, 4, 6, ...)
 * - Nombre d'itérations : size/2 (où size = nombre de processus = n)
 *
 * @param local_value : pointeur vers la valeur locale du processus
 * @param rank : rang du processus MPI
 * @param size : nombre total de processus
 */
void odd_even_sort(int *local_value, int rank, int size) {
    int neighbor_rank;
    int neighbor_value;
    int num_iterations = size / 2;
    
    printf("[P%d] Début du tri pair/impair (n=%d, p=%d)\n", rank, size, size);
    print_global_state(rank, size, *local_value, -1);
    
    /* Boucle principale : n/2 itérations */
    for (int k = 0; k < num_iterations; k++) {
        
        /* ================================================================
         * PHASE 0 (PAIRE) : Processus de rang pair communiquent
         * ================================================================ */
        if (k % 2 == 0) {
            if (rank % 2 == 0) {  /* Processus de rang pair */
                neighbor_rank = rank + 1;
                
                if (neighbor_rank < size) {  /* Vérifier que le voisin existe */
                    /* ENVOI de la valeur locale au voisin */
                    MPI_Send(local_value, 1, MPI_INT, neighbor_rank, 0, MPI_COMM_WORLD);
                    
                    /* RÉCEPTION de la valeur du voisin */
                    MPI_Recv(&neighbor_value, 1, MPI_INT, neighbor_rank, 0, 
                             MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                    
                    /* COMPARE-EXCHANGE : garde le min, envoie le max */
                    compare_exchange(local_value, neighbor_value, rank, neighbor_rank);
                    
                    print_iteration_state(rank, k, 0, *local_value);
                }
            } 
            else if (rank % 2 == 1 && rank < size - 1) {  /* Processus de rang impair */
                neighbor_rank = rank - 1;
                
                /* RÉCEPTION de la valeur du voisin */
                MPI_Recv(&neighbor_value, 1, MPI_INT, neighbor_rank, 0, 
                         MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                
                /* ENVOI de la valeur locale au voisin */
                MPI_Send(local_value, 1, MPI_INT, neighbor_rank, 0, MPI_COMM_WORLD);
                
                /* COMPARE-EXCHANGE : garde le min ou max selon le rang */
                compare_exchange(local_value, neighbor_value, rank, neighbor_rank);
                
                print_iteration_state(rank, k, 0, *local_value);
            }
        }
        
        /* Barrière de synchronisation entre les phases */
        MPI_Barrier(MPI_COMM_WORLD);
        
        /* ================================================================
         * PHASE 1 (IMPAIRE) : Processus de rang impair communiquent
         * ================================================================ */
        if (k % 2 == 0) {
            if (rank % 2 == 1 && rank < size - 1) {  /* Processus de rang impair */
                neighbor_rank = rank + 1;
                
                /* ENVOI de la valeur locale au voisin */
                MPI_Send(local_value, 1, MPI_INT, neighbor_rank, 0, MPI_COMM_WORLD);
                
                /* RÉCEPTION de la valeur du voisin */
                MPI_Recv(&neighbor_value, 1, MPI_INT, neighbor_rank, 0, 
                         MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                
                /* COMPARE-EXCHANGE : garde le min */
                compare_exchange(local_value, neighbor_value, rank, neighbor_rank);
                
                print_iteration_state(rank, k, 1, *local_value);
            }
            else if (rank % 2 == 0 && rank > 0 && rank < size - 1) {  /* Processus de rang pair */
                neighbor_rank = rank - 1;
                
                /* RÉCEPTION de la valeur du voisin */
                MPI_Recv(&neighbor_value, 1, MPI_INT, neighbor_rank, 0, 
                         MPI_COMM_WORLD, MPI_STATUS_IGNORE);
                
                /* ENVOI de la valeur locale au voisin */
                MPI_Send(local_value, 1, MPI_INT, neighbor_rank, 0, MPI_COMM_WORLD);
                
                /* COMPARE-EXCHANGE */
                compare_exchange(local_value, neighbor_value, rank, neighbor_rank);
                
                print_iteration_state(rank, k, 1, *local_value);
            }
        }
        
        /* Barrière de synchronisation après chaque itération */
        MPI_Barrier(MPI_COMM_WORLD);
        print_global_state(rank, size, *local_value, k);
    }
    
    printf("[P%d] Fin du tri pair/impair, valeur finale: %d\n", rank, *local_value);
}

/**
 * Valide que le résultat est correctement trié
 * @param rank : rang du processus courant
 * @param size : nombre total de processus
 * @param local_value : valeur locale du processus
 * @return 1 si trié correctement, 0 sinon
 */
int validate_sort(int rank, int size, int local_value) {
    int *global_array = NULL;
    int is_sorted = 1;
    
    if (rank == 0) {
        global_array = (int *)malloc(size * sizeof(int));
        if (!global_array) {
            fprintf(stderr, "[P0] Erreur allocation mémoire\n");
            return 0;
        }
    }
    
    MPI_Gather(&local_value, 1, MPI_INT, 
               global_array, 1, MPI_INT, 
               0, MPI_COMM_WORLD);
    
    if (rank == 0) {
        printf("\n===== VALIDATION DU TRI =====\n");
        printf("Tableau trié final: [");
        for (int i = 0; i < size; i++) {
            printf("%d%s", global_array[i], (i < size - 1) ? ", " : "");
        }
        printf("]\n");
        
        /* Vérifie que le tableau est trié */
        for (int i = 0; i < size - 1; i++) {
            if (global_array[i] > global_array[i + 1]) {
                is_sorted = 0;
                printf("ERREUR: Element %d > Element %d\n", 
                       global_array[i], global_array[i + 1]);
                break;
            }
        }
        
        if (is_sorted) {
            printf("✓ SUCCÈS: Le tableau est correctement trié!\n");
        } else {
            printf("✗ ÉCHEC: Le tableau n'est pas correctement trié!\n");
        }
        printf("=============================\n\n");
        
        free(global_array);
    }
    
    return is_sorted;
}

/* ============================================================================
 * FONCTION MAIN
 * ============================================================================ */

int main(int argc, char *argv[]) {
    int rank, size;
    int local_value;
    
    /* Initialise MPI */
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    
    /* Initialise le générateur de nombres aléatoires */
    srand(time(NULL) + rank);
    
    /* Génère une valeur aléatoire pour chaque processus */
    local_value = rand() % 100 + 1;  /* Valeur entre 1 et 100 */
    
    if (rank == 0) {
        printf("  TP MPI N°3 : TRI PARALLÈLE PAIR/IMPAIR (PARTIE A) \n");
        printf(" Configuration: n=%d éléments, p=%d processus       \n", 
               size, size);
    }
    
    printf("[P%d] Valeur initiale générée: %d\n", rank, local_value);
    MPI_Barrier(MPI_COMM_WORLD);
    
    /* Lance l'algorithme de tri */
    odd_even_sort(&local_value, rank, size);
    
    /* Valide le résultat */
    validate_sort(rank, size, local_value);
    
    /* Finalise MPI */
    MPI_Finalize();
    
    return EXIT_SUCCESS;
}

