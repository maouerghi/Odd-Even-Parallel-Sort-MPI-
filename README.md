# TP MPI N°3 : Tri Parallèle Pair/Impair - Documentation Complète

## Table des matières

1. [Vue d'ensemble](#vue-densemble)
2. [Architecture générale](#architecture-générale)
3. [Partie A : Tri pair/impair simple (n = p)](#partie-a)
4. [Partie B : Tri pair/impair avec listes (n = m*p)](#partie-b)
5. [Compilation et exécution](#compilation-et-exécution)
6. [Tests et validation](#tests-et-validation)

---

## Vue d'ensemble

Ce projet implémente l'**algorithme pair/impair de tri parallèle** sur p processus MPI distribués. L'algorithme combine:
- **Communication locale** entre processus voisins
- **Communication collective** avec MPI_Gather et MPI_Barrier
- **Synchronisation par barrières** pour coordonner les phases paires et impaires

### Complexité

- **Temps** : O(n log n) par processus (tri local) + O(p log p × m) pour les phases d'échange
- **Communication** : O(p × m) éléments échangés par itération
- **Mémoire** : O(m) par processus (local) + temporaire pour fusion

---

## Architecture générale

### Structure du projet

```
.
├── tri_parallele_partie_a.c    # Implémentation simple (n = p)
├── tri_parallele_partie_b.c    # Implémentation avancée (n = m*p)
├── Makefile                     # Compilation et tests
├── test_suite.sh               # Suite de tests automatisés
└── README.md                   # Cette documentation
```

### Flux d'exécution global

```
┌─────────────────────────────────────────────────┐
│           MPI_Init() - Initialisation            │
├─────────────────────────────────────────────────┤
│ Génération de données aléatoires par processus  │
├─────────────────────────────────────────────────┤
│     Tri local (quicksort via qsort)             │
├─────────────────────────────────────────────────┤
│ for k = 0 to p/2 - 1:                          │
│   Phase paire: échange avec voisin pair+1      │
│   Fusion triée + garde moitié appropriée       │
│   Barrière de synchronisation                  │
│   Phase impaire: échange avec voisin impair+1  │
│   Fusion triée + garde moitié appropriée       │
│   Barrière de synchronisation                  │
├─────────────────────────────────────────────────┤
│ Rassemblement (MPI_Gather) et validation       │
├─────────────────────────────────────────────────┤
│           MPI_Finalize() - Fermeture            │
└─────────────────────────────────────────────────┘
```

---

## Partie A : Tri pair/impair simple (n = p)

### Description

**Cas d'utilisation** : Chaque processus possède exactement **1 élément** à trier.

**Avantage** : Permet de comprendre la structure d'échange sans complexité de gestion mémoire.

### Algorithme détaillé

#### Phase paire (k % 2 == 0)

```
Iteration k=0:
  P0 ↔ P1  (échange et compare)
  P2 ↔ P3
  Barrière

Iteration k=1:
  P1 ↔ P2  (échange et compare)
  Barrière
```

#### Phase impaire (k % 2 == 1)

```
  P1 ↔ P2  (échange et compare)
  Barrière
```

### Fonction clé : `compare_exchange()`

```c
void compare_exchange(int *local_value, int neighbor_value, 
                      int process_rank, int neighbor_rank) {
    int min_val = (*local_value < neighbor_value) ? *local_value : neighbor_value;
    int max_val = (*local_value > neighbor_value) ? *local_value : neighbor_value;
    
    // Processus de rang inférieur garde le minimum
    if (process_rank < neighbor_rank) {
        *local_value = min_val;
    } else {
        *local_value = max_val;
    }
}
```

### Communication MPI

```
Processus pair (rang < neighbor_rank):
  1. MPI_Send(value à neighbor)
  2. MPI_Recv(value du neighbor)
  3. Garde le minimum

Processus impair (rang > neighbor_rank):
  1. MPI_Recv(value du neighbor)
  2. MPI_Send(value à neighbor)
  3. Garde le maximum
```

**Détail important** : L'ordre Envoi/Réception diffère selon le rang pour éviter les deadlocks.

### Exemple d'exécution (p=4)

```
Initial:        [5, 4, 2, 3]
                 P0 P1 P2 P3

k=0, Phase paire:
P0↔P1: 5,4 → min=4(P0), max=5(P1)  [4, 5, 2, 3]
P2↔P3: 2,3 → min=2(P2), max=3(P3)  [4, 5, 2, 3]

k=0, Phase impaire:
P1↔P2: 5,2 → min=2(P1), max=5(P2)  [4, 2, 5, 3]

k=1, Phase paire:
P0↔P1: 4,2 → min=2(P0), max=4(P1)  [2, 4, 5, 3]
P2↔P3: 5,3 → min=3(P2), max=5(P3)  [2, 4, 3, 5]

k=1, Phase impaire:
P1↔P2: 4,3 → min=3(P1), max=4(P2)  [2, 3, 4, 5]

Final (trié):   [2, 3, 4, 5]
```

---

## Partie B : Tri pair/impair avec listes (n = m*p)

### Description

**Cas d'utilisation** : Chaque processus possède **m éléments** à trier.

**Défi** : Gestion dynamique de la mémoire, fusion de listes triées, communication de tableaux variables.

### Architecture modulaire

#### Structure `LocalArray`

```c
typedef struct {
    int *data;      // Pointeur vers le tableau d'éléments
    int size;       // Nombre courant d'éléments
    int capacity;   // Capacité allouée
} LocalArray;
```

**Avantages** :
- Gestion flexible de la taille
- Redimensionnement dynamique
- Encapsulation des opérations

#### Opérations sur LocalArray

| Fonction | Rôle | Complexité |
|----------|------|-----------|
| `array_create()` | Crée et alloue une structure | O(1) |
| `array_free()` | Libère la mémoire | O(1) |
| `array_resize()` | Redimensionne si nécessaire | O(n) amorti |
| `array_push()` | Ajoute un élément | O(1) amorti |
| `array_set_size()` | Définit la taille directement | O(n) |

### Algorithme : Tri pair/impair avec fusion

#### Étape 1 : Tri local

Chaque processus trie ses m éléments avec `qsort()`:

```c
qsort(arr->data, arr->size, sizeof(int), compare_ints);
```

**Complexité** : O(m log m) par processus

#### Étape 2 : Itérations avec échange et fusion

Pour k = 0 à p/2 - 1:

**Phase paire** (k % 2 == 0):
- Processus de rang pair (0, 2, 4, ...) échangent avec rang+1
- Processus de rang impair (1, 3, 5, ...) échangent avec rang-1

**Phase impaire** (k % 2 == 0):
- Processus de rang impair (1, 3, 5, ...) échangent avec rang+1
- Processus de rang pair (2, 4, 6, ...) échangent avec rang-1

### Fonction clé : `exchange_and_compare()`

```c
void exchange_and_compare(LocalArray *local_arr, int rank, 
                          int neighbor_rank, int iteration)
```

**Étapes** :

1. **Envoi bidirectionnel des sous-listes**
   - Si `rank < neighbor_rank` : Envoi d'abord, puis réception
   - Sinon : Réception d'abord, puis envoi

2. **Fusion triée des deux listes**
   ```c
   int merged_size = merge_sorted_arrays(
       local_arr->data, local_arr->size,
       neighbor_arr->data, neighbor_arr->size,
       merged_arr->data);
   ```

3. **Partition de la liste fusionnée**
   - Processus de rang inférieur : garde **première moitié** (éléments plus petits)
   - Processus de rang supérieur : garde **deuxième moitié** (éléments plus grands)

### Fusion triée : `merge_sorted_arrays()`

**Principe** : Algorithme classique de fusion du mergesort

```
Entrées : arr1[0..size1-1] et arr2[0..size2-1] (triés)
Sortie : result[0..size1+size2-1] (trié)

i = 0, j = 0, k = 0
while i < size1 AND j < size2:
    if arr1[i] <= arr2[j]:
        result[k++] = arr1[i++]
    else:
        result[k++] = arr2[j++]

Copier éléments restants
```

**Complexité** : O(m1 + m2)

### Communication MPI

#### Envoi d'un tableau

```c
void send_array(LocalArray *arr, int neighbor_rank, int tag) {
    // Envoie la taille
    MPI_Send(&arr->size, 1, MPI_INT, neighbor_rank, tag, MPI_COMM_WORLD);
    
    // Envoie les données
    if (arr->size > 0) {
        MPI_Send(arr->data, arr->size, MPI_INT, neighbor_rank, tag+1, MPI_COMM_WORLD);
    }
}
```

#### Réception d'un tableau

```c
void receive_array(LocalArray *arr, int neighbor_rank, int tag) {
    int size;
    
    // Reçoit la taille
    MPI_Recv(&size, 1, MPI_INT, neighbor_rank, tag, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    
    // Redimensionne et reçoit les données
    array_set_size(arr, size);
    if (size > 0) {
        MPI_Recv(arr->data, size, MPI_INT, neighbor_rank, tag+1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    }
}
```

### Exemple d'exécution (p=4, m=2, n=8)

```
Initial:  [1,5|4,8|2,9|3,7]
           P0  P1  P2  P3

Tri local: [1,5|4,8|2,9|3,7]

k=0, Phase paire:
P0↔P1: [1,5] + [4,8] → merge [1,4,5,8]
       P0 garde [1,4], P1 garde [5,8]
       Résultat: [1,4|5,8|2,9|3,7]
       
P2↔P3: [2,9] + [3,7] → merge [2,3,7,9]
       P2 garde [2,3], P3 garde [7,9]
       Résultat: [1,4|5,8|2,3|7,9]

k=0, Phase impaire:
P1↔P2: [5,8] + [2,3] → merge [2,3,5,8]
       P1 garde [2,3], P2 garde [5,8]
       Résultat: [1,4|2,3|5,8|7,9]

k=1, Phase paire:
P0↔P1: [1,4] + [2,3] → merge [1,2,3,4]
       P0 garde [1,2], P1 garde [3,4]
       Résultat: [1,2|3,4|5,8|7,9]
       
P2↔P3: [5,8] + [7,9] → merge [5,7,8,9]
       P2 garde [5,7], P3 garde [8,9]
       Résultat: [1,2|3,4|5,7|8,9]

k=1, Phase impaire:
P1↔P2: [3,4] + [5,7] → merge [3,4,5,7]
       P1 garde [3,4], P2 garde [5,7]
       Résultat: [1,2|3,4|5,7|8,9]

Final (trié): [1,2,3,4,5,7,8,9]
```

---

## Compilation et exécution

### Prérequis

- **Compilateur MPI** : OpenMPI ou MPICH
- **GNU Make**
- **Bash** (pour les scripts)
- Minimum 2 processeurs (ou OpenMPI en mode single-host)

### Installation de MPI (si nécessaire)

**Ubuntu/Debian:**
```bash
sudo apt-get install openmpi-bin openmpi-dev libopenmpi-dev
```

**CentOS/RHEL:**
```bash
sudo yum install openmpi openmpi-devel
```

**macOS:**
```bash
brew install open-mpi
```

### Compilation

#### Avec Makefile (recommandé)

```bash
# Compile les deux parties
make

# Compile uniquement la partie A
make partie_a

# Compile uniquement la partie B
make partie_b

# Affiche l'aide
make help
```

#### Compilation manuelle

```bash
# Partie A
mpicc -O2 -Wall -Wextra -std=c99 -o tri_a tri_parallele_partie_a.c

# Partie B
mpicc -O2 -Wall -Wextra -std=c99 -o tri_b tri_parallele_partie_b.c

# Avec debugging
mpicc -g -O0 -Wall -DDEBUG -o tri_a_debug tri_parallele_partie_a.c
```

### Exécution

#### Partie A (n = p)

```bash
# 2 processus
mpirun -np 2 ./tri_a

# 4 processus
mpirun -np 4 ./tri_a

# 8 processus
mpirun -np 8 ./tri_a

# Avec contrôle des processeurs (local)
mpirun --bind-to core -np 4 ./tri_a
```

#### Partie B (n = m*p)

```bash
# 4 processus, 2 éléments chacun (total: 8)
mpirun -np 4 ./tri_b 2

# 4 processus, 5 éléments chacun (total: 20)
mpirun -np 4 ./tri_b 5

# 8 processus, 3 éléments chacun (total: 24)
mpirun -np 8 ./tri_b 3

# Sans argument (utilise DEFAULT_M = 2)
mpirun -np 4 ./tri_b
```

#### Exécution sur cluster distant

```bash
# Via SSH (OpenMPI)
mpirun -np 4 -host node1,node2 -wdir /path/to/exec ./tri_a

# Avec hostfile
mpirun -np 8 -hostfile machines.txt ./tri_b 3
```

---

## Tests et validation

### Utilisation de Makefile pour les tests

```bash
# Tests de la partie A uniquement
make test_a

# Tests de la partie B uniquement
make test_b

# Tous les tests
make test_all

# Nettoyage
make clean
```

### Script de test exhaustif

```bash
# Rendre exécutable
chmod +x test_suite.sh

# Lancer la suite complète
./test_suite.sh
```

**La suite teste** :
- Compilation complète
- Vérification des dépendances
- Partie A avec p=2, 4, 8, 16 processus
- Partie B avec différentes combinaisons (p, m):
  - (2,1), (2,2), (4,2), (4,5), (8,2), (8,3), (4,10)

### Sortie attendue

```
✓ [Iteration k=...] Etat global: [elem1, elem2, ...]
✓ SUCCÈS: Le tableau est correctement trié!
```

### Validation interne

**Dans le code** :
```c
// Vérifie que le tableau est trié
for (int i = 0; i < size - 1; i++) {
    if (global_array[i] > global_array[i + 1]) {
        is_sorted = 0;
        printf("✗ ERREUR: global_array[%d]=%d > global_array[%d]=%d\n", 
               i, global_array[i], i + 1, global_array[i + 1]);
    }
}
```

### Affichage détaillé avec VERBOSE=1

**Activé par défaut** : Affiche chaque étape de l'algorithme

```c
#define VERBOSE 1  // Dans le code source
```

Pour désactiver le verbose:
```c
#define VERBOSE 0
```

---

## Concepts clés en calcul parallèle

### 1. Communication locale vs collective

| Type | Exemple | Avantage |
|------|---------|----------|
| **Locale** | `MPI_Send/Recv` | Flexibilité, bas latency |
| **Collective** | `MPI_Gather`, `MPI_Barrier` | Synchronisation globale |

### 2. Barrières de synchronisation

```c
MPI_Barrier(MPI_COMM_WORLD);  // Tous les processus attendent ici
```

**Rôle** : Assurer que phase paire se termine avant phase impaire

**Coût** : O(log p) pour arbre de réduction

### 3. Éviter les deadlocks

**Problem courant** :
```c
// DEADLOCK: P0 et P1 attendent tous les deux un envoi avant réception
MPI_Recv(&x, 1, MPI_INT, 1, 0, MPI_COMM_WORLD, &status);
MPI_Send(&y, 1, MPI_INT, 1, 0, MPI_COMM_WORLD);
```

**Solution** : Ordres différenciés par rang
```c
if (rank < neighbor_rank) {
    MPI_Send(...);  // P0 envoie d'abord
    MPI_Recv(...);  // puis reçoit
} else {
    MPI_Recv(...);  // P1 reçoit d'abord
    MPI_Send(...);  // puis envoie
}
```

### 4. Complexité de communication

**Par itération** :
- Échanges : p/2 paires de processus
- Éléments par échange : m (moyenne après fusion)
- Coût total : O(p × m) transferts d'éléments

**Phase de fusion** :
- O(2m) = O(m) comparaisons par paire
- O(m) pour rassembler avec MPI_Gather

---





### 4. Synchronisation

**Utiliser `MPI_Barrier()`** :
- Entre phases (paire et impaire)
- Avant validation globale

**Coût** : O(log p) en arbre de réduction




---

## Structure du code 

### Principes appliqués

1. **Modularité** : Fonctions petites et réutilisables
2. **Clarté** : Noms explicites, commentaires détaillés
3. **Robustesse** : Vérification d'erreurs, allocation sûre
4. **Documentation** : En-têtes complets pour chaque fonction
5. **Testabilité** : Code facile à tester isolément

### Sections principales

```
├─ Macros et constantes
├─ Structures de données
├─ Gestion mémoire
├─ Comparateurs
├─ Tri local
├─ Fusion triée
├─ Communication MPI
├─ Échange et compare-exchange
├─ Algorithme principal
├─ Validation
└─ Main
```

### Taille et performance

| Fichier | Lignes | Complexité |
|---------|--------|-----------|
| tri_a.c | ~450 | Moyenne |
| tri_b.c | ~700 | Élevée |
| Makefile | ~120 | Simple |
| test_suite.sh | ~200 | Moyenne |

---

## Fichiers livrés

```
tri_parallele_partie_a.c      (450 lignes)
tri_parallele_partie_b.c      (700 lignes)
Makefile                      (120 lignes)
test_suite.sh                 (200 lignes)
```




## Conclusion

Ce projet démontre les **concepts fondamentaux du calcul parallèle** :
- ✓ Communication point-à-point
- ✓ Communication collective
- ✓ Synchronisation
- ✓ Gestion mémoire distribuée
- ✓ Algorithme parallèle

