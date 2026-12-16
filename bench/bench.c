/* bench.c - D1-D6 performans ölçümleri. Çalıştırma: make bench
 * Sonuçlar docs/bench_results.csv dosyasına yazılır.
 * Her süre ölçümü srand(42) ile üretilen aynı veride 5 kez tekrarlanıp ortalanır. */
#define _POSIX_C_SOURCE 200112L          /* clock_gettime için */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "containers.h"
#include "graph.h"
#include "interval_tree.h"
#include "sort.h"

#define REPS 5

static FILE *out;
static volatile long sink;               /* derleyici hesapları silmesin */

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

static void *xmalloc(size_t size)
{
    void *p = malloc(size);
    if (!p) {
        fprintf(stderr, "Bellek yetersiz\n");
        exit(1);
    }
    return p;
}

/* rand() bazı sistemlerde en fazla 32767 döndürür; iki çağrı birleştirilir */
static int rnd(int n)
{
    unsigned r = ((unsigned)rand() << 15) ^ (unsigned)rand();
    return (int)(r % (unsigned)n);
}

static void report(const char *exp, int n, const char *method, double value, const char *unit)
{
    fprintf(out, "%s,%d,%s,%.4f,%s\n", exp, n, method, value, unit);
    printf("%-3s n=%-8d %-18s %12.4f %s\n", exp, n, method, value, unit);
    fflush(stdout);
}

/* ---- D1: çakışma sorgusu, aralık ağacı / doğrusal tarama ---- */
static void d1(void)
{
    enum { QUERIES = 10000 };
    for (int n = 1000; n <= 100000; n *= 10) {
        srand(42);
        int *s = xmalloc((size_t)n * sizeof *s), *q = xmalloc(QUERIES * sizeof *q);
        for (int i = 0; i < n; i++) s[i] = i * 10;       /* [10i, 10i+5): çakışmasız */
        for (int i = n - 1; i > 0; i--) {                /* karıştır */
            int j = rnd(i + 1), t = s[i];
            s[i] = s[j];
            s[j] = t;
        }
        for (int i = 0; i < QUERIES; i++) q[i] = rnd(n * 10);
        ITNode *root = NULL;
        for (int i = 0; i < n; i++) root = it_insert(root, s[i], s[i] + 5, i);

        double tree = 0, scan = 0;
        for (int r = 0; r < REPS; r++) {
            double t0 = now_ms();
            for (int k = 0; k < QUERIES; k++) sink += it_find_overlap(root, q[k], q[k] + 3) >= 0;
            double t1 = now_ms();
            for (int k = 0; k < QUERIES; k++) {
                int qs = q[k], qe = qs + 3, found = 0;
                for (int i = 0; i < n; i++)
                    if (s[i] < qe && qs < s[i] + 5) {
                        found = 1;
                        break;
                    }
                sink += found;
            }
            double t2 = now_ms();
            tree += t1 - t0;
            scan += t2 - t1;
        }
        report("D1", n, "aralik_agaci", tree / REPS, "ms");
        report("D1", n, "dogrusal_tarama", scan / REPS, "ms");
        it_free(root);
        free(s);
        free(q);
    }
}

/* ---- D2: sıralı eklemede AVL ve dengesiz BST yüksekliği ---- */
typedef struct Bst { int key; struct Bst *left, *right; } Bst;

static void d2(void)
{
    int sizes[] = { 1000, 10000, 100000 };
    for (int k = 0; k < 3; k++) {
        int n = sizes[k];
        ITNode *avl = NULL;
        for (int i = 0; i < n; i++) avl = it_insert(avl, i, i + 1, i);

        /* Döngüyle ekleme: özyineleme 100.000 derinlikte yığını taşırırdı */
        Bst *pool = xmalloc((size_t)n * sizeof *pool), *root = NULL;
        int height = -1;
        for (int i = 0; i < n; i++) {
            Bst **link = &root;
            int depth = 0;
            while (*link) {
                link = i < (*link)->key ? &(*link)->left : &(*link)->right;
                depth++;
            }
            pool[i].key = i;
            pool[i].left = pool[i].right = NULL;
            *link = &pool[i];
            if (depth > height) height = depth;
        }
        report("D2", n, "avl_yukseklik", it_height(avl), "seviye");
        report("D2", n, "bst_yukseklik", height, "seviye");
        report("D2", n, "1.44log2n_siniri", 1.44 * log2(n), "seviye");
        it_free(avl);
        free(pool);
    }
}

/* ---- D3: sıralama algoritmaları ---- */
static int cmp_int(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}

static void d3(void)
{
    void (*const sorts[])(void **, int, cmp_fn) = { merge_sort, quick_sort, heap_sort, bubble_sort };
    const char *names[] = { "merge", "quick", "heap", "bubble" };
    const char *inputs[] = { "rastgele", "sirali", "ters" };
    for (int n = 1000; n <= 100000; n *= 10) {
        int *v = xmalloc((size_t)n * sizeof *v);
        void **base = xmalloc((size_t)n * sizeof *base), **a = xmalloc((size_t)n * sizeof *a);
        for (int in = 0; in < 3; in++) {
            srand(42);
            for (int i = 0; i < n; i++) {
                v[i] = in == 0 ? rnd(1000000) : in == 1 ? i : n - i;
                base[i] = &v[i];
            }
            for (int s = 0; s < 4; s++) {
                if (s == 3 && n > 10000) continue;       /* bubble yalnız <= 10.000 */
                double total = 0;
                for (int r = 0; r < REPS; r++) {
                    for (int i = 0; i < n; i++) a[i] = base[i];
                    double t0 = now_ms();
                    sorts[s](a, n, cmp_int);
                    total += now_ms() - t0;
                    sink += *(int *)a[0];
                }
                char method[32];
                snprintf(method, sizeof method, "%s_%s", names[s], inputs[in]);
                report("D3", n, method, total / REPS, "ms");
            }
        }
        free(v);
        free(base);
        free(a);
    }
}

/* ---- D4: binary search / linear search ---- */
static void d4(void)
{
    enum { QUERIES = 100000 };
    for (int n = 1000; n <= 100000; n *= 10) {
        srand(42);
        int *v = xmalloc((size_t)n * sizeof *v), *q = xmalloc(QUERIES * sizeof *q);
        void **a = xmalloc((size_t)n * sizeof *a);
        for (int i = 0; i < n; i++) {
            v[i] = i;
            a[i] = &v[i];
        }
        for (int i = 0; i < QUERIES; i++) q[i] = rnd(n);

        double bin = 0, lin = 0;
        for (int r = 0; r < REPS; r++) {
            double t0 = now_ms();
            for (int k = 0; k < QUERIES; k++) sink += binary_search(a, n, &q[k], cmp_int);
            double t1 = now_ms();
            for (int k = 0; k < QUERIES; k++) sink += linear_search(a, n, &q[k], cmp_int);
            double t2 = now_ms();
            bin += t1 - t0;
            lin += t2 - t1;
        }
        report("D4", n, "binary_search", bin / REPS, "ms");
        report("D4", n, "linear_search", lin / REPS, "ms");
        free(v);
        free(q);
        free(a);
    }
}

/* ---- D5: Dijkstra, heap / dizi (E ~ 4V) ---- */
static void d5(void)
{
    int sizes[] = { 1000, 5000, 20000 };
    for (int k = 0; k < 3; k++) {
        int V = sizes[k];
        srand(42);
        Graph *g = graph_create();
        for (int i = 0; i < V; i++) graph_add_node(g, "n");
        for (int i = 1; i < V; i++)                      /* bağlı olsun */
            graph_add_edge(g, i, rnd(i), 1 + rnd(100));
        while (g->edges < 4 * V)
            graph_add_edge(g, rnd(V), rnd(V), 1 + rnd(100));
        int *dist = xmalloc((size_t)V * sizeof *dist), *prev = xmalloc((size_t)V * sizeof *prev);

        double heap = 0, array = 0;
        for (int r = 0; r < REPS; r++) {
            double t0 = now_ms();
            dijkstra_heap(g, 0, dist, prev);
            double t1 = now_ms();
            sink += dist[V - 1];
            dijkstra_array(g, 0, dist, prev);
            double t2 = now_ms();
            sink += dist[V - 1];
            heap += t1 - t0;
            array += t2 - t1;
        }
        report("D5", V, "dijkstra_heap", heap / REPS, "ms");
        report("D5", V, "dijkstra_dizi", array / REPS, "ms");
        graph_free(g);
        free(dist);
        free(prev);
    }
}

/* ---- D6: n push + n pop ---- */
static void d6(void)
{
    for (int n = 10000; n <= 1000000; n *= 10) {
        srand(42);
        int *v = xmalloc((size_t)n * sizeof *v);
        for (int i = 0; i < n; i++) v[i] = rnd(1000000000);
        double total = 0;
        for (int r = 0; r < REPS; r++) {
            MinHeap h;
            heap_init(&h);
            HeapItem it;
            double t0 = now_ms();
            for (int i = 0; i < n; i++) heap_push(&h, v[i], i);
            while (heap_pop(&h, &it)) sink += it.val;
            total += now_ms() - t0;
            heap_free(&h);
        }
        report("D6", n, "heap_push_pop", total / REPS, "ms");
        free(v);
    }
}

int main(void)
{
    out = fopen("docs/bench_results.csv", "w");
    if (!out) {
        fprintf(stderr, "docs/bench_results.csv açılamadı; proje klasöründen çalıştırın.\n");
        return 1;
    }
    fprintf(out, "deney,n,yontem,deger,birim\n");
    d1();
    d2();
    d3();
    d4();
    d5();
    d6();
    fclose(out);
    printf("Sonuçlar: docs/bench_results.csv\n");
    return 0;
}
