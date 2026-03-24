# MAKEFILE - TP MPI N°3 : Tri Parallèle Pair/Impair
# Description : Compilation et gestion des deux parties (A et B)
#
# Commandes disponibles :
#   make             : Compile les deux parties
#   make partie_a    : Compile uniquement la partie A
#   make partie_b    : Compile uniquement la partie B
#   make clean       : Supprime les exécutables et fichiers objets
#   make test_a      : Lance des tests pour la partie A
#   make test_b      : Lance des tests pour la partie B
#   make test_all    : Lance tous les tests
#   make help        : Affiche l'aide
# ============================================================================

# Compilateur MPI
MPICC = mpicc

# Flags de compilation
CFLAGS = -O2 -Wall -Wextra -std=c99 -pedantic
DEBUG_FLAGS = -g -O0 -DDEBUG

# Flags de linking
LDFLAGS = -lm

# ============================================================================
# CIBLES
# ============================================================================

# Cible par défaut : compile tout
all: partie_a partie_b

# ============================================================================
# PARTIE A : n = p (1 élément par processus)
# ============================================================================

partie_a: tri_parallele_partie_a.c
	@echo " Compilation PARTIE A (n = p) "
	$(MPICC) $(CFLAGS) -o tri_a tri_parallele_partie_a.c $(LDFLAGS)
	@echo " Compilation réussie : tri_a"
	@echo ""

# ============================================================================
# PARTIE B : n = m*p (m éléments par processus)
# ============================================================================

partie_b: tri_parallele_partie_b.c
	@echo "Compilation PARTIE B (n = m*p)"
	$(MPICC) $(CFLAGS) -o tri_b tri_parallele_partie_b.c $(LDFLAGS)
	@echo "Compilation réussie : tri_b"
	@echo ""

# ============================================================================
# TESTS
# ============================================================================

test_a: partie_a
	@echo "Tests PARTIE A                                     "
	@echo ""
	@echo "Test 1 : 2 processus, 2 éléments"
	mpirun -np 2 ./tri_a
	@echo ""
	@echo "Test 2 : 4 processus, 4 éléments"
	mpirun -np 4 ./tri_a
	@echo ""
	@echo "Test 3 : 8 processus, 8 éléments"
	mpirun -np 8 ./tri_a
	@echo ""

test_b: partie_b
	@echo "Tests PARTIE B "
	@echo ""
	@echo "Test 1 : 2 processus, 2 éléments par processus (n=4)"
	mpirun -np 2 ./tri_b 2
	@echo ""
	@echo "Test 2 : 4 processus, 2 éléments par processus (n=8)"
	mpirun -np 4 ./tri_b 2
	@echo ""
	@echo "Test 3 : 4 processus, 5 éléments par processus (n=20)"
	mpirun -np 4 ./tri_b 5
	@echo ""
	@echo "Test 4 : 8 processus, 3 éléments par processus (n=24)"
	mpirun -np 8 ./tri_b 3
	@echo ""

test_all: test_a test_b
	@echo "TOUS LES TESTS COMPLÉTÉS AVEC SUCCÈS "

# ============================================================================
# NETTOYAGE
# ============================================================================

clean:
	@echo "Nettoyage des fichiers compilés..."
	rm -f tri_a tri_b *.o
	@echo "Nettoyage complété"

# ============================================================================
# AIDE
# ============================================================================

help:
	@echo "TP MPI N°3 : Tri Parallèle Pair/Impair           "
	@echo ""
	@echo "Commandes disponibles :"
	@echo ""
	@echo "  Compilation :"
	@echo "    make                 : Compile parties A et B"
	@echo "    make partie_a        : Compile uniquement partie A"
	@echo "    make partie_b        : Compile uniquement partie B"
	@echo "    make clean           : Supprime les fichiers compilés"
	@echo ""
	@echo "  Tests :"
	@echo "    make test_a          : Lance les tests partie A"
	@echo "    make test_b          : Lance les tests partie B"
	@echo "    make test_all        : Lance tous les tests"
	@echo ""
	@echo "  Autres :"
	@echo "    make help            : Affiche cette aide"
	@echo ""
	@echo "Exécution manuelle :"
	@echo ""
	@echo "  PARTIE A (n=p) :"
	@echo "    mpirun -np 4 ./tri_a"
	@echo ""
	@echo "  PARTIE B (n=m*p) :"
	@echo "    mpirun -np 4 ./tri_b 2  (4 processus, 2 éléments par processus)"
	@echo ""

.PHONY: all partie_a partie_b clean test_a test_b test_all help