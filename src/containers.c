#include <stdlib.h>
#include "containers.h"

/* ================= Min-heap ================= */

void heap_init(MinHeap *h)
{
    h->a = NULL;
    h->n = 0;
    h->cap = 0;
}

int heap_push(MinHeap *h, int key, int val)
{
    if (h->n + 1 >= h->cap) {                 /* a[0] kullanılmıyor */
        int cap = h->cap ? h->cap * 2 : 16;
        HeapItem *a = realloc(h->a, (size_t)cap * sizeof *a);
        if (!a) return 0;
        h->a = a;
        h->cap = cap;
    }
    /* Yeni elemanı en sona koy, ebeveyninden küçük olduğu sürece yukarı taşı */
    int i = ++h->n;
    while (i > 1 && h->a[i / 2].key > key) {
        h->a[i] = h->a[i / 2];
        i /= 2;
    }
    h->a[i].key = key;
    h->a[i].val = val;
    return 1;
}

int heap_pop(MinHeap *h, HeapItem *out)
{
    if (h->n == 0) return 0;
    if (out) *out = h->a[1];
    /* Son elemanı köke alıp küçük çocuğuyla yer değiştire değiştire indir */
    HeapItem last = h->a[h->n--];
    int i = 1;
    while (2 * i <= h->n) {
        int c = 2 * i;
        if (c < h->n && h->a[c + 1].key < h->a[c].key) c++;
        if (last.key <= h->a[c].key) break;
        h->a[i] = h->a[c];
        i = c;
    }
    if (h->n > 0) h->a[i] = last;
    return 1;
}

int heap_peek(const MinHeap *h, HeapItem *out)
{
    if (h->n == 0) return 0;
    *out = h->a[1];
    return 1;
}

void heap_free(MinHeap *h)
{
    free(h->a);
    heap_init(h);
}

/* ================= Kuyruk ================= */

void queue_init(Queue *q)
{
    q->cnt = 0;
    q->front = q->rear = NULL;
}

int enqueue(Queue *q, int data)
{
    QNode *node = malloc(sizeof *node);
    if (!node) return 0;
    node->data = data;
    node->next = NULL;
    if (q->rear) q->rear->next = node;
    else         q->front = node;
    q->rear = node;
    q->cnt++;
    return 1;
}

int dequeue(Queue *q, int *out)
{
    QNode *node = q->front;
    if (!node) return 0;
    if (out) *out = node->data;
    q->front = node->next;
    if (!q->front) q->rear = NULL;
    free(node);
    q->cnt--;
    return 1;
}

int queue_is_empty(const Queue *q)
{
    return q->cnt == 0;
}

void queue_free(Queue *q)
{
    while (dequeue(q, NULL))
        ;
}

/* ================= Yığın ================= */

void stack_init(Stack *s)
{
    s->data = NULL;
    s->top = 0;
    s->cap = 0;
}

int push(Stack *s, Action a)
{
    if (s->top == s->cap) {
        int cap = s->cap ? s->cap * 2 : 16;
        Action *d = realloc(s->data, (size_t)cap * sizeof *d);
        if (!d) return 0;
        s->data = d;
        s->cap = cap;
    }
    s->data[s->top++] = a;
    return 1;
}

int pop(Stack *s, Action *out)
{
    if (s->top == 0) return 0;
    s->top--;
    if (out) *out = s->data[s->top];
    return 1;
}

void stack_reset(Stack *s)
{
    s->top = 0;
}

void stack_free(Stack *s)
{
    free(s->data);
    stack_init(s);
}
