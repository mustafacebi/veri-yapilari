/* graph.h - Yönsüz, ağırlıklı graf (komşuluk listesi).
 * Dijkstra (heap'li ve dizili), BFS, DFS ve yol çıkarma. */
#ifndef GRAPH_H
#define GRAPH_H

#include <limits.h>

#define GRAPH_INF INT_MAX            /* ulaşılamayan düğümün mesafesi */
#define NODE_NAME_LEN 40

typedef struct Edge { int to, w; struct Edge *next; } Edge;
typedef struct {
    int n, cap, edges;
    char (*names)[NODE_NAME_LEN];
    Edge **adj;                      /* adj[v]: v'nin komşu listesi */
} Graph;

Graph *graph_create(void);
int    graph_add_node(Graph *g, const char *name);      /* düğüm indisi ya da -1 */
int    graph_add_edge(Graph *g, int a, int b, int w);   /* 1 / 0 */
int    graph_find_node(const Graph *g, const char *name);
void   graph_free(Graph *g);

/* dist, prev, hops dizileri en az g->n elemanlı olmalı; prev[src] = -1 */
void dijkstra_heap (const Graph *g, int src, int *dist, int *prev);   /* O((V+E) log V) */
void dijkstra_array(const Graph *g, int src, int *dist, int *prev);   /* O(V^2 + E) */
void bfs(const Graph *g, int src, int *hops, int *prev);              /* O(V+E); ulaşılamaz: -1 */
int  dfs(const Graph *g, int src, int *order);                        /* ziyaret sayısını döndürür */

/* prev dizisinden src -> dst yolunu yazar, düğüm sayısını döndürür (sığmazsa 0).
 * dst'ye ulaşılabildiğini çağıran taraf dist/hops ile kontrol etmelidir. */
int graph_path(const int *prev, int dst, int *path, int maxlen);

#endif
