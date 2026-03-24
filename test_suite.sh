#!/bin/bash

# ============================================================================
# SCRIPT DE TEST EXHAUSTIF - TP MPI N°3
# ============================================================================
# Description : Lance des tests complets avec différentes configurations
# Auteur : Expert Calcul Parallèle
# Utilisation : ./test_suite.sh
# ============================================================================

set -e  # Arrête le script au premier erreur

# Couleurs pour l'affichage
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
BOLD='\033[1m'
NC='\033[0m'  # No Color

# ============================================================================
# FONCTIONS
# ============================================================================

print_header() {
    echo -e "${BLUE}${BOLD}"
    echo "╔════════════════════════════════════════════════════════╗"
    echo "║ $1"
    echo "╚════════════════════════════════════════════════════════╝"
    echo -e "${NC}"
}

print_subheader() {
    echo -e "${YELLOW}${BOLD}► $1${NC}"
}

print_success() {
    echo -e "${GREEN}✓ $1${NC}"
}

print_error() {
    echo -e "${RED}✗ $1${NC}"
}

print_info() {
    echo -e "${BLUE}ℹ $1${NC}"
}

run_test() {
    local test_name=$1
    local executable=$2
    local num_processes=$3
    local param=${4:-""}
    
    print_subheader "Test: $test_name"
    echo "  Exécutable: $executable"
    echo "  Processus: $num_processes"
    if [ -n "$param" ]; then
        echo "  Paramètres: $param"
    fi
    
    if [ -n "$param" ]; then
        mpirun -np "$num_processes" "$executable" "$param"
    else
        mpirun -np "$num_processes" "$executable"
    fi
    
    if [ $? -eq 0 ]; then
        print_success "$test_name completed"
    else
        print_error "$test_name FAILED"
        return 1
    fi
    echo ""
}

# ============================================================================
# VÉRIFICATIONS PRÉALABLES
# ============================================================================

print_header "VÉRIFICATIONS PRÉALABLES"

# Vérifie que mpicc est disponible
if ! command -v mpicc &> /dev/null; then
    print_error "mpicc not found. MPI must be installed."
    exit 1
fi
print_success "mpicc found"

# Vérifie que mpirun est disponible
if ! command -v mpirun &> /dev/null; then
    print_error "mpirun not found. MPI must be installed."
    exit 1
fi
print_success "mpirun found"

# Vérifie les fichiers sources
if [ ! -f "tri_parallele_partie_a.c" ]; then
    print_error "tri_parallele_partie_a.c not found"
    exit 1
fi
print_success "tri_parallele_partie_a.c found"

if [ ! -f "tri_parallele_partie_b.c" ]; then
    print_error "tri_parallele_partie_b.c not found"
    exit 1
fi
print_success "tri_parallele_partie_b.c found"

echo ""

# ============================================================================
# COMPILATION
# ============================================================================

print_header "COMPILATION"

print_info "Compiling PARTIE A (n = p)..."
if mpicc -O2 -Wall -Wextra -std=c99 -o tri_a tri_parallele_partie_a.c; then
    print_success "PARTIE A compiled successfully"
else
    print_error "Compilation of PARTIE A failed"
    exit 1
fi
echo ""

print_info "Compiling PARTIE B (n = m*p)..."
if mpicc -O2 -Wall -Wextra -std=c99 -o tri_b tri_parallele_partie_b.c; then
    print_success "PARTIE B compiled successfully"
else
    print_error "Compilation of PARTIE B failed"
    exit 1
fi
echo ""

# ============================================================================
# TESTS - PARTIE A (n = p)
# ============================================================================

print_header "TESTS - PARTIE A (n = p)"
print_info "Each process has exactly 1 element"

TESTS_PASSED=0
TESTS_FAILED=0

# Test 1: 2 processus
if run_test "Partie A: 2 processus" "./tri_a" 2; then
    ((TESTS_PASSED++))
else
    ((TESTS_FAILED++))
fi

# Test 2: 4 processus
if run_test "Partie A: 4 processus" "./tri_a" 4; then
    ((TESTS_PASSED++))
else
    ((TESTS_FAILED++))
fi

# Test 3: 8 processus
if run_test "Partie A: 8 processus" "./tri_a" 8; then
    ((TESTS_PASSED++))
else
    ((TESTS_FAILED++))
fi

# Test 4: 16 processus (si disponible)
if [ "$(grep -c ^processor /proc/cpuinfo 2>/dev/null || echo 4)" -ge 16 ]; then
    if run_test "Partie A: 16 processus" "./tri_a" 16; then
        ((TESTS_PASSED++))
    else
        ((TESTS_FAILED++))
    fi
fi

# ============================================================================
# TESTS - PARTIE B (n = m*p)
# ============================================================================

print_header "TESTS - PARTIE B (n = m*p)"
print_info "Each process has m elements; tests with various m and p combinations"

# Test 1: p=2, m=1 (total=2)
if run_test "Partie B: p=2, m=1 (n=2)" "./tri_b" 2 1; then
    ((TESTS_PASSED++))
else
    ((TESTS_FAILED++))
fi

# Test 2: p=2, m=2 (total=4)
if run_test "Partie B: p=2, m=2 (n=4)" "./tri_b" 2 2; then
    ((TESTS_PASSED++))
else
    ((TESTS_FAILED++))
fi

# Test 3: p=4, m=2 (total=8)
if run_test "Partie B: p=4, m=2 (n=8)" "./tri_b" 4 2; then
    ((TESTS_PASSED++))
else
    ((TESTS_FAILED++))
fi

# Test 4: p=4, m=5 (total=20)
if run_test "Partie B: p=4, m=5 (n=20)" "./tri_b" 4 5; then
    ((TESTS_PASSED++))
else
    ((TESTS_FAILED++))
fi

# Test 5: p=8, m=2 (total=16)
if run_test "Partie B: p=8, m=2 (n=16)" "./tri_b" 8 2; then
    ((TESTS_PASSED++))
else
    ((TESTS_FAILED++))
fi

# Test 6: p=8, m=3 (total=24)
if run_test "Partie B: p=8, m=3 (n=24)" "./tri_b" 8 3; then
    ((TESTS_PASSED++))
else
    ((TESTS_FAILED++))
fi

# Test 7: p=4, m=10 (total=40)
if run_test "Partie B: p=4, m=10 (n=40)" "./tri_b" 4 10; then
    ((TESTS_PASSED++))
else
    ((TESTS_FAILED++))
fi

# ============================================================================
# RÉSULTATS
# ============================================================================

print_header "RÉSUMÉ DES TESTS"

TOTAL=$((TESTS_PASSED + TESTS_FAILED))
PERCENTAGE=$((TESTS_PASSED * 100 / TOTAL))

echo "Total tests: $TOTAL"
print_success "Tests passed: $TESTS_PASSED"
if [ $TESTS_FAILED -gt 0 ]; then
    print_error "Tests failed: $TESTS_FAILED"
else
    print_success "Tests failed: 0"
fi

echo ""

if [ $TESTS_FAILED -eq 0 ]; then
    print_header "╔════════════════════════════════════════════════════════╗"
    echo -e "${GREEN}${BOLD}║           ✓ TOUS LES TESTS RÉUSSIS (100%)            ║"
    echo "╚════════════════════════════════════════════════════════╝${NC}"
    exit 0
else
    print_error "Some tests failed. Please review the output above."
    exit 1
fi