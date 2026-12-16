/* containers.h - Min-heap, bağlı liste kuyruk ve büyüyebilen dizi yığın.
 * İş kurallarından habersizdir, tek başına test edilebilir.
 * Fonksiyonlar başarıda 1, başarısızlıkta (boş yapı / bellek yok) 0 döndürür. */
#ifndef CONTAINERS_H
#define CONTAINERS_H

/* ---- Min-heap: 1-indisli dizi, en küçük anahtar a[1]'de ---- */
typedef struct { int key, val; } HeapItem;
typedef struct { HeapItem *a; int n, cap; } MinHeap;

void heap_init(MinHeap *h);
int  heap_push(MinHeap *h, int key, int val);        /* O(log n) */
int  heap_pop(MinHeap *h, HeapItem *out);            /* O(log n) */
int  heap_peek(const MinHeap *h, HeapItem *out);     /* O(1) */
void heap_free(MinHeap *h);

/* ---- Kuyruk (FIFO): bağlı liste, front'tan çıkar, rear'a ekle ---- */
typedef struct QNode { int data; struct QNode *next; } QNode;
typedef struct { int cnt; QNode *front, *rear; } Queue;

void queue_init(Queue *q);
int  enqueue(Queue *q, int data);                    /* O(1) */
int  dequeue(Queue *q, int *out);                    /* O(1) */
int  queue_is_empty(const Queue *q);
void queue_free(Queue *q);

/* ---- Yığın (LIFO): dolunca 2 kat büyüyen dizi ---- */
typedef enum { ACT_RESERVE, ACT_CANCEL } ActionType;
typedef struct { int type; int res_id; } Action;
typedef struct { Action *data; int top, cap; } Stack;  /* top: eleman sayısı */

void stack_init(Stack *s);
int  push(Stack *s, Action a);                       /* O(1) amortize */
int  pop(Stack *s, Action *out);                     /* O(1) */
void stack_reset(Stack *s);                          /* içini boşaltır */
void stack_free(Stack *s);

#endif
