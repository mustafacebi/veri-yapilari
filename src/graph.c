#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "containers.h"
#include "graph.h"

Graph *graph_create(void)
{
    return calloc(1, sizeof(Graph));
}

int graph_add_node(Graph *g, const char *name)
{
    if (g->n == g->cap) {
        int cap = g->cap ? g->cap * 2 : 16;
        char (*names)[NODE_NAME_LEN] = realloc(g->names, (size_t)cap * sizeof *names);
        if (!names) return -1;
        g->names = names;
        Edge **adj = realloc(g->adj, (size_t)cap * sizeof *adj);
        if (!adj) return -1;
        g->adj = adj;
        g->cap = cap;
    }
    snprintf(g->names[g->n], NODE_NAME_LEN, "%s", name);
    g->adj[g->n] = NULL;
    return g->n++;
}

/* a'nın komşu listesinin başına b'yi ekler */
static int add_arc(Graph *g, int a, int b, int w)
{
    Edge *e = malloc(sizeof *e);
    if (!e) return 0;
    e->to = b;
    e->w = w;
    e->next = g->adj[a];
    g->adj[a] = e;
    return 1;
}

int graph_add_edge(Graph *g, int a, int b, int w)
{
    if (a < 0 || b < 0 || a >= g->n || b >= g->n || w < 0) return 0;
    if (!add_arc(g, a, b, w) || !add_arc(g, b, a, w)) return 0;   /* yönsüz */
    g->edges++;
    return 1;
}

int graph_find_node(const Graph *g, const char *name)
{
    for (int i = 0; i < g->n; i++)
        if (strcmp(g->names[i], name) == 0) return i;
    return -1;
}

void graph_free(Graph *g)
{
    if (!g) return;
    for (int i = 0; i < g->n; i++) {
        Edge *e = g->adj[i];
        while (e) {
            Edge *next = e->next;
            free(e);
            e = next;
        }
    }
    free(g->adj);
    free(g->names);
    free(g);
}

static void init_paths(const Graph *g, int src, int *dist, int *prev)
{
    for (int i = 0; i < g->n; i++) {
        dist[i] = GRAPH_INF;
        prev[i] = -1;
    }
    dist[src] = 0;
}

/* Heap'li Dijkstra. Heap'te "anahtar azaltma" yerine tembel silme: daha kısa
 * yol bulununca yeni kayıt eklenir, eski kayıt çıkınca atlanır. */
void dijkstra_heap(const Graph *g, int src, int *dist, int *prev)
{
    init_paths(g, src, dist, prev);
    MinHeap h;
    heap_init(&h);
    if (!heap_push(&h, 0, src)) abort();

    HeapItem it;
    while (heap_pop(&h, &it)) {
        int u = it.val;
        if (it.key > dist[u]) continue;              /* eski kayıt */
        for (const Edge *e = g->adj[u]; e; e = e->next) {
            int nd = dist[u] + e->w;
            if (nd < dist[e->to]) {                  /* gevşetme (relax) */
                dist[e->to] = nd;
                prev[e->to] = u;
                if (!heap_push(&h, nd, e->to)) abort();
            }
        }
    }
    heap_free(&h);
}

/* Ders föyündeki dizi tabanlı Dijkstra: her turda en küçük mesafeli
 * ziyaret edilmemiş düğüm doğrusal olarak aranır. */
void dijkstra_array(const Graph *g, int src, int *dist, int *prev)
{
    init_paths(g, src, dist, prev);
    char *visited = calloc((size_t)g->n, 1);
    if (!visited) abort();

    for (int round = 0; round < g->n; round++) {
        int u = -1;
        for (int i = 0; i < g->n; i++)
            if (!visited[i] && dist[i] != GRAPH_INF && (u < 0 || dist[i] < dist[u]))
                u = i;
        if (u < 0) break;                            /* kalanlara yol yok */
        visited[u] = 1;
        for (const Edge *e = g->adj[u]; e; e = e->next) {
            int nd = dist[u] + e->w;
            if (nd < dist[e->to]) {
                dist[e->to] = nd;
                prev[e->to] = u;
            }
        }
    }
    free(visited);
}

/* Genişlik öncelikli arama: kuyruk sayesinde düğümler kaynağa uzaklık sırasıyla gezilir */
void bfs(const Graph *g, int src, int *hops, int *prev)
{
    for (int i = 0; i < g->n; i++) {
        hops[i] = -1;
        prev[i] = -1;
    }
    hops[src] = 0;

    Queue q;
    queue_init(&q);
    if (!enqueue(&q, src)) abort();

    int u;
    while (dequeue(&q, &u))
        for (const Edge *e = g->adj[u]; e; e = e->next)
            if (hops[e->to] < 0) {
                hops[e->to] = hops[u] + 1;
                prev[e->to] = u;
                if (!enqueue(&q, e->to)) abort();
            }
}

static void dfs_rec(const Graph *g, int u, char *visited, int *order, int *count)
{
    visited[u] = 1;
    order[(*count)++] = u;
    for (const Edge *e = g->adj[u]; e; e = e->next)
        if (!visited[e->to])
            dfs_rec(g, e->to, visited, order, count);
}

int dfs(const Graph *g, int src, int *order)
{
    char *visited = calloc((size_t)g->n, 1);
    if (!visited) abort();
    int count = 0;
    dfs_rec(g, src, visited, order, &count);
    free(visited);
    return count;
}

int graph_path(const int *prev, int dst, int *path, int maxlen)
{
    int len = 0;
    for (int v = dst; v >= 0; v = prev[v]) {
        if (len == maxlen) return 0;
        path[len++] = v;
    }
    for (int i = 0; i < len / 2; i++) {              /* ters çevir */
        int t = path[i];
        path[i] = path[len - 1 - i];
        path[len - 1 - i] = t;
    }
    return len;
}
